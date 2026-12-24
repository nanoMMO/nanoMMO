#include <algorithm>
#include <chrono>
#include <utility>
#include <vector>

#include "common/content/factions.h"
#include "common/protocol/messages.h"
#include "server/net/interest.h"
#include "server/world/levels.h"
#include "server/world/strolls.h"
#include "server/world/world.h"
#include "server/world/world_helpers.h"

namespace nanommo {

void World::Attend(uint32_t id, uint32_t npc) {
  const auto player = players_.find(id);
  const auto found = npcs_.find(npc);
  if (player == players_.end() || found == npcs_.end() ||
      !Reaches(At(player->second), At(found->second), kTalkReach)) {
    return;
  }
  Npc& asked = found->second;
  if (asked.with == 0 || asked.with == id) {
    asked.with = id;
    asked.stays = kStays;
  }
}

void World::StepNpcs(std::chrono::nanoseconds time) {
  npcs_crossed_ = false;
  for (auto& [id, npc] : npcs_) {
    if (npc.round.empty() && npc.with == 0 && !npc.news) {
      continue;
    }
    const Cell cell = CellOf(npc.x, npc.z);
    const auto with = players_.find(npc.with);
    Stroll(npc, with != players_.end() ? &with->second : nullptr, time,
           random_);
    npcs_crossed_ = npcs_crossed_ || CellOf(npc.x, npc.z) != cell;
  }
}

absl::Status World::Learn(uint32_t id, uint32_t npc, uint32_t skill) {
  const auto player = players_.find(id);
  const auto trainer = npcs_.find(npc);
  const auto taught = content_->skills.by_id.find(skill);
  if (player == players_.end() || trainer == npcs_.end() ||
      !trainer->second.teaches.contains(skill) ||
      taught == content_->skills.by_id.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here teaches that."));
  }
  if (!Reaches(At(player->second), At(trainer->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to learn from the $0.", Of(trainer->second)));
  }
  const uint32_t level = taught->second.level();
  if (LevelFor(player->second.experience).number < static_cast<int>(level)) {
    return Refusal(
        absl::StatusCode::kFailedPrecondition,
        Msg("You can learn $0 from level $1.", Of(taught->second), level));
  }
  if (player->second.skills.contains(skill)) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You know $0 already.", Of(taught->second)));
  }
  player->second.skills.insert(skill);
  return absl::OkStatus();
}

absl::Status World::Buy(uint32_t id, uint32_t npc, uint32_t item) {
  const auto player = players_.find(id);
  const auto merchant = npcs_.find(npc);
  const auto sold = content_->items.by_id.find(item);
  if (player == players_.end() || merchant == npcs_.end() ||
      !merchant->second.sells.contains(item) ||
      sold == content_->items.by_id.end()) {
    return Refusal(absl::StatusCode::kNotFound, Msg("Nobody here sells that."));
  }
  if (!Reaches(At(player->second), At(merchant->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to buy from the $0.", Of(merchant->second)));
  }
  const uint32_t price = merchant->second.sells.at(item);
  // On a copy, dropped with the gold already taken if the item doesn't fit.
  Inventory bag = player->second.inventory;
  if (!bag.TakeGold(price).ok()) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("The $0 costs $1, and you have less.", Of(sold->second),
                       Gold(price)));
  }
  if (Give(bag, item, 1) == 0) {
    return Refusal(
        absl::StatusCode::kResourceExhausted,
        Msg("Your bag is full. Make room for $0 first.", Of(sold->second, 1)));
  }
  player->second.inventory = std::move(bag);
  Tell(id, Msg("You bought $0 for $1.", Of(sold->second, 1), Gold(price)));
  return absl::OkStatus();
}

absl::Status World::TakeQuest(uint32_t id, uint32_t npc, uint32_t quest) {
  const auto player = players_.find(id);
  const auto giver = npcs_.find(npc);
  const auto given = content_->quests.find(quest);
  if (player == players_.end() || giver == npcs_.end() ||
      given == content_->quests.end() ||
      given->second.giver() != giver->second.kind ||
      !TakesPlaceIn(given->second, Lands()[player->second.land].name) ||
      !Meets(player->second.flags, given->second.needs(),
             given->second.unless())) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here gives that quest."));
  }
  if (!Reaches(At(player->second), At(giver->second), kTalkReach)) {
    // Translators: $0 is an NPC, as "Guard".
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(giver->second)));
  }
  if (player->second.quests.contains(quest)) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You're on $0 already.", Of(given->second)));
  }
  if (player->second.quests_done.contains(quest)) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You've done $0 already.", Of(given->second)));
  }
  player->second.quests[quest] = 0;
  ++player->second.quests_revision;
  Record(Event::Kind::kTake, id, player->second).quest = quest;
  return absl::OkStatus();
}

