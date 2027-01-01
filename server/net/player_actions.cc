#include "server/net/player_actions.h"

#include <algorithm>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/strings/str_cat.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"

#include "common/protocol/chat.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "server/telemetry/tracing.h"
#include "server/world/inputs.h"
#include "server/world/stories.h"

namespace nanommo {

namespace {

protocol::World NoStory(uint32_t kind) {
  protocol::World told;
  protocol::Chat* said = told.add_chat();
  said->set_npc(kind);
  *said->mutable_message() = Msg("I can't think of a story right now.").message;
  return told;
}

}  // namespace

PlayerActions::PlayerActions(Copies& copies, Clients& clients,
                             HeldPlayers& held, const PartyService& parties,
                             Storyteller* storyteller, Deliveries* deliveries,
                             Metrics& metrics)
    : copies_(copies),
      clients_(clients),
      held_(held),
      parties_(parties),
      storyteller_(storyteller),
      deliveries_(deliveries),
      metrics_(metrics) {}

void PlayerActions::ActWithNpcs(uint32_t id, const protocol::Input& input) {
  if (input.has_talk()) {
    Talk(id, input.talk());
  }
  if (input.has_learn()) {
    Learn(id, input.learn());
  }
  if (input.has_buy()) {
    Buy(id, input.buy());
  }
  if (input.has_design()) {
    if (const absl::Status designed =
            copies_.WorldOf(id)->Design(id, input.design());
        !designed.ok()) {
      clients_.Refuse(id, SentenceOf(designed));
    }
  }
  if (input.has_take()) {
    TakeQuest(id, input.take());
  }
  if (input.has_hear()) {
    Hear(id, input.hear());
  }
  if (input.has_turn_in()) {
    TurnIn(id, input.turn_in());
  }
  if (input.give_up() != 0) {
    GiveUp(id, input.give_up());
  }
}

void PlayerActions::Act(uint32_t id, const protocol::Input& input) {
  if (input.has_trade()) {
    Trade(id, input.trade());
  }
  if (input.has_duel()) {
    Duel(id, input.duel());
  }
  if (input.has_craft()) {
    Craft(id, input.craft());
  }
  if (input.has_fish()) {
    Fish(id, input.fish());
  }
  if (input.harvest() != 0) {
    Harvest(id, input.harvest());
  }
  if (input.sit() != 0) {
    Sit(id, input.sit());
  }
  if (input.use() != 0) {
    Use(id, input.use());
  }
  if (input.has_watch() && clients_.Allow(id, Limit::kWatch)) {
    Watch(id, input.watch());
  }
  if (input.ride()) {
    if (const absl::Status done = copies_.WorldOf(id)->Ride(id); !done.ok()) {
      clients_.Refuse(id, SentenceOf(done));
    }
  }
  if (input.has_through()) {
    if (const absl::Status gone =
            copies_.GoThrough(id, input.through(), parties_.MembersWith(id));
        !gone.ok()) {
      clients_.Refuse(id, SentenceOf(gone));
    }
  }
}

void PlayerActions::Watch(uint32_t id, uint32_t cinematic) {
  World& land = *copies_.WorldOf(id);
  if (cinematic == 0) {
    land.StopWatching(id);
    return;
  }
  // One that doesn't start here plays without the shelter.
  if (land.Watch(id, cinematic).ok()) {
    LOG(INFO) << land.players().at(id).name << " watches cinematic "
              << cinematic;
  }
}

void PlayerActions::Talk(uint32_t id, const protocol::Talk& talk) {
  const World& land = *copies_.WorldOf(id);
  const Player& player = land.players().at(id);
  // NPC ids are per land.
  const auto found = land.townsfolk().all().find(talk.npc());
  if (found == land.townsfolk().all().end() || !found->second.talks) {
    metrics_.AddStory("refused");
    return;
  }
  const Npc& npc = found->second;
  if (!land.Reaches(At(player), At(npc), kTalkReach)) {
    metrics_.AddStory("refused");
    clients_.Refuse(id, Msg("You're too far away to talk to the $0.", Of(npc)));
    return;
  }
  const std::optional<std::string> words = CleanChat(talk.words());
  const std::optional<std::string> prompt =
      words ? StoryPrompt(*words) : std::nullopt;
  if (!words || !prompt) {
    metrics_.AddStory("refused");
    return;
  }
  const auto asked = std::chrono::steady_clock::now();
  if (!clients_.Allow(id, Limit::kStory)) {
    metrics_.AddStory("refused");
    // Translators: $0 is an NPC who tells stories.
    clients_.Refuse(
        id, Msg("The $0 needs a moment before the next story.", Of(npc)));
    return;
  }
  if (storyteller_ == nullptr) {
    metrics_.AddStory("refused");
    clients_.Send(id, NoStory(npc.kind));
    return;
  }
  LOG(INFO) << player.name << " asked the " << npc.name
            << " for a story: " << *words;
  storyteller_->Tell(*prompt, [this, id, asked, kind = npc.kind](
                                  const absl::StatusOr<std::string>& story) {
    // Clients translate the NPC's name. The story stays in English.
    protocol::World told;
    if (story.ok()) {
      metrics_.AddStory("told");
      metrics_.ObserveStory(std::chrono::steady_clock::now() - asked);
      for (const std::string& line : StoryLines(*story)) {
        if (const std::optional<std::string> clean = CleanChat(line)) {
          protocol::Chat* said = told.add_chat();
          said->set_npc(kind);
          said->set_text(*clean);
        }
      }
    } else {
      metrics_.AddStory("failed");
      LOG(ERROR) << "no story for player " << id << ": " << story.status();
      told = NoStory(kind);
    }
    // The player may have disconnected during inference.
    if (!told.chat().empty()) {
      clients_.Send(id, told);
    }
  });
}

void PlayerActions::Learn(uint32_t id, const protocol::Learn& learn) {
  World& land = *copies_.WorldOf(id);
  const absl::Status learned =
      land.townsfolk().Learn(id, learn.npc(), learn.skill());
  if (!learned.ok()) {
    clients_.Refuse(id, SentenceOf(learned));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " learned skill " << learn.skill();
}

void PlayerActions::Buy(uint32_t id, const protocol::Buy& buy) {
  // The next instance has already loaded the bag.
  if (stopped_) {
    return;
  }
  if (!clients_.Allow(id, Limit::kItem)) {
    clients_.Refuse(id, Msg("You're moving things too fast."));
    return;
  }
  World& land = *copies_.WorldOf(id);
  const absl::Status bought =
      land.townsfolk().Buy(id, buy.npc(), buy.item(), buy.count());
  if (!bought.ok()) {
    clients_.Refuse(id, SentenceOf(bought));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " bought "
            << std::max(buy.count(), 1u) << " of item " << buy.item();
}

void PlayerActions::TakeQuest(uint32_t id, const protocol::Quest& quest) {
  World& land = *copies_.WorldOf(id);
  const absl::Status taken = land.quests().Take(id, quest.npc(), quest.quest());
  if (!taken.ok()) {
    clients_.Refuse(id, SentenceOf(taken));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " took quest " << quest.quest();
}

void PlayerActions::Hear(uint32_t id, const protocol::Quest& quest) {
  World& land = *copies_.WorldOf(id);
  const absl::Status heard = land.quests().Hear(id, quest.npc(), quest.quest());
  if (!heard.ok()) {
    clients_.Refuse(id, SentenceOf(heard));
    return;
  }
  const Player& player = land.players().at(id);
  LOG(INFO) << player.name << " met the "
            << land.townsfolk().all().at(quest.npc()).name << " for quest "
            << quest.quest();
}

void PlayerActions::TurnIn(uint32_t id, const protocol::Quest& quest) {
  World& land = *copies_.WorldOf(id);
  const absl::Status turned =
      land.quests().TurnIn(id, quest.npc(), quest.quest());
  if (!turned.ok()) {
    clients_.Refuse(id, SentenceOf(turned));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " turned in quest "
            << quest.quest();
}

void PlayerActions::GiveUp(uint32_t id, uint32_t quest) {
  World& land = *copies_.WorldOf(id);
  const absl::Status given_up = land.quests().GiveUp(id, quest);
  if (!given_up.ok()) {
    clients_.Refuse(id, SentenceOf(given_up));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " gave up quest " << quest;
}

void PlayerActions::Item(uint32_t id, const protocol::ItemAction& action) {
  // The next instance has already loaded the bag.
  if (stopped_) {
    return;
  }
  if (!clients_.Allow(id, Limit::kItem)) {
    clients_.Refuse(id, Msg("You're moving things too fast."));
    return;
  }
  const absl::Status done = DoItem(*copies_.WorldOf(id), id, action);
  if (!done.ok()) {
    clients_.Refuse(id, SentenceOf(done));
  }
}

void PlayerActions::Trade(uint32_t id, const protocol::TradeAction& action) {
  if (stopped_) {
    return;
  }
  if (!clients_.Allow(id, Limit::kItem)) {
    clients_.Refuse(id, Msg("You're moving things too fast."));
    return;
  }
  World& land = *copies_.WorldOf(id);
  absl::Status done;
  switch (action.action_case()) {
    case protocol::TradeAction::kAsk:
      done = land.trading().Ask(id, action.ask());
      break;
    case protocol::TradeAction::kOffer:
      done = land.trading().Offer(id, action.offer());
      break;
    case protocol::TradeAction::kReady: {
      const absl::Time asked = absl::Now();
      const protocol::Trade offers = land.trading().Of(id);
      const absl::StatusOr<uint32_t> traded =
          land.trading().Ready(id, action.ready(), action.revision());
      done = traded.status();
      // Save both bags in one transaction before confirming.
      if (traded.value_or(0) == 0) {
        break;
      }
      // The saver continues this trace up to MySQL.
      Span span = StartSpan("trade", SpanKind::kServer, SpanContext(), asked);
      const Traded record{.id = RandomHex(),
                          .player = id,
                          .player_gave = offers.yours(),
                          .partner = *traded,
                          .partner_gave = offers.theirs()};
      span.SetAttribute("nanommo.trade", record.id);
      span.SetAttribute("nanommo.player", id);
      span.SetAttribute("nanommo.partner", *traded);
      // Disconnect both on a failed save, or the items would be duplicated.
      const absl::StatusOr<std::set<uint32_t>> lost =
          held_.Save({id, *traded}, record);
      if (!lost.ok() || !lost->empty()) {
        span.SetError(lost.ok()
                          ? "a side's lease isn't this instance's any more"
                          : lost.status().ToString());
        // Dropped without saving. Both reload their last state from Redis.
        const std::string name = land.players().at(id).name;
        const std::string partner = land.players().at(*traded).name;
        held_.Drop(
            id, "trade",
            absl::StrCat("their trade with ", partner, " couldn't be saved"));
        held_.Drop(
            *traded, "trade",
            absl::StrCat("their trade with ", name, " couldn't be saved"));
        return;
      }
      break;
    }
    case protocol::TradeAction::kCancel:
      land.trading().Cancel(id);
      break;
    case protocol::TradeAction::ACTION_NOT_SET:
      return;
  }
  if (!done.ok()) {
    clients_.Refuse(id, SentenceOf(done));
  }
}

void PlayerActions::Duel(uint32_t id, const protocol::DuelAction& action) {
  if (stopped_) {
    return;
  }
  if (!clients_.Allow(id, Limit::kDuel)) {
    clients_.Refuse(id, Msg("You're asking for duels too fast."));
    return;
  }
  World& land = *copies_.WorldOf(id);
  absl::Status done;
  switch (action.action_case()) {
    case protocol::DuelAction::kAsk:
      done = land.dueling().Ask(id, action.ask());
      break;
    case protocol::DuelAction::kAccept:
      done = land.dueling().Answer(id, true);
      break;
    case protocol::DuelAction::kDecline:
      done = land.dueling().Answer(id, false);
      break;
    case protocol::DuelAction::kYield:
      done = land.dueling().GiveUp(id);
      break;
    case protocol::DuelAction::ACTION_NOT_SET:
      return;
  }
  if (!done.ok()) {
    clients_.Refuse(id, SentenceOf(done));
  }
}

void PlayerActions::Craft(uint32_t id, const protocol::CraftAction& action) {
  if (stopped_) {
    return;
  }
  if (!clients_.Allow(id, Limit::kCraft)) {
    clients_.Refuse(id, Msg("You're crafting too fast."));
    return;
  }
  const absl::Status done = DoCraft(*copies_.WorldOf(id), id, action);
  if (!done.ok()) {
    clients_.Refuse(id, SentenceOf(done));
  }
}

void PlayerActions::Fish(uint32_t id, const protocol::FishAction& action) {
  if (stopped_) {
    return;
  }
  if (!clients_.Allow(id, Limit::kCraft)) {
    clients_.Refuse(id, Msg("You're fishing too fast."));
    return;
  }
  const absl::Status done = DoFish(*copies_.WorldOf(id), id, action);
  if (!done.ok()) {
    clients_.Refuse(id, SentenceOf(done));
  }
}

void PlayerActions::Harvest(uint32_t id, uint32_t node) {
  if (stopped_) {
    return;
  }
  if (!clients_.Allow(id, Limit::kCraft)) {
    clients_.Refuse(id, Msg("You're harvesting too fast."));
    return;
  }
  const absl::Status done = DoHarvest(*copies_.WorldOf(id), id, node);
  if (!done.ok()) {
    clients_.Refuse(id, SentenceOf(done));
  }
}

void PlayerActions::Sit(uint32_t id, uint32_t seat) {
  if (stopped_) {
    return;
  }
  if (!clients_.Allow(id, Limit::kSit)) {
    clients_.Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  const absl::Status done = DoSit(*copies_.WorldOf(id), id, seat);
  if (!done.ok()) {
    clients_.Refuse(id, SentenceOf(done));
  }
}

void PlayerActions::Use(uint32_t id, uint32_t device) {
  if (stopped_) {
    return;
  }
  if (!clients_.Allow(id, Limit::kCraft)) {
    clients_.Refuse(id, Msg("You're doing that too fast."));
    return;
  }
  const absl::Status done = DoUse(*copies_.WorldOf(id), id, device);
  if (!done.ok()) {
    clients_.Refuse(id, SentenceOf(done));
  }
}

void PlayerActions::Claim(std::set<uint32_t> ids) {
  if (deliveries_ == nullptr || ids.empty()) {
    return;
  }
  deliveries_->Claim(
      std::move(ids),
      [this](const absl::StatusOr<std::vector<Delivery>>& claimed) {
        if (!claimed.ok()) {
          LOG(ERROR) << "couldn't claim deliveries: " << claimed.status();
          return;
        }
        for (const Delivery& delivery : *claimed) {
          Deliver(delivery);
        }
      });
}

void PlayerActions::Deliver(const Delivery& delivery) {
  const uint32_t id = delivery.player;
  World* land = held_.Holds(id) && !stopped_ ? copies_.WorldOf(id) : nullptr;
  if (land == nullptr) {
    deliveries_->Return(delivery.id, false);
    return;
  }
  const absl::Status handed =
      land->bags().Deliver(id, delivery.item, delivery.count, delivery.price);
  if (handed.ok()) {
    LOG(INFO) << land->players().at(id).name << " got delivery " << delivery.id;
    waiting_.erase(delivery.id);
    return;
  }
  const bool waits = absl::IsResourceExhausted(handed);
  if (!waits) {
    clients_.Refuse(id, SentenceOf(handed));
  } else if (waiting_.insert(delivery.id).second) {
    clients_.Notify(id, SentenceOf(handed));
  }
  deliveries_->Return(delivery.id, !waits);
}

}  // namespace nanommo
