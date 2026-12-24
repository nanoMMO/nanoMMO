#include "server/world/guild_wars.h"

#include <vector>

namespace nanommo {

void GuildWars::Set(const std::vector<War>& wars) {
  wars_.clear();
  for (const War& war : wars) {
    wars_[war.challenger] = war;
    wars_[war.challenged] = war;
  }
}

const War* GuildWars::Between(const Player& player, const Player& other) const {
  // Guild 0 is no guild.
  const auto war = wars_.find(player.guild);
  if (war == wars_.end() || war->second.Against(player.guild) != other.guild) {
    return nullptr;
  }
  return &war->second;
}

}  // namespace nanommo