absl::Status World::Enlist(uint32_t id, uint32_t npc) {
  const auto player = players_.find(id);
  const auto herald = npcs_.find(npc);
  const factions::Faction* faction =
      herald != npcs_.end() ? HeraldOf(content_->factions, herald->second.kind)
                            : nullptr;
  if (player == players_.end() || faction == nullptr) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here swears players to a faction."));
  }
  if (!Reaches(At(player->second), At(herald->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(herald->second)));
  }
  if (const auto sworn = content_->factions.find(player->second.faction);
      sworn != content_->factions.end()) {
    // Translators: $0 is a faction, as "Concordia".
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You're sworn to $0 already.", Of(sworn->second)));
  }
  Swear(id, *faction);
  return absl::OkStatus();
}

void World::Swear(uint32_t id, const factions::Faction& faction) {
  const auto player = players_.find(id);
  if (player == players_.end()) {
    return;
  }
  player->second.faction = faction.id();
  // Translators: $0 is a faction, as "Concordia".
  Tell(id, Msg("You've joined $0.", Of(faction)));
}

absl::Status World::MayMarch(uint32_t id, uint32_t npc) const {
  const auto player = players_.find(id);
  const auto herald = npcs_.find(npc);
  const factions::Faction* faction =
      herald != npcs_.end() ? HeraldOf(content_->factions, herald->second.kind)
                            : nullptr;
  if (player == players_.end() || faction == nullptr) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here sends players to Campus Martius."));
  }
  if (!Reaches(At(player->second), At(herald->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(herald->second)));
  }
  if (player->second.motion == Motion::kDead) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You can't, while you're dead."));
  }
  if (player->second.faction != faction->id()) {
    // Translators: $0 is a faction, as "Concordia", and $1 its herald.
    return Refusal(
        absl::StatusCode::kPermissionDenied,
        Msg("Only those sworn to $0 go to Campus Martius with the $1.",
            Of(*faction), Of(herald->second)));
  }
  return absl::OkStatus();
}

absl::Status World::GiveUp(uint32_t id, uint32_t quest) {
  const auto player = players_.find(id);
  if (player == players_.end() || !player->second.quests.contains(quest)) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("You're not on that quest."));
  }
  player->second.quests.erase(quest);
  ++player->second.quests_revision;
  return absl::OkStatus();
}

absl::Status World::Hear(uint32_t id, uint32_t npc, uint32_t quest) {
  const auto player = players_.find(id);
  const auto person = npcs_.find(npc);
  const auto asked = content_->quests.find(quest);
  const Sentence nobody = Msg("Nobody here has a word on that quest.");
  if (player == players_.end() || person == npcs_.end() ||
      asked == content_->quests.end() ||
      !TakesPlaceIn(asked->second, Lands()[player->second.land].name)) {
    return Refusal(absl::StatusCode::kNotFound, nobody);
  }
  const auto& people = asked->second.meet();
  const auto met =
      std::ranges::find(people, person->second.kind, &quests::Meet::npc);
  if (met == people.end()) {
    return Refusal(absl::StatusCode::kNotFound, nobody);
  }
  const int index = static_cast<int>(met - people.begin());
  if (!Reaches(At(player->second), At(person->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(person->second)));
  }
  const auto on = player->second.quests.find(quest);
  if (on == player->second.quests.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("You're not on $0.", Of(asked->second)));
  }
  if ((on->second >> index & 1u) != 0) {
    return Refusal(absl::StatusCode::kAlreadyExists,
                   Msg("You've met the $0 already.", Of(person->second)));
  }
  const std::vector<int> waiting = Waiting(asked->second, on->second);
  if (std::ranges::find(waiting, index) == waiting.end()) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("There's somebody else to meet first."));
  }
  on->second |= 1u << index;
  ++player->second.quests_revision;
  const uint32_t reached = ReachedOf(asked->second, on->second);
  const uint32_t goal = GoalOf(asked->second);
  const auto giver = content_->npcs.kinds.find(asked->second.giver());
  if (reached == goal && giver != content_->npcs.kinds.end()) {
    // Translators: $0 is the quest, and $1 an NPC, as "Guard".
    Tell(id, Msg("You've met them all for $0. Go back to the $1.",
                 Of(asked->second), Of(giver->second)));
    return absl::OkStatus();
  }
  // Translators: $0 is how many people have been met, $1 how many there are,
  // and $2 the quest.
  Tell(id,
       Msg("You've met $0 of $1 for $2.", reached, goal, Of(asked->second)));
  return absl::OkStatus();
}

