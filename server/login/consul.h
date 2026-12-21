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

struct WorldRegistration {
  std::string name;
  std::string public_host;
  uint16_t port = 0;
  uint16_t metrics_port = 0;
  int players = 0;
  /// The ClientHash of the world's content.
  uint64_t content = 0;
  /// In seconds since the epoch.
  int64_t started = 0;
  /// In seconds since the epoch, or 0 while Campus Martius is closed.
  bool campus = false;
  int64_t closes = 0;
  /// In seconds since the epoch, or 0 without lobbies.
  int64_t fights = 0;
};

/// Times are in seconds since the epoch. Closes is 0 while it's closed.
struct CampusListing {
  std::string host;
  uint16_t port = 0;
  int64_t closes = 0;
  int64_t fights = 0;
};

struct WorldInstance {
  std::string public_host;
  uint16_t port = 0;
  /// Its own address, on Consul's network.
  std::string address;
};

/// By its world and port, as a world has two instances during a handover.
std::string InstanceId(const WorldRegistration& world);

class Consul {
 public:
  static constexpr uint16_t kPort = 8500;

  explicit Consul(std::string host) : host_(std::move(host)) {}

  /// A new check starts as passing, and keeps its status after that.
  absl::Status Register(const WorldRegistration& world) const;

  /// Turns critical ten seconds after the last pass. NotFound for an instance
  /// Consul doesn't know.
  absl::Status Pass(const std::string& instance) const;

  absl::Status Deregister(const std::string& instance) const;

  /// The newest healthy instance of each world, without Campus Martius.
  absl::StatusOr<std::vector<protocol::WorldListing>> Worlds() const;

  /// The world's newest healthy one, or none.
  absl::StatusOr<std::optional<CampusListing>> Campus(
      std::string_view world) const;

  /// All healthy ones with both addresses, Campus Martius too, for the gateway.
  absl::StatusOr<std::vector<WorldInstance>> Instances() const;

 private:
  absl::StatusOr<std::string> OwnAddress() const;
  absl::Status Put(const std::string& path, const std::string& body) const;
  absl::StatusOr<std::string> Get(const std::string& path) const;

  std::string host_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_LOGIN_CONSUL_H_
