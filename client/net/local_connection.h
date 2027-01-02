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
#include "common/protocol/drops.h"
#include "common/protocol/nanommo.pb.h"
#include "common/protocol/parts.h"
#include "server/net/drop_news.h"
#include "server/net/harvest_news.h"
#include "server/net/interest.h"
#include "server/world/inputs.h"
#include "server/world/weather.h"
#include "server/world/world.h"

namespace nanommo {

/// In-process world for offline play, stepped in Poll(). Isn't saved.
class LocalConnection final : public Link {
 public:
  /// With `joined`, a land of the continent has the neighbors around it.
  LocalConnection(const Content& content, std::string name, int land = 0,
                  bool joined = false);

  void Poll() override;
  void Send(const protocol::Input& input) override;
  bool connected() const override { return true; }
  const protocol::World& world() const override { return shown_; }
  const std::deque<protocol::Chat>& chat() const override { return chat_; }
  void KeepChat(const std::deque<protocol::Chat>& earlier) override;
  void TellSeen(protocol::Input& input) const override {
    parts_.TellSeen(input);
  }
  const std::optional<protocol::Move>& move() const override { return move_; }
  const protocol::Inventory& inventory() const override { return inventory_; }
  const protocol::Quests& quests() const override { return quests_; }
  const protocol::Guild& guild() const override { return guild_; }
  const protocol::Trade& trade() const override { return trade_; }
  const protocol::Duel& duel() const override { return duel_; }
  const protocol::Party& party() const override { return party_; }
  const protocol::Friends& friends() const override { return friends_; }
  const SeenDrops& drops() const override { return drops_; }
  std::vector<SeenDrops::Taken> TakeTaken() override {
    return drops_.TakeTaken();
  }
  const SeenHarvests& harvests() const override { return harvests_; }
  std::vector<protocol::Event> TakeEvents() override;
  std::optional<protocol::GuildInvite> TakeInvite() override;

  void Reload(const absl::StatusOr<Content>& content,
              const std::vector<std::string>& saved);

 private:
  std::unique_ptr<World> Made() const;
  void Spawn();
  void Tick();
  void Show();
  void Notify(const std::string& text,
              protocol::Channel channel = protocol::CHANNEL_WORLD);
  void Notify(const protocol::Message& message,
              protocol::Channel channel = protocol::CHANNEL_WORLD,
              bool refused = false);
  void Refuse(const std::string& why);
  void Say(const std::string& name, const std::string& text,
           protocol::Channel channel = protocol::CHANNEL_WORLD);
  void Add(protocol::Chat line);

  static constexpr uint32_t kYou = 1;
  static constexpr uint32_t kSeed = 1;

  int land_;
  bool joined_;
  std::shared_ptr<const Content> content_;
  /// Made anew by Reload().
  std::unique_ptr<World> world_;
  // Weather and time set with the game master commands.
  SkyOverride sky_;
  Inputs inputs_;
  Cells npc_cells_;
  Views views_;
  std::chrono::steady_clock::time_point next_tick_;
  int ticks_ = 0;
  Parts parts_;
  SeenDrops drops_;
  std::optional<DropsTold> told_drops_;
  SeenHarvests harvests_;
  std::optional<uint32_t> told_harvests_;
  protocol::World shown_;
  std::deque<protocol::Chat> chat_;
  std::optional<protocol::Move> move_;
  protocol::Inventory inventory_;
  protocol::Quests quests_;
  protocol::Guild guild_;
  protocol::Trade trade_;
  protocol::Duel duel_;
  protocol::Party party_;
  protocol::Friends friends_;
  std::vector<protocol::Event> events_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_NET_LOCAL_CONNECTION_H_
