#ifndef NANOMMO_SERVER_NET_HEARTBEAT_H_
#define NANOMMO_SERVER_NET_HEARTBEAT_H_

#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <tuple>

#include "asio/io_context.hpp"
#include "asio/steady_timer.hpp"
#include "asio/thread_pool.hpp"

#include "server/login/consul.h"
#include "server/net/server.h"

namespace nanommo {

/// Keeps an instance of a world in Consul, and tells its server where to send
/// players for Campus Martius, or home from there. The calls run on a thread
/// beside the game's, since they wait for Consul.
///
/// ```
///  thread of the game             thread of Consul               Consul
///  Beat(), every 2 s ---post----> Report() ---Register, Pass---> its check
///          |        ----post----> Look() <----Worlds, Campus---- the others
///          v                        |
///        Server <--------post-------+  SetHome, SetCampus
/// ```
class Heartbeat {
 public:
  static constexpr std::chrono::seconds kEvery{2};

  Heartbeat(asio::io_context& io, const Consul& consul, Server& server,
            WorldRegistration registration);

  void Start() { Beat(); }

  /// Waits for the calls in flight, and takes the instance out of Consul.
  void Stop();

 private:
  void Beat();

  // On Consul's thread.
  void Report(const WorldRegistration& now);
  void Look();

  asio::io_context& io_;
  const Consul& consul_;
  Server& server_;
  WorldRegistration registration_;
  asio::steady_timer timer_;
  /// Set while a call is in flight. The next beats skip it.
  std::atomic<bool> reporting_ = false;
  std::atomic<bool> looking_ = false;
  /// Consul's thread alone uses these two.
  std::optional<std::tuple<int, int64_t, int64_t>> listed_;
  std::string said_;
  /// Last, so its thread ends before the data it uses.
  asio::thread_pool thread_{1};
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_HEARTBEAT_H_