absl::Status World::TurnIn(uint32_t id, uint32_t npc, uint32_t quest) {
  const auto player = players_.find(id);
  const auto giver = npcs_.find(npc);
  const auto given = content_->quests.find(quest);
  if (player == players_.end() || giver == npcs_.end() ||
      given == content_->quests.end() ||
      given->second.giver() != giver->second.kind ||
      !TakesPlaceIn(given->second, Lands()[player->second.land].name)) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here takes that quest."));
  }
  if (!Reaches(At(player->second), At(giver->second), kTalkReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to talk to the $0.", Of(giver->second)));
  }
  const quests::Quest& done = given->second;
  const auto on = player->second.quests.find(quest);
  if (on == player->second.quests.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("You're not on $0.", Of(done)));
  }
  if (!done.meet().empty() && !Finished(done, on->second)) {
    // Translators: $0 is the quest, $1 how many people it asks to meet, and $2
    // how many have been met.
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("$0 has $1 people to meet, and you've met $2.", Of(done),
                       GoalOf(done), ReachedOf(done, on->second)));
  }
  if (on->second < done.kill().count()) {
    // Translators: $0 is the quest, $1 how many kills it asks for, and $2 how
    // many there have been.
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("$0 asks for $1, and you've killed $2.", Of(done),
                       done.kill().count(), on->second));
  }
  // On a copy, committed once all the prizes fit.
  Inventory bag = player->second.inventory;
  std::vector<Part> prizes = {Of(MsgN("$0 experience", "$0 experience",
                                      done.experience(), done.experience()))};
  for (const quests::Prize& prize : done.prizes()) {
    const auto item = content_->items.by_id.find(prize.item());
    if (item == content_->items.by_id.end()) {
      continue;
    }
    if (Give(bag, prize.item(), prize.count()) < prize.count()) {
      return Refusal(absl::StatusCode::kResourceExhausted,
                     Msg("Your bag is full. Make room for the prizes first."));
    }
    prizes.push_back(Of(item->second, prize.count()));
  }
  if (const uint32_t gold = done.gold() - bag.AddGold(done.gold()); gold > 0) {
    prizes.push_back(Gold(gold));
  }
  player->second.inventory = std::move(bag);
  Record(Event::Kind::kTurnIn, id, player->second).quest = quest;
  for (const quests::Prize& prize : done.prizes()) {
    Event& given = Record(Event::Kind::kPrize, id, player->second);
    given.quest = quest;
    given.item = prize.item();
    given.count = prize.count();
  }
  if (Gain(player->second, done.experience())) {
    Record(Event::Kind::kLevel, id, player->second).level =
        static_cast<uint32_t>(LevelFor(player->second.experience).number);
  }
  player->second.quests.erase(on);
  player->second.quests_done.insert(quest);
  player->second.flags.insert(done.sets().begin(), done.sets().end());
  ++player->second.quests_revision;
  // Translators: $0 is the quest, and $1 its prizes, as "100 experience and a
  // Bone".
  Tell(id, Msg("You've done $0, for $1.", Of(done), List(std::move(prizes))));
  return absl::OkStatus();
}

void World::Count(uint32_t id, Player& player, const Monster& monster) {
  const auto kind = content_->monsters.kinds.find(monster.kind);
  for (auto& [quest, kills] : player.quests) {
    const auto found = content_->quests.find(quest);
    if (found == content_->quests.end() ||
        kind == content_->monsters.kinds.end()) {
      continue;
    }
    const quests::Kill& kill = found->second.kill();
    if (!found->second.meet().empty() || kill.monster() != monster.kind ||
        kills >= kill.count()) {
      continue;
    }
    ++kills;
    ++player.quests_revision;
    const Part asked = Of(kind->second, kill.count());
    const auto giver = content_->npcs.kinds.find(found->second.giver());
    if (kills == kill.count() && giver != content_->npcs.kinds.end()) {
      // Translators: $0 is the quest, $1 how many have been killed, $2 how
      // many of which monster it asks for, as "10 Skeletons", and $3 who gave
      // it.
      Tell(id, Msg("$0: $1 of $2 killed. Go back to the $3.", Of(found->second),
                   kills, asked, Of(giver->second)));
      continue;
    }
    // Translators: $0 is the quest, $1 how many have been killed, and $2 how
    // many of which monster it asks for, as "10 Skeletons".
    Tell(id, Msg("$0: $1 of $2 killed.", Of(found->second), kills, asked));
  }
}

}  // namespace nanommo
