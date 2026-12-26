#include "tools/bot/war.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

std::optional<protocol::GuildAction> Enlist(const Side& side,
                                            const protocol::Guild& guild,
                                            std::size_t& next) {
  if (!side.leads) {
    return std::nullopt;
  }
  protocol::GuildAction action;
  if (guild.name().empty()) {
    action.set_create(side.guild);
    return action;
  }
  if (!guild.has_war()) {
    action.set_war(side.enemy);
    return action;
  }
  for (std::size_t tried = 0; tried < side.recruits.size(); ++tried) {
    const std::string& name = side.recruits[next++ % side.recruits.size()];
    if (std::ranges::none_of(guild.members(),
                             [&name](const protocol::GuildMember& member) {
                               return member.name() == name;
                             })) {
      action.set_invite(name);
      return action;
    }
  }
  return std::nullopt;
}

uint32_t NearestEnemy(const Side& side, const protocol::World& seen, float x,
                      float z, float within) {
  uint32_t nearest = 0;
  float best = within;
  for (const protocol::Player& player : seen.players()) {
    const float away = std::hypot(player.drawn_x() - x, player.drawn_z() - z);
    if (player.guild() == side.enemy &&
        player.motion() != protocol::MOTION_DEAD && away < best) {
      best = away;
      nearest = player.id();
    }
  }
  return nearest;
}

bool Charges(std::chrono::system_clock::time_point now) {
  return now.time_since_epoch() % Battlefield::kWave >= Battlefield::kGather;
}

Place CampOf(const Side& side, uint32_t number) {
  constexpr uint32_t kRow = 7;
  constexpr float kSpacing = 1.6f;
  const float way = side.guild < side.enemy ? -1.0f : 1.0f;
  const uint32_t place = number * 5 % (3 * kRow);
  const uint32_t row = place / kRow;
  const float back = static_cast<float>(row) * kSpacing;
  const float along = (static_cast<float>(place % kRow) - 3.0f) * kSpacing;
  return {.x = Battlefield::kMiddle.x + way * (Battlefield::kCamp + back),
          .z = Battlefield::kMiddle.z + along};
}

Place PostOf(const Side& side, uint32_t number,
             std::chrono::system_clock::time_point now) {
  // Bots next to each other in number set off a second apart.
  const auto turned = now.time_since_epoch() + std::chrono::seconds(number);
  return CampOf(side,
                number + static_cast<uint32_t>(turned / Battlefield::kStands));
}

Sortie NextSortie(const Side& side, const protocol::World& seen, Place here,
                  uint32_t number, std::chrono::system_clock::time_point now) {
  constexpr float kInTheCharge = 2.0f * Battlefield::kCamp;
  constexpr float kInTheCamp = 7.0f;
  const auto from_middle = [](Place at) {
    return std::hypot(at.x - Battlefield::kMiddle.x,
                      at.z - Battlefield::kMiddle.z);
  };
  const bool charges = Charges(now);
  const Place camp = PostOf(side, number, now);
  if (from_middle(here) > Battlefield::kReach) {
    return {.to = camp};
  }
  const uint32_t enemy = NearestEnemy(side, seen, here.x, here.z,
                                      charges ? kInTheCharge : kInTheCamp);
  const auto them =
      std::ranges::find(seen.players(), enemy, &protocol::Player::id);
  if (them != seen.players().end() &&
      from_middle({.x = them->drawn_x(), .z = them->drawn_z()}) <=
          Battlefield::kReach) {
    return {.enemy = enemy};
  }
  return {.to =
              charges ? Place{.x = Battlefield::kMiddle.x, .z = camp.z} : camp};
}

}  // namespace nanommo
