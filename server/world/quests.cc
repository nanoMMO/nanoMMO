#include "server/world/quests.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"

#include "common/protocol/messages.h"
#include "server/world/levels.h"
#include "server/world/world_helpers.h"

namespace nanommo {

void Quests::GiveStarting(uint32_t id, Player& player) {
  for (const auto& [quest, starting] : scene_.content().quests) {
    if (!starting.starts() || player.quests.contains(quest) ||
        player.quests_done.contains(quest) ||
        !Meets(player.flags, starting.needs(), starting.unless())) {
      continue;
    }
    // Kept after the quest is given up. A flag, since older servers save flags
    // they don't know.
    if (!player.flags.insert(absl::StrCat("offered_", quest)).second) {
      continue;
    }
    player.quests[quest] = 0;
    ++player.quests_revision;
    scene_.Record(Event::Kind::kTake, id, player).quest = quest;
  }
}

absl::Status Quests::Take(uint32_t id, uint32_t npc, uint32_t quest) {
  const auto player = scene_.players().find(id);
  const auto giver = townsfolk_.all().find(npc);
  const auto given = scene_.content().quests.find(quest);
  if (player == scene_.players().end() || giver == townsfolk_.all().end() ||
      given == scene_.content().quests.end() ||
      given->second.giver() != giver->second.kind ||
      !TakesPlaceIn(given->second, Lands()[player->second.land].name) ||
      !Meets(player->second.flags, given->second.needs(),
             given->second.unless())) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here gives that quest."));
  }
  if (!scene_.Reaches(At(player->second), At(giver->second), kTalkReach)) {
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
  scene_.Record(Event::Kind::kTake, id, player->second).quest = quest;
  return absl::OkStatus();
}

absl::Status Quests::Hear(uint32_t id, uint32_t npc, uint32_t quest) {
  const auto player = scene_.players().find(id);
  const auto person = townsfolk_.all().find(npc);
  const auto asked = scene_.content().quests.find(quest);
  const Sentence nobody = Msg("Nobody here has a word on that quest.");
  if (player == scene_.players().end() || person == townsfolk_.all().end() ||
      asked == scene_.content().quests.end() ||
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
  if (!scene_.Reaches(At(player->second), At(person->second), kTalkReach)) {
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
  const auto giver = scene_.content().npcs.kinds.find(asked->second.giver());
  if (reached == goal && giver != scene_.content().npcs.kinds.end()) {
    // Translators: $0 is the quest, and $1 an NPC, as "Guard".
    scene_.Tell(id, Msg("You've met them all for $0. Go back to the $1.",
                        Of(asked->second), Of(giver->second)));
    return absl::OkStatus();
  }
  // Translators: $0 is how many people have been met, $1 how many there are,
  // and $2 the quest.
  scene_.Tell(
      id, Msg("You've met $0 of $1 for $2.", reached, goal, Of(asked->second)));
  return absl::OkStatus();
}

void Quests::Arrive(uint32_t id, Player& player) {
  for (auto& [quest, reached] : player.quests) {
    const auto found = scene_.content().quests.find(quest);
    if (found == scene_.content().quests.end()) {
      continue;
    }
    const quests::Quest& on = found->second;
    for (const int index : Unvisited(on, reached)) {
      const quests::Visit& visit = on.visit(index);
      if (visit.land() != Lands()[player.land].name) {
        continue;
      }
      const Position there =
          InWorld(player.land, {.x = visit.x(), .z = visit.z()});
      if (std::hypot(player.x.metres() - there.x, player.z.metres() - there.z) >
          RadiusOf(visit)) {
        continue;
      }
      reached |= 1u << index;
      ++player.quests_revision;
      const auto giver = scene_.content().npcs.kinds.find(on.giver());
      if (Finished(on, reached) && giver != scene_.content().npcs.kinds.end()) {
        // Translators: $0 is the quest, and $1 an NPC, as "Guard".
        scene_.Tell(id, Msg("You've seen what $0 asks for. Go back to the $1.",
                            Of(on), Of(giver->second)));
        continue;
      }
      // Translators: $0 is how many places have been visited, $1 how many
      // there are, and $2 the quest.
      scene_.Tell(id, Msg("You've been to $0 of $1 places for $2.",
                          ReachedOf(on, reached), GoalOf(on), Of(on)));
    }
  }
}

absl::Status Quests::TurnIn(uint32_t id, uint32_t npc, uint32_t quest) {
  const auto player = scene_.players().find(id);
  const auto giver = townsfolk_.all().find(npc);
  const auto given = scene_.content().quests.find(quest);
  if (player == scene_.players().end() || giver == townsfolk_.all().end() ||
      given == scene_.content().quests.end() ||
      given->second.giver() != giver->second.kind ||
      !TakesPlaceIn(given->second, Lands()[player->second.land].name)) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody here takes that quest."));
  }
  if (!scene_.Reaches(At(player->second), At(giver->second), kTalkReach)) {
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
  if (!done.visit().empty() && !Finished(done, on->second)) {
    // Translators: $0 is the quest, $1 how many places it asks to visit, and $2
    // how many have been visited.
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("$0 has $1 places to visit, and you've been to $2.",
                       Of(done), GoalOf(done), ReachedOf(done, on->second)));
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
    const auto item = scene_.content().items.by_id.find(prize.item());
    if (item == scene_.content().items.by_id.end()) {
      continue;
    }
    if (scene_.Give(bag, prize.item(), prize.count()) < prize.count()) {
      return Refusal(absl::StatusCode::kResourceExhausted,
                     Msg("Your bag is full. Make room for the prizes first."));
    }
    prizes.push_back(Of(item->second, prize.count()));
  }
  if (const uint32_t gold = done.gold() - bag.AddGold(done.gold()); gold > 0) {
    prizes.push_back(Gold(gold));
  }
  player->second.inventory = std::move(bag);
  scene_.Record(Event::Kind::kTurnIn, id, player->second).quest = quest;
  for (const quests::Prize& prize : done.prizes()) {
    Event& given = scene_.Record(Event::Kind::kPrize, id, player->second);
    given.quest = quest;
    given.item = prize.item();
    given.count = prize.count();
  }
  if (Gain(player->second, done.experience())) {
    scene_.Record(Event::Kind::kLevel, id, player->second).level =
        static_cast<uint32_t>(LevelFor(player->second.experience).number);
  }
  player->second.quests.erase(on);
  player->second.quests_done.insert(quest);
  player->second.flags.insert(done.sets().begin(), done.sets().end());
  const std::vector<uint32_t> closed = Close(player->second);
  ++player->second.quests_revision;
  // Translators: $0 is the quest, and $1 the prizes, as "100 experience and a
  // Bone".
  scene_.Tell(
      id, Msg("You've done $0, for $1.", Of(done), List(std::move(prizes))));
  for (const uint32_t other : closed) {
    // Translators: $0 and $1 are quests, of which a player can do one.
    scene_.Tell(id, Msg("You've chosen $0, which closes $1.", Of(done),
                        Of(scene_.content().quests.at(other))));
  }
  return absl::OkStatus();
}

std::vector<uint32_t> Quests::Close(Player& player) const {
  std::vector<uint32_t> closed;
  for (const auto& [quest, progress] : player.quests) {
    const auto on = scene_.content().quests.find(quest);
    if (on != scene_.content().quests.end() &&
        !Meets(player.flags, {}, on->second.unless())) {
      closed.push_back(quest);
    }
  }
  for (const uint32_t quest : closed) {
    player.quests.erase(quest);
  }
  return closed;
}

absl::Status Quests::GiveUp(uint32_t id, uint32_t quest) {
  const auto player = scene_.players().find(id);
  if (player == scene_.players().end() ||
      !player->second.quests.contains(quest)) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("You're not on that quest."));
  }
  player->second.quests.erase(quest);
  ++player->second.quests_revision;
  return absl::OkStatus();
}

