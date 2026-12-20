#ifndef NANOMMO_SERVER_LOGIN_CONSUL_H_
#define NANOMMO_SERVER_LOGIN_CONSUL_H_

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A world, as it registers with Consul.
struct WorldRegistration {
  std::string name;
  std::string public_host;
  uint16_t port = 0;
  uint16_t metrics_port = 0;
  int players = 0;
  /// The ClientHash of the world's content.
  uint64_t content = 0;
  /// When the instance started, in seconds since the epoch.
  int64_t started = 0;
  /// Whether it's the world's Campus Martius, and when that closes, in seconds
  /// since the epoch, while it's open, or 0.
  bool campus = false;
  int64_t closes = 0;
  /// When its lobbies close and the fight starts, in seconds since the epoch,
  /// or 0 for an opening without lobbies or while it's closed.
  int64_t fights = 0;
};

/// A world's Campus Martius, where players reach it, and when it closes, in
/// seconds since the epoch, or 0 while it's closed.
struct CampusListing {
  std::string host;
  uint16_t port = 0;
  int64_t closes = 0;
  /// When its fight starts after its lobbies, in seconds since the epoch, or
  /// 0 without lobbies.
  int64_t fights = 0;
};

/// A world instance as players reach it, and as the servers do.
struct WorldInstance {
  std::string public_host;
  uint16_t port = 0;
  /// Its own address, on Consul's network.
  std::string address;
};

/// A world runs as two instances for a moment, while one hands its players
/// over to the other, so each instance registers under a name of its own, its
/// world's and its port's.
std::string InstanceId(const WorldRegistration& world);

class Consul {
 public:
  static constexpr uint16_t kPort = 8500;

  explicit Consul(std::string host) : host_(std::move(host)) {}

  /// Registers the world, or registers it again with its players. Its health
  /// check starts as passing, and keeps its status when it's registered again.
  absl::Status Register(const WorldRegistration& world) const;

  /// Passes the instance's health check, which turns critical ten seconds after
  /// the last pass. NotFound when Consul doesn't know the instance.
  absl::Status Pass(const std::string& instance) const;

  absl::Status Deregister(const std::string& instance) const;

  /// The worlds that pass their health checks, by name, with the host and
  /// port players reach them at: each world's newest instance, which isn't
  /// its Campus Martius.
  absl::StatusOr<std::vector<protocol::WorldListing>> Worlds() const;

  /// The world's Campus Martius, its newest that passes its health check, or
  /// nothing when it has none.
  absl::StatusOr<std::optional<CampusListing>> Campus(
      std::string_view world) const;

  /// Each world instance that passes its health check, by the host and port
  /// players reach it at, with its own address on Consul's network: what the
  /// gateway may connect a page to, and where, Campus Martius too.
  absl::StatusOr<std::vector<WorldInstance>> Instances() const;

 private:
  absl::StatusOr<std::string> OwnAddress() const;
  absl::Status Put(const std::string& path, const std::string& body) const;
  absl::StatusOr<std::string> Get(const std::string& path) const;

  std::string host_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_LOGIN_CONSUL_H_
