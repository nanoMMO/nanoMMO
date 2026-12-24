#include <algorithm>
#include <chrono>
#include <cmath>
#include <set>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/match.h"

#include "common/protocol/messages.h"
#include "common/protocol/positions.h"
#include "server/world/field.h"
#include "server/world/world.h"

namespace nanommo {

absl::Status World::AskToDuel(uint32_t id, std::string_view name) {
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
                   Msg("You can't duel yourself."));
  }
  // A request back to the asker accepts.
  if (const Duels::Duel* duel = duels_.Of(id);
      duel != nullptr && duel->state == Duels::State::kAsked &&
      duel->challenged == id && duel->challenger == other->first) {
    return AnswerDuel(id, true);
  }
  const Part asker = Name(player->second.name);
  const Part asked = Name(other->second.name);
  if (!Reaches(At(player->second), At(other->second), Duels::kReach)) {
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
  Tell(other->first,
       Msg("$0 asks you to duel. Type /duel yes to say yes.", asker));
  Tell(id, Msg("You asked $0 to duel.", asked));
  return absl::OkStatus();
}

absl::Status World::AnswerDuel(uint32_t id, bool yes) {
  const Duels::Duel* duel = duels_.Of(id);
  if (duel == nullptr || duel->challenged != id ||
      duel->state != Duels::State::kAsked) {
    return Refusal(absl::StatusCode::kNotFound,
                   Msg("Nobody's asked you to duel."));
  }
  const uint32_t asker = duel->challenger;
  const Player& challenger = players_.at(asker);
  const Player& player = players_.at(id);
  if (!yes) {
    duels_.End(id);
    Tell(asker, Msg("$0 said no to a duel.", Name(player.name)));
    return absl::OkStatus();
  }
  if (!Reaches(At(player), At(challenger), Duels::kReach)) {
    return Refusal(
        absl::StatusCode::kOutOfRange,
        Msg("You're too far away to duel $0.", Name(challenger.name)));
  }
  duels_.Accept(id, At(challenger));
  for (const uint32_t duelist : {id, asker}) {
    Interrupt(duelist, players_.at(duelist));
    Dismount(players_.at(duelist));
  }
  return absl::OkStatus();
}

absl::Status World::Yield(uint32_t id) {
  const Duels::Duel* duel = duels_.Of(id);
  if (duel == nullptr) {
    return Refusal(absl::StatusCode::kNotFound, Msg("You're not in a duel."));
  }
  if (duel->state == Duels::State::kFighting) {
    Lose(id);
    return absl::OkStatus();
  }
  const uint32_t other = duels_.End(id);
  Tell(other, Msg("$0 called the duel off.", Name(players_.at(id).name)));
  return absl::OkStatus();
}

uint32_t World::CallOffDuel(uint32_t id) { return duels_.End(id); }

protocol::Duel World::DuelOf(uint32_t id) const {
  protocol::Duel shown;
  const Duels::Duel* duel = duels_.Of(id);
  if (duel == nullptr) {
    return shown;
  }
  const uint32_t other = duel->Against(id);
  shown.set_opponent(players_.at(other).name);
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

std::set<uint32_t> World::TakeDuelNews() { return duels_.TakeNews(); }

void World::SetWars(const std::vector<War>& wars) {
  wars_.clear();
  for (const War& war : wars) {
    wars_[war.challenger] = war;
    wars_[war.challenged] = war;
  }
}

bool Rivals(const Player& player, const Player& other) {
  return Lands()[player.land].battle && player.faction != 0 &&
         other.faction != 0 && player.faction != other.faction;
}

bool World::Hostile(uint32_t id, uint32_t other) const {
  const auto player = players_.find(id);
  const auto them = players_.find(other);
  if (player == players_.end() || them == players_.end() || other == id) {
    return false;
  }
  return other == duels_.Opponent(id) ||
         WarBetween(player->second, them->second) != nullptr ||
         Rivals(player->second, them->second);
}

const War* World::WarBetween(const Player& player, const Player& other) const {
  // Guild 0 is no guild.
  const auto war = wars_.find(player.guild);
  if (war == wars_.end() || war->second.Against(player.guild) != other.guild) {
    return nullptr;
  }
  return &war->second;
}

std::vector<WarKill> World::TakeWarKills() {
  return std::exchange(war_kills_, {});
}

void World::Referee(std::chrono::nanoseconds time) {
  for (const Duels::Duel& asked : duels_.Step(time)) {
    Tell(asked.challenger, Msg("$0 didn't answer, so there's no duel.",
                               Name(players_.at(asked.challenged).name)));
  }
  // Collected first, since Lose() erases from duels_.
  std::vector<uint32_t> losers;
  for (const auto& [challenger, duel] : duels_.all()) {
    if (duel.state != Duels::State::kFighting) {
      continue;
    }
    for (const uint32_t side : {duel.challenger, duel.challenged}) {
      const Player& player = players_.at(side);
      const bool strayed =
          std::hypot(player.x - duel.flag.x, player.z - duel.flag.z,
                     player.height - duel.flag.height) > Duels::kFlagReach;
      if (strayed) {
        Tell(side, Msg("You went too far from the flag."));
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

void World::Lose(uint32_t id) {
  const uint32_t winner = duels_.End(id);
  players_.at(id).target_player = 0;
  players_.at(winner).target_player = 0;
  Tell(id, Msg("$0 won the duel.", Name(players_.at(winner).name)));
  Tell(winner, Msg("You won the duel against $0.", Name(players_.at(id).name)));
}

}  // namespace nanommo
