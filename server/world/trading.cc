#include "server/world/trading.h"

#include <algorithm>
#include <string_view>

#include "absl/strings/match.h"

#include "common/protocol/messages.h"

namespace nanommo {

absl::Status Trading::Ask(uint32_t id, std::string_view name) {
  const auto player = scene_.players().find(id);
  const auto other =
      std::ranges::find_if(scene_.players(), [name](const auto& entry) {
        return absl::EqualsIgnoreCase(entry.second.name, name);
      });
  if (player == scene_.players().end() || other == scene_.players().end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody of that name is here."));
  }
  if (other == player) {
    return Refusal(absl::StatusCode::kInvalidArgument,
                   Msg("You can't trade with yourself."));
  }
  const Part asker = Name(player->second.name);
  const Part asked = Name(other->second.name);
  if (!scene_.Reaches(At(player->second), At(other->second), kReach)) {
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
    scene_.Tell(other->first,
                Msg("$0 asks to trade. Type /trade $0 to say yes.", asker));
    scene_.Tell(id, Msg("You asked $0 to trade.", asked));
  } else {
    // Cancel crafting, since the offered items may be ingredients.
    scene_.Interrupt(id, player->second);
    scene_.Interrupt(other->first, other->second);
  }
  return absl::OkStatus();
}

absl::Status Trading::Offer(uint32_t id, const protocol::TradeOffer& offer) {
  const auto player = scene_.players().find(id);
  if (player == scene_.players().end()) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("There's nobody to trade."));
  }
  return trades_.Offer(id, player->second.inventory, scene_.content().items,
                       offer);
}

absl::StatusOr<uint32_t> Trading::Ready(uint32_t id, bool ready,
                                        uint32_t revision) {
  const uint32_t other = trades_.With(id);
  if (other == 0) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You're not trading with anyone."));
  }
  Player& player = scene_.players().at(id);
  Player& them = scene_.players().at(other);
  if (ready && !scene_.Reaches(At(player), At(them), kReach)) {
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
  const absl::Status traded = trades_.Complete(
      id, player.inventory, them.inventory, scene_.content().items);
  if (!traded.ok()) {
    scene_.Refuse(other, SentenceOf(traded));
    return traded;
  }
  scene_.Tell(id, Msg("You traded with $0.", Name(them.name)));
  scene_.Tell(other, Msg("You traded with $0.", Name(player.name)));
  return other;
}

void Trading::Cancel(uint32_t id) {
  if (const uint32_t other = trades_.End(id); other != 0) {
    scene_.Tell(other, Msg("$0 called the trade off.",
                           Name(scene_.players().at(id).name)));
  }
}

void Trading::Leave(uint32_t id) {
  if (const uint32_t other = trades_.End(id); other != 0) {
    scene_.Tell(other, Msg("$0 has gone, so the trade's off.",
                           Name(scene_.players().at(id).name)));
  }
}

protocol::Trade Trading::Of(uint32_t id) const {
  protocol::Trade trade;
  if (const uint32_t other = trades_.With(id); other != 0) {
    trade.set_partner(scene_.players().at(other).name);
    *trade.mutable_yours() = trades_.SideOf(id);
    *trade.mutable_theirs() = trades_.SideOf(other);
    trade.set_revision(trades_.RevisionOf(id));
  }
  return trade;
}

}  // namespace nanommo
