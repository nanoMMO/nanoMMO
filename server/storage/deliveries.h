#ifndef NANOMMO_SERVER_STORAGE_DELIVERIES_H_
#define NANOMMO_SERVER_STORAGE_DELIVERIES_H_

#include <cstdint>
#include <functional>
#include <set>
#include <vector>

#include "absl/status/statusor.h"
#include "asio/io_context.hpp"
#include "asio/thread_pool.hpp"

#include "server/storage/database.h"

namespace nanommo {

struct Delivery {
  uint32_t id = 0;
  uint32_t player = 0;
  uint32_t item = 0;
  uint32_t count = 0;
  uint32_t price = 0;
};

class Deliveries {
 public:
  using Claimed = std::function<void(absl::StatusOr<std::vector<Delivery>>)>;

  Deliveries(asio::io_context& io, Database& database);

  void Claim(std::set<uint32_t> players, Claimed claimed);

  void Return(uint32_t id, bool refused);

 private:
  absl::StatusOr<std::vector<Delivery>> Take(const std::set<uint32_t>& players);

  asio::io_context& io_;
  Database& database_;
  asio::thread_pool thread_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_STORAGE_DELIVERIES_H_
