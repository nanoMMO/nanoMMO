#ifndef NANOMMO_TOOLS_BOT_WAR_H_
#define NANOMMO_TOOLS_BOT_WAR_H_

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "common/protocol/nanommo.pb.h"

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

/// The leader's next guild action, nullopt when done.
std::optional<protocol::GuildAction> Enlist(const Side& side,
                                            const protocol::Guild& guild,
                                            std::size_t& next);

/// Player id, or 0. within is in meters.
uint32_t NearestEnemy(const Side& side, const protocol::World& seen, float x,
                      float z,
                      float within = std::numeric_limits<float>::max());

/// Guild that proposes a war in this line of guild chat, or empty.
std::string AsksToWar(const protocol::Chat& line);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_WAR_H_
