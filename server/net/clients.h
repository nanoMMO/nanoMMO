#ifndef NANOMMO_SERVER_NET_CLIENTS_H_
#define NANOMMO_SERVER_NET_CLIENTS_H_

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "absl/status/status.h"

#include "common/protocol/messages.h"
#include "common/protocol/nanommo.pb.h"
#include "server/net/session.h"
#include "server/net/token_bucket.h"
#include "server/telemetry/metrics.h"

namespace nanommo {

/// Actions with a rate limit per client.
enum class Limit { kChat, kStory, kItem, kGuild, kDuel, kCraft, kReport };

/// The logged-in clients by player id, with their sessions and rate limits.
/// Messages to a player who has left are dropped.
class Clients {
 public:
  explicit Clients(Metrics& metrics) : metrics_(metrics) {}

  void Add(uint32_t id, std::shared_ptr<Session> session);

  void Remove(uint32_t id);

  bool Has(uint32_t id) const { return clients_.contains(id); }

  std::vector<uint32_t> Ids() const;

  /// Returns false if the client has used up this limit.
  bool Allow(uint32_t id, Limit limit);

  void Send(uint32_t id, const protocol::World& message);

  /// shared is serialized once for several clients, own goes to this one.
  void Send(uint32_t id, std::shared_ptr<const std::string> shared,
            std::string own = {});

  void Close(uint32_t id);

  void Notify(uint32_t id, const Sentence& said,
              protocol::Channel channel = protocol::CHANNEL_WORLD);
  void Notify(uint32_t id, const protocol::Message& message,
              protocol::Channel channel = protocol::CHANNEL_WORLD,
              bool refused = false);

  /// MySQL errors read "try again", other refusals are sent as they are.
  void Refuse(uint32_t id, const absl::Status& why);
  void Refuse(uint32_t id, const Sentence& why,
              protocol::Channel channel = protocol::CHANNEL_WORLD);

 private:
  struct Client {
    std::shared_ptr<Session> session;
    std::map<Limit, TokenBucket> limits;
  };

  Metrics& metrics_;
  std::map<uint32_t, Client> clients_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_CLIENTS_H_
