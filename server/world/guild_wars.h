#ifndef NANOMMO_SERVER_WORLD_GUILD_WARS_H_
#define NANOMMO_SERVER_WORLD_GUILD_WARS_H_

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "server/world/units.h"
#include "server/world/wars.h"

namespace nanommo {

/// The guild wars that the server told a World about, and the kills in them.
class GuildWars {
 public:
  void Set(const std::vector<War>& wars);

  bool AtWar(uint32_t guild) const { return wars_.contains(guild); }

  /// nullptr at peace.
  const War* Between(const Player& player, const Player& other) const;

  void Count(WarKill kill) { kills_.push_back(std::move(kill)); }
  std::vector<WarKill> TakeKills() { return std::exchange(kills_, {}); }

 private:
  /// By guild id, with an entry for both sides. A guild has one war at a time.
  std::map<uint32_t, War> wars_;
  std::vector<WarKill> kills_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_GUILD_WARS_H_
