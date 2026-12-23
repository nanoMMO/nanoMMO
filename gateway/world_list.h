#ifndef NANOMMO_GATEWAY_WORLD_LIST_H_
#define NANOMMO_GATEWAY_WORLD_LIST_H_

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "absl/status/statusor.h"
#include "asio/io_context.hpp"
#include "asio/steady_timer.hpp"
#include "asio/thread_pool.hpp"

namespace nanommo {

struct ListedWorld {
  std::string public_host;
  uint16_t port = 0;
  std::string address;
};

/// Allowlist of worlds, read from Consul every second on a separate thread.
/// Accessed on the io_context thread.
class WorldList {
 public:
  using Clock = std::chrono::steady_clock;
  using Fetch = std::function<absl::StatusOr<std::vector<ListedWorld>>()>;

  /// Beyond this age all lookups fail.
  static constexpr std::chrono::seconds kStale{10};

  WorldList(asio::io_context& io, Fetch fetch);

  WorldList(const WorldList&) = delete;
  WorldList& operator=(const WorldList&) = delete;

  /// The io_context has to be stopped first.
  ~WorldList();

  void Start();

  /// Runs on the io_context thread. An error keeps the previous list.
  void Take(absl::StatusOr<std::vector<ListedWorld>> worlds,
            Clock::time_point at);

  /// NotFound for an unlisted world, Unavailable for a stale list.
  absl::StatusOr<std::string> Find(std::string_view public_host, uint16_t port,
                                   Clock::time_point now) const;

 private:
  void Ask();

  asio::io_context& io_;
  Fetch fetch_;
  asio::steady_timer timer_;
  asio::thread_pool thread_{1};
  std::vector<ListedWorld> worlds_;
  std::optional<Clock::time_point> fetched_;
  bool asking_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_GATEWAY_WORLD_LIST_H_
