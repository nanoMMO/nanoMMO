#ifndef NANOMMO_CLIENT_NET_LOCAL_CONNECTION_H_
#define NANOMMO_CLIENT_NET_LOCAL_CONNECTION_H_

#include <chrono>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "absl/status/statusor.h"

#include "client/net/link.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/parts.h"
#include "server/net/interest.h"
#include "server/world/inputs.h"
#include "server/world/weather.h"
#include "server/world/world.h"

namespace nanommo {

/// A world of the client's own, without a server: the world's library, run
/// in the client at the server's tick, for one player, in the first land.
/// Nothing is saved, and there's nobody else.
class LocalConnection final : public Link {
 public:
  LocalConnection(const Content& content, std::string name, int land = 0);

  void Poll() override;
  void Send(const protocol::Input& input) override;
  bool connected() const override { return true; }
  const protocol::World& world() const override { return shown_; }
  const std::deque<protocol::Chat>& chat() const override { return chat_; }
  void KeepChat(const std::deque<protocol::Chat>& earlier) override;
  int64_t whole() const override { return parts_.whole(); }
  const std::optional<protocol::Move>& move() const override { return move_; }
  const protocol::Inventory& inventory() const override { return inventory_; }
  const protocol::Quests& quests() const override { return quests_; }
  const protocol::Guild& guild() const override { return guild_; }
  const protocol::Trade& trade() const override { return trade_; }
  const protocol::Duel& duel() const override { return duel_; }
  const protocol::Party& party() const override { return party_; }
  std::vector<protocol::Event> TakeEvents() override;
  std::optional<protocol::GuildInvite> TakeInvite() override;

  void Reload(const absl::StatusOr<Content>& content,
              const std::vector<std::string>& saved);

 private:
  void Spawn();
  void Tick();
  void Show();
  void Notify(const std::string& text,
              protocol::Channel channel = protocol::CHANNEL_WORLD);
  /// A sentence of the world's, as a server sends one.
  void Notify(const protocol::Message& message,
              protocol::Channel channel = protocol::CHANNEL_WORLD,
              bool refused = false);
  void Refuse(const std::string& why);
  void Say(const std::string& name, const std::string& text,
           protocol::Channel channel = protocol::CHANNEL_WORLD);
  /// Adds a line to the chat, which keeps the newest.
  void Add(protocol::Chat line);

  static constexpr uint32_t kYou = 1;
  static constexpr uint32_t kSeed = 1;

  int land_;
  std::shared_ptr<const Content> content_;
  World world_;
  // What the player, as a game master, has pinned over the land.
  SkyOverride sky_;
  Inputs inputs_;
  Cells npc_cells_;
  Views views_;
  std::chrono::steady_clock::time_point next_tick_;
  int ticks_ = 0;
  bool in_gate_ = false;
  Parts parts_;
  protocol::World shown_;
  std::deque<protocol::Chat> chat_;
  std::optional<protocol::Move> move_;
  protocol::Inventory inventory_;
  protocol::Quests quests_;
  protocol::Guild guild_;
  protocol::Trade trade_;
  protocol::Duel duel_;
  protocol::Party party_;
  std::vector<protocol::Event> events_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_LOCAL_CONNECTION_H_
