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

/// The worlds that pages may reach, from Consul once a second, on its own
/// thread. The list belongs to the io_context's thread.
class WorldList {
 public:
  using Clock = std::chrono::steady_clock;
  using Fetch = std::function<absl::StatusOr<std::vector<ListedWorld>>()>;

  /// A list this old refuses all worlds.
  static constexpr std::chrono::seconds kStale{10};

  WorldList(asio::io_context& io, Fetch fetch);

  WorldList(const WorldList&) = delete;
  WorldList& operator=(const WorldList&) = delete;

  /// Destroy it once the io_context has stopped.
  ~WorldList();

  void Start();

  /// On the io_context's thread. An error keeps the list from before.
  void Take(absl::StatusOr<std::vector<ListedWorld>> worlds,
            Clock::time_point at);

  /// NotFound when it isn't listed, and Unavailable for a stale list.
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
