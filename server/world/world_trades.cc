#include <algorithm>
#include <set>
#include <string_view>

#include "absl/strings/match.h"

#include "common/protocol/messages.h"
#include "server/world/world.h"

namespace nanommo {

absl::Status World::AskToTrade(uint32_t id, std::string_view name) {
  const auto player = players_.find(id);
  const auto other = std::ranges::find_if(players_, [name](const auto& entry) {
    return absl::EqualsIgnoreCase(entry.second.name, name);
  });
  if (player == players_.end() || other == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody of that name is here."));
  }
  if (other == player) {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("You can't trade with yourself."));
  }
  const Part asker = Name(player->second.name);
  const Part asked = Name(other->second.name);
  if (!Reaches(At(player->second), At(other->second), kTradeReach)) {
    return Refusal(absl::StatusCode::kOutOfRange,
                   Msg("You're too far away to trade with $0.", asked));
  }
  if (trades_.With(id) != 0) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You're trading already."));
  }
  if (trades_.With(other->first) != 0) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("$0 is trading with someone already.", asked));
  }
  if (!trades_.Ask(id, other->first)) {
    // Translators: /trade is the chat's command, which stays as it is.
    Tell(other->first,
         Msg("$0 asks to trade. Type /trade $0 to say yes.", asker));
    Tell(id, Msg("You asked $0 to trade.", asked));
  } else {
    // Cancel crafting, since the offered items may be ingredients.
    Interrupt(id, player->second);
    Interrupt(other->first, other->second);
  }
  return absl::OkStatus();
}

absl::Status World::OfferToTrade(uint32_t id,
                                 const protocol::TradeOffer& offer) {
  const auto player = players_.find(id);
  if (player == players_.end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's nobody to trade."));
  }
  return trades_.Offer(id, player->second.inventory, content_->items, offer);
}

absl::StatusOr<uint32_t> World::ReadyToTrade(uint32_t id, bool ready,
                                             uint32_t revision) {
  const uint32_t other = trades_.With(id);
  if (other == 0) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You're not trading with anyone."));
  }
  Player& player = players_.at(id);
  Player& them = players_.at(other);
  if (ready && !Reaches(At(player), At(them), kTradeReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to trade with $0.", Name(them.name)));
  }
  const absl::StatusOr<bool> both = trades_.Ready(id, ready, revision);
  if (!both.ok()) {
    return both.status();
  }
  if (!*both) {
    return 0;
  }
  const absl::Status traded =
      trades_.Complete(id, player.inventory, them.inventory, content_->items);
  if (!traded.ok()) {
    Refuse(other, SentenceOf(traded));
    return traded;
  }
  Tell(id, Msg("You traded with $0.", Name(them.name)));
  Tell(other, Msg("You traded with $0.", Name(player.name)));
  return other;
}

void World::CancelTrade(uint32_t id) {
  if (const uint32_t other = trades_.End(id); other != 0) {
    Tell(other, Msg("$0 called the trade off.", Name(players_.at(id).name)));
  }
}

protocol::Trade World::TradeOf(uint32_t id) const {
  protocol::Trade trade;
  if (const uint32_t other = trades_.With(id); other != 0) {
    trade.set_partner(players_.at(other).name);
    *trade.mutable_yours() = trades_.SideOf(id);
    *trade.mutable_theirs() = trades_.SideOf(other);
    trade.set_revision(trades_.RevisionOf(id));
  }
  return trade;
}

std::set<uint32_t> World::TakeTradeNews() { return trades_.TakeNews(); }

}  // namespace nanommo
