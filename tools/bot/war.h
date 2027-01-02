#ifndef NANOMMO_TOOLS_BOT_WAR_H_
#define NANOMMO_TOOLS_BOT_WAR_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// One of two guilds at war with each other.
struct Side {
  std::string guild;
  std::string enemy;
  /// Names to invite. Empty for all but the leader.
  std::vector<std::string> recruits;
  bool leads = false;
  /// Members, the leader included.
  int size = 1;
  /// Meeting point before the charge.
  float camp_x = 0.0f;
  float camp_z = 0.0f;
};

/// A fresh leader hunts for the fee before it musters at camp.
bool NeedsFoundingGold(const Side& side, const protocol::Guild& guild,
                       uint32_t carried, uint32_t price);

/// The leader's next guild action, nullopt when done.
std::optional<protocol::GuildAction> Enlist(const Side& side,
                                            const protocol::Guild& guild,
                                            std::size_t& next);

/// Player id, or 0. within is in meters.
uint32_t NearestEnemy(const Side& side, const protocol::World& seen, float x,
                      float z,
                      float within = std::numeric_limits<float>::max());

/// Battlefield of two guilds of the town in the Meadows. Each gathers at a
/// camp for a moment, where the members change places, and both charge at the
/// same time, by the clock of the machine.
///
/// ```
///  gathers here                               gathers here
///    o o o     --- kCamp --- middle --- kCamp ---    o o o
///    o o o                                           o o o
/// ```
struct Battlefield {
  static constexpr Place kMiddle{.x = -85.0f, .z = -70.0f};
  /// Meters from the middle.
  static constexpr float kCamp = 15.0f;
  static constexpr float kReach = 24.0f;
  static constexpr std::chrono::seconds kWave{40};
  static constexpr std::chrono::seconds kGather{9};
  /// Of a bot in the lines of the camp.
  static constexpr std::chrono::seconds kStands{3};
};

/// Whether the guilds charge now, or gather.
bool Charges(std::chrono::system_clock::time_point now);

/// One of the places in the lines of a guild's camp.
Place CampOf(const Side& side, uint32_t number);

/// Place of a bot in the camp now, a new one each `Battlefield::kStands`.
Place PostOf(const Side& side, uint32_t number,
             std::chrono::system_clock::time_point now);

/// Next move of a bot at war. Fights enemies on the battlefield alone, so the
/// guilds let each other out of the square, where both return to life.
struct Sortie {
  /// Player id, or 0.
  uint32_t enemy = 0;
  Place to;
};
Sortie NextSortie(const Side& side, const protocol::World& seen, Place here,
                  uint32_t number, std::chrono::system_clock::time_point now);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_WAR_H_