void Quests::StartOver(uint32_t id) {
  const auto found = scene_.players().find(id);
  if (found == scene_.players().end()) {
    return;
  }
  Player& player = found->second;
  for (const auto& [quest, each] : scene_.content().quests) {
    player.flags.erase(absl::StrCat("offered_", quest));
    for (const std::string& flag : each.sets()) {
      player.flags.erase(flag);
    }
  }
  player.quests.clear();
  player.quests_done.clear();
  ++player.quests_revision;
  GiveStarting(id, player);
}

void Quests::Count(uint32_t id, Player& player, const Monster& monster) {
  const auto kind = scene_.content().monsters.kinds.find(monster.kind);
  for (auto& [quest, kills] : player.quests) {
    const auto found = scene_.content().quests.find(quest);
    if (found == scene_.content().quests.end() ||
        kind == scene_.content().monsters.kinds.end()) {
      continue;
    }
    const quests::Kill& kill = found->second.kill();
    if (!found->second.has_kill() || kill.monster() != monster.kind ||
        kills >= kill.count()) {
      continue;
    }
    ++kills;
    ++player.quests_revision;
    const Part asked = Of(kind->second, kill.count());
    const auto giver = scene_.content().npcs.kinds.find(found->second.giver());
    if (kills == kill.count() && giver != scene_.content().npcs.kinds.end()) {
      // Translators: $0 is the quest, $1 how many have been killed, $2 how
      // many of which monster it asks for, as "10 Skeletons", and $3 who gave
      // it.
      scene_.Tell(id, Msg("$0: $1 of $2 killed. Go back to the $3.",
                          Of(found->second), kills, asked, Of(giver->second)));
      continue;
    }
    // Translators: $0 is the quest, $1 how many have been killed, and $2 how
    // many of which monster it asks for, as "10 Skeletons".
    scene_.Tell(id,
                Msg("$0: $1 of $2 killed.", Of(found->second), kills, asked));
  }
}

}  // namespace nanommo
