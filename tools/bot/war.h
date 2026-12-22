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

/// A bot at war is in one of two guilds, and fights the other's players.
struct Side {
  std::string guild;
  std::string enemy;
  /// The names that the first bot asks in, and empty for the rest.
  std::vector<std::string> recruits;
  bool leads = false;
  /// With its leader.
  int size = 1;
  /// Where the bot waits for its side before the charge.
  float camp_x = 0.0f;
  float camp_z = 0.0f;
};

/// The leader's next step for its guild, if there's one left.
std::optional<protocol::GuildAction> Enlist(const Side& side,
                                            const protocol::Guild& guild,
                                            std::size_t& next);

/// By id, or 0 for none within so many meters.
uint32_t NearestEnemy(const Side& side, const protocol::World& seen, float x,
                      float z,
                      float within = std::numeric_limits<float>::max());

/// The guild that asks ours to war in a line of guild chat, or empty.
std::string AsksToWar(const protocol::Chat& line);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_WAR_H_
