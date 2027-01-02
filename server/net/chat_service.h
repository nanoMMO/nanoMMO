#ifndef NANOMMO_SERVER_NET_CHAT_SERVICE_H_
#define NANOMMO_SERVER_NET_CHAT_SERVICE_H_

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <string>

#include "common/protocol/nanommo.pb.h"
#include "server/net/clients.h"
#include "server/net/guild_service.h"
#include "server/storage/chat_log.h"
#include "server/storage/storage_thread.h"
#include "server/telemetry/metrics.h"
#include "server/world/copies.h"

namespace nanommo {

/// Chat in all channels, emotes, rolls and mutes.
class ChatService {
 public:
  /// Without a log, whispers to players who are offline are refused.
  ChatService(std::string world, ChatLog* log, StorageThread& storage,
              Copies& copies, Clients& clients, GuildService& guilds,
              Metrics& metrics);

  void Act(uint32_t id, const protocol::Input& input);

  void GuildSay(uint32_t id, const protocol::Input& input);

  /// On all instances of the world.
  void Mute(uint32_t id, std::chrono::minutes time);

  /// What another instance of the world told.
  void Hear(const ChatNews& news);

  /// The last lines, and the whispers that waited for this player.
  void SendEarlier(uint32_t id);

  /// Sends the lines said to the world since the last call.
  void SendLines();

 private:
  void Say(uint32_t id, const protocol::Input& input);
  void Whisper(uint32_t id, const protocol::Input& input);
  void SayNearby(uint32_t id, const protocol::Input& input);
  void Emote(uint32_t id, uint32_t emote);
  void Roll(uint32_t id, uint32_t most);

  /// The line with the sender, item link and map mark. Tells the player why if
  /// it's refused.
  std::optional<protocol::Chat> Compose(uint32_t id, const std::string& text,
                                        const protocol::Input& input,
                                        protocol::Channel channel);

  /// Resolves an item link. Empty without one, nullopt if the player doesn't
  /// hold the item.
  std::optional<items::Stack> Linked(uint32_t id, const items::Stack& link);

  bool Muted(uint32_t id);

  /// To a player who isn't on this instance. Looks the name up first, since
  /// MySQL has the spelling.
  void SendAway(uint32_t id, const std::string& name, protocol::Chat line);
  void Deliver(uint32_t id, uint32_t heard, protocol::Chat line);
  /// `playing` is whether another instance has them.
  void KeepWhisper(uint32_t id, const std::string& to, bool playing,
                   protocol::Chat line);
  void SendWaiting(uint32_t id);
  void RefuseUnknown(uint32_t id);

  void SendNearby(uint32_t id, const protocol::World& told);

  std::string world_;
  ChatLog* log_;
  StorageThread& storage_;
  Copies& copies_;
  Clients& clients_;
  GuildService& guilds_;
  Metrics& metrics_;
  protocol::World lines_;
  /// By player id. Kept across logins until the server stops.
  std::map<uint32_t, std::chrono::steady_clock::time_point> mutes_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_CHAT_SERVICE_H_
