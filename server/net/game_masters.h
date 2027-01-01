#ifndef NANOMMO_SERVER_NET_GAME_MASTERS_H_
#define NANOMMO_SERVER_NET_GAME_MASTERS_H_

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include "common/protocol/nanommo.pb.h"
#include "server/net/chat_service.h"
#include "server/net/clients.h"
#include "server/storage/battles.h"
#include "server/storage/storage_thread.h"
#include "server/world/copies.h"
#include "server/world/weather.h"

namespace nanommo {

/// Game master commands, and the reports players send to them.
class GameMasters {
 public:
  /// caller runs /battle in a regular world, nullptr without Campus Martius.
  GameMasters(std::string world, Battles* caller, StorageThread& storage,
              Copies& copies, Clients& clients, ChatService& chat);

  /// Character names.
  void SetNames(std::set<std::string> names) { names_ = std::move(names); }

  bool Contains(const std::string& name) const { return names_.contains(name); }

  void Act(uint32_t id, const protocol::Input& input);

  /// Mutes, reports, kicks and bans. Comes after the other actions, since a
  /// game master can kick or ban their character.
  void Moderate(uint32_t id, const protocol::Input& input);

  const SkyOverride& SkyOf(int land) { return skies_[land]; }

 private:
  bool IsMaster(uint32_t id) const;
  void Teleport(uint32_t id, const protocol::Position& to);
  void Summon(uint32_t id, const protocol::Summon& summon);
  void SideWith(uint32_t id, const protocol::Side& side);
  void StartOver(uint32_t id, const std::string& name);
  /// minutes of 0 takes the duration from the content.
  void CallBattle(uint32_t id, uint32_t minutes, std::optional<uint32_t> lobby);
  void GiveItem(uint32_t id, const protocol::Give& give);
  void GiveGold(uint32_t id, uint32_t gold);
  void Teach(uint32_t id, const std::string& skill);
  void Mute(uint32_t id, const protocol::Mute& mute);
  void Report(uint32_t id, const protocol::Report& report);
  void Kick(uint32_t id, const std::string& name);
  void Ban(uint32_t id, const std::string& name, bool banned);

  std::string world_;
  Battles* caller_;
  StorageThread& storage_;
  Copies& copies_;
  Clients& clients_;
  ChatService& chat_;
  std::set<std::string> names_;
  /// By land index.
  std::map<int, SkyOverride> skies_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_GAME_MASTERS_H_
