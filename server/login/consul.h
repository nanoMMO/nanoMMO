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
  /// ClientHash of the content.
  uint64_t content = 0;
  /// Unix seconds.
  int64_t started = 0;
  bool campus = false;
  /// Unix seconds, 0 while Campus Martius is closed.
  int64_t closes = 0;
  /// Unix seconds, 0 without a lobby phase.
  int64_t fights = 0;
};

/// Times in Unix seconds. closes is 0 while Campus Martius is closed.
struct CampusListing {
  std::string host;
  uint16_t port = 0;
  int64_t closes = 0;
  int64_t fights = 0;
};

struct WorldInstance {
  std::string public_host;
  uint16_t port = 0;
  /// Address on Consul's network.
  std::string address;
};

/// With the port, since a world has two instances during a handover.
std::string InstanceId(const WorldRegistration& world);

class Consul {
 public:
  static constexpr uint16_t kPort = 8500;

  explicit Consul(std::string host) : host_(std::move(host)) {}

  /// A new check starts as passing. Registering again keeps the status.
  absl::Status Register(const WorldRegistration& world) const;

  /// Heartbeat. The check turns critical 10 s after the last one. NotFound if
  /// Consul doesn't know the instance.
  absl::Status Pass(const std::string& instance) const;

  absl::Status Deregister(const std::string& instance) const;

  /// Newest healthy instance of each world, without Campus Martius.
  absl::StatusOr<std::vector<protocol::WorldListing>> Worlds() const;

  /// Newest healthy Campus Martius of the world, or nullopt.
  absl::StatusOr<std::optional<CampusListing>> Campus(
      std::string_view world) const;

  /// All healthy instances, Campus Martius included. For the gateway.
  absl::StatusOr<std::vector<WorldInstance>> Instances() const;

 private:
  absl::StatusOr<std::string> OwnAddress() const;
  absl::Status Put(const std::string& path, const std::string& body) const;
  absl::StatusOr<std::string> Get(const std::string& path) const;

  std::string host_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_LOGIN_CONSUL_H_
