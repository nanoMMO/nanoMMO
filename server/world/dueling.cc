#include "server/world/dueling.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string_view>
#include <vector>

#include "absl/strings/match.h"

#include "common/protocol/messages.h"
#include "common/protocol/positions.h"

namespace nanommo {

absl::Status Dueling::Ask(uint32_t id, std::string_view name) {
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
                   Msg("You can't duel yourself."));
  }
  // A request back to the asker accepts.
  if (const Duels::Duel* duel = duels_.Of(id);
      duel != nullptr && duel->state == Duels::State::kAsked &&
      duel->challenged == id && duel->challenger == other->first) {
    return Answer(id, true);
  }
  const Part asker = Name(player->second.name);
  const Part asked = Name(other->second.name);
  if (!scene_.Reaches(At(player->second), At(other->second), Duels::kReach)) {
    return Refusal(absl::StatusCode::kOutOfRange,
                   Msg("You're too far away to duel $0.", asked));
  }
  if (duels_.Of(id) != nullptr) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("You're in a duel already."));
  }
  if (duels_.Of(other->first) != nullptr) {
    return Refusal(absl::StatusCode::kFailedPrecondition,
                   Msg("$0 is in a duel already.", asked));
  }
  duels_.Ask(id, other->first);
  // Translators: /duel yes is the chat's command, which stays as it is.
  scene_.Tell(other->first,
              Msg("$0 asks you to duel. Type /duel yes to say yes.", asker));
  scene_.Tell(id, Msg("You asked $0 to duel.", asked));
  return absl::OkStatus();
}

absl::Status Dueling::Answer(uint32_t id, bool yes) {
  const Duels::Duel* duel = duels_.Of(id);
  if (duel == nullptr || duel->challenged != id ||
      duel->state != Duels::State::kAsked) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody's asked you to duel."));
  }
  const uint32_t asker = duel->challenger;
  const Player& challenger = scene_.players().at(asker);
  const Player& player = scene_.players().at(id);
  if (!yes) {
    duels_.End(id);
    scene_.Tell(asker, Msg("$0 said no to a duel.", Name(player.name)));
    return absl::OkStatus();
  }
  if (!scene_.Reaches(At(player), At(challenger), Duels::kReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to duel $0.", Name(challenger.name)));
  }
  duels_.Accept(id, At(challenger));
  for (const uint32_t duelist : {id, asker}) {
    scene_.Interrupt(duelist, scene_.players().at(duelist));
    scene_.Dismount(scene_.players().at(duelist));
  }
  return absl::OkStatus();
}

absl::Status Dueling::GiveUp(uint32_t id) {
  const Duels::Duel* duel = duels_.Of(id);
  if (duel == nullptr) {
    return Refusal(absl::StatusCode::kNotFound, Msg("You're not in a duel."));
  }
  if (duel->state == Duels::State::kFighting) {
    Lose(id);
    return absl::OkStatus();
  }
  const uint32_t other = duels_.End(id);
  scene_.Tell(other, Msg("$0 called the duel off.",
                         Name(scene_.players().at(id).name)));
  return absl::OkStatus();
}

void Dueling::Lose(uint32_t id) {
  const uint32_t winner = duels_.End(id);
  scene_.players().at(id).target_player = 0;
  scene_.players().at(winner).target_player = 0;
  scene_.Tell(id,
              Msg("$0 won the duel.", Name(scene_.players().at(winner).name)));
  scene_.Tell(winner, Msg("You won the duel against $0.",
                          Name(scene_.players().at(id).name)));
}

void Dueling::Leave(uint32_t id) {
  if (const uint32_t other = duels_.End(id); other != 0) {
    scene_.Tell(other, Msg("$0 has gone, so the duel's off.",
                           Name(scene_.players().at(id).name)));
  }
}

void Dueling::Step(std::chrono::nanoseconds time) {
  for (const Duels::Duel& asked : duels_.Step(time)) {
    scene_.Tell(asked.challenger,
                Msg("$0 didn't answer, so there's no duel.",
                    Name(scene_.players().at(asked.challenged).name)));
  }
  // Collected first, since Lose() erases from duels_.
  std::vector<uint32_t> losers;
  for (const auto& [challenger, duel] : duels_.all()) {
    if (duel.state != Duels::State::kFighting) {
      continue;
    }
    for (const uint32_t side : {duel.challenger, duel.challenged}) {
      const Player& player = scene_.players().at(side);
      const bool strayed =
          std::hypot(player.x - duel.flag.x, player.z - duel.flag.z,
                     player.height - duel.flag.height) > Duels::kFlagReach;
      if (strayed) {
        scene_.Tell(side, Msg("You went too far from the flag."));
      }
      if (strayed || player.motion == Motion::kDead) {
        losers.push_back(side);
        break;
      }
    }
  }
  for (const uint32_t loser : losers) {
    Lose(loser);
  }
}

bool Dueling::Begun(uint32_t id) const {
  const Duels::Duel* duel = duels_.Of(id);
  return duel != nullptr && duel->state != Duels::State::kAsked;
}

protocol::Duel Dueling::Of(uint32_t id) const {
  protocol::Duel shown;
  const Duels::Duel* duel = duels_.Of(id);
  if (duel == nullptr) {
    return shown;
  }
  const uint32_t other = duel->Against(id);
  shown.set_opponent(scene_.players().at(other).name);
  shown.set_opponent_id(other);
  switch (duel->state) {
    case Duels::State::kAsked:
      shown.set_state(duel->challenger == id ? protocol::DUEL_ASKING
                                             : protocol::DUEL_ASKED);
      return shown;
    case Duels::State::kCountdown:
      shown.set_state(protocol::DUEL_COUNTDOWN);
      shown.set_countdown(static_cast<uint32_t>(
          std::chrono::duration_cast<std::chrono::milliseconds>(duel->left)
              .count()));
      break;
    case Duels::State::kFighting:
      shown.set_state(protocol::DUEL_FIGHTING);
      break;
  }
  *shown.mutable_flag() = ToProtocol(duel->flag);
  return shown;
}

}  // namespace nanommo
