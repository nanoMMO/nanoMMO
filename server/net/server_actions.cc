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
#include "common/protocol/framing.h"
#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "server/net/server.h"
#include "server/telemetry/tracing.h"
#include "server/world/inputs.h"
#include "server/world/stories.h"

namespace nanommo {

void Server::Talk(uint32_t id, const protocol::Talk& talk) {
  const World& land = *WorldOf(id);
  const Player& player = land.players().at(id);
  // NPC ids are per land.
  const auto found = land.npcs().find(talk.npc());
  if (found == land.npcs().end() || !found->second.talks) {
    metrics_.AddStory("refused");
    return;
  }
  const Npc& npc = found->second;
  if (!land.Reaches(At(player), At(npc), World::kTalkReach)) {
    metrics_.AddStory("refused");
    Refuse(id, Msg("You're too far away to talk to the $0.", Of(npc)));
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
  if (!limits_.at(id).story.Take(asked)) {
    metrics_.AddStory("refused");
    // Translators: $0 is an NPC who tells stories.
    Refuse(id, Msg("The $0 needs a moment before the next story.", Of(npc)));
    return;
  }
  LOG(INFO) << player.name << " asked the " << npc.name
            << " for a story: " << *words;
  storyteller_.Tell(*prompt, [this, id, asked, kind = npc.kind](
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
      protocol::Chat* said = told.add_chat();
      said->set_npc(kind);
      *said->mutable_message() =
          Msg("I can't think of a story right now.").message;
    }
    // The player may have disconnected during inference.
    const auto session = sessions_.find(id);
    if (session == sessions_.end()) {
      return;
    }
    if (!told.chat().empty()) {
      session->second->Send(Frame(told));
    }
  });
}

void Server::Learn(uint32_t id, const protocol::Learn& learn) {
  World& land = *WorldOf(id);
  const absl::Status learned = land.Learn(id, learn.npc(), learn.skill());
  if (!learned.ok()) {
    Refuse(id, SentenceOf(learned));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " learned skill " << learn.skill();
}

void Server::Buy(uint32_t id, const protocol::Buy& buy) {
  World& land = *WorldOf(id);
  const absl::Status bought = land.Buy(id, buy.npc(), buy.item());
  if (!bought.ok()) {
    Refuse(id, SentenceOf(bought));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " bought item " << buy.item();
}

void Server::TakeQuest(uint32_t id, const protocol::Quest& quest) {
  World& land = *WorldOf(id);
  const absl::Status taken = land.TakeQuest(id, quest.npc(), quest.quest());
  if (!taken.ok()) {
    Refuse(id, SentenceOf(taken));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " took quest " << quest.quest();
}

void Server::Hear(uint32_t id, const protocol::Quest& quest) {
  World& land = *WorldOf(id);
  const absl::Status heard = land.Hear(id, quest.npc(), quest.quest());
  if (!heard.ok()) {
    Refuse(id, SentenceOf(heard));
    return;
  }
  const Player& player = land.players().at(id);
  LOG(INFO) << player.name << " met the " << land.npcs().at(quest.npc()).name
            << " for quest " << quest.quest();
}

void Server::TurnIn(uint32_t id, const protocol::Quest& quest) {
  World& land = *WorldOf(id);
  const absl::Status turned = land.TurnIn(id, quest.npc(), quest.quest());
  if (!turned.ok()) {
    Refuse(id, SentenceOf(turned));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " turned in quest "
            << quest.quest();
}

void Server::GiveUp(uint32_t id, uint32_t quest) {
  World& land = *WorldOf(id);
  const absl::Status given_up = land.GiveUp(id, quest);
  if (!given_up.ok()) {
    Refuse(id, SentenceOf(given_up));
    return;
  }
  LOG(INFO) << land.players().at(id).name << " gave up quest " << quest;
}

void Server::Item(uint32_t id, const protocol::ItemAction& action) {
  // The next instance has already loaded the bag.
  if (handing_over_) {
    return;
  }
  if (!limits_.at(id).item.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're moving things too fast."));
    return;
  }
  const absl::Status done = DoItem(*WorldOf(id), id, action);
  if (!done.ok()) {
    Refuse(id, SentenceOf(done));
  }
}

void Server::Trade(uint32_t id, const protocol::TradeAction& action) {
  if (handing_over_) {
    return;
  }
  if (!limits_.at(id).item.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're moving things too fast."));
    return;
  }
  World& land = *WorldOf(id);
  absl::Status done;
  switch (action.action_case()) {
    case protocol::TradeAction::kAsk:
      done = land.AskToTrade(id, action.ask());
      break;
    case protocol::TradeAction::kOffer:
      done = land.OfferToTrade(id, action.offer());
      break;
    case protocol::TradeAction::kReady: {
      const absl::Time asked = absl::Now();
      const protocol::Trade offers = land.TradeOf(id);
      const absl::StatusOr<uint32_t> traded =
          land.ReadyToTrade(id, action.ready(), action.revision());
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
          Save({id, *traded}, record);
      if (!lost.ok() || !lost->empty()) {
        span.SetError(lost.ok()
                          ? "a side's lease isn't this instance's any more"
                          : lost.status().ToString());
        // Dropped without saving. Both reload their last state from Redis.
        const std::string name = land.players().at(id).name;
        const std::string partner = land.players().at(*traded).name;
        Drop(id, "trade",
             absl::StrCat("their trade with ", partner, " couldn't be saved"));
        Drop(*traded, "trade",
             absl::StrCat("their trade with ", name, " couldn't be saved"));
        return;
      }
      break;
    }
    case protocol::TradeAction::kCancel:
      land.CancelTrade(id);
      break;
    case protocol::TradeAction::ACTION_NOT_SET:
      return;
  }
  if (!done.ok()) {
    Refuse(id, SentenceOf(done));
  }
}

void Server::Duel(uint32_t id, const protocol::DuelAction& action) {
  if (handing_over_) {
    return;
  }
  if (!limits_.at(id).duel.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're asking for duels too fast."));
    return;
  }
  World& land = *WorldOf(id);
  absl::Status done;
  switch (action.action_case()) {
    case protocol::DuelAction::kAsk:
      done = land.AskToDuel(id, action.ask());
      break;
    case protocol::DuelAction::kAccept:
      done = land.AnswerDuel(id, true);
      break;
    case protocol::DuelAction::kDecline:
      done = land.AnswerDuel(id, false);
      break;
    case protocol::DuelAction::kYield:
      done = land.Yield(id);
      break;
    case protocol::DuelAction::ACTION_NOT_SET:
      return;
  }
  if (!done.ok()) {
    Refuse(id, SentenceOf(done));
  }
}

void Server::Craft(uint32_t id, const protocol::CraftAction& action) {
  if (handing_over_) {
    return;
  }
  if (!limits_.at(id).craft.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're crafting too fast."));
    return;
  }
  const absl::Status done = DoCraft(*WorldOf(id), id, action);
  if (!done.ok()) {
    Refuse(id, SentenceOf(done));
  }
}

void Server::Fish(uint32_t id, const protocol::FishAction& action) {
  if (handing_over_) {
    return;
  }
  if (!limits_.at(id).craft.Take(std::chrono::steady_clock::now())) {
    Refuse(id, Msg("You're fishing too fast."));
    return;
  }
  const absl::Status done = DoFish(*WorldOf(id), id, action);
  if (!done.ok()) {
    Refuse(id, SentenceOf(done));
  }
}

void Server::Claim(std::set<uint32_t> ids) {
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

void Server::Deliver(const Delivery& delivery) {
  const uint32_t id = delivery.player;
  World* land = leases_.contains(id) && !handing_over_ ? WorldOf(id) : nullptr;
  if (land == nullptr) {
    deliveries_->Return(delivery.id, false);
    return;
  }
  const absl::Status handed =
      land->Deliver(id, delivery.item, delivery.count, delivery.price);
  if (handed.ok()) {
    LOG(INFO) << land->players().at(id).name << " got delivery " << delivery.id;
    waiting_.erase(delivery.id);
    return;
  }
  const bool waits = absl::IsResourceExhausted(handed);
  if (!waits) {
    Refuse(id, SentenceOf(handed));
  } else if (waiting_.insert(delivery.id).second) {
    Notify(id, SentenceOf(handed));
  }
  deliveries_->Return(delivery.id, !waits);
}

}  // namespace nanommo
