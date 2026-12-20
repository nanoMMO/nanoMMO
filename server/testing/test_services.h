#ifndef NANOMMO_SERVER_TESTING_TEST_SERVICES_H_
#define NANOMMO_SERVER_TESTING_TEST_SERVICES_H_

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "absl/status/statusor.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_split.h"
#include "asio/io_context.hpp"
#include "asio/ip/address_v4.hpp"
#include "asio/ip/tcp.hpp"
#include "gtest/gtest.h"

#include "server/storage/database.h"
#include "server/storage/redis.h"

namespace nanommo::testing {

/// MySQL at NANOMMO_MYSQL_HOST, or nullptr if that isn't set. If it's set and
/// we can't connect, the test fails.
inline std::unique_ptr<Database> TestDatabase() {
  const char* host = std::getenv("NANOMMO_MYSQL_HOST");
  if (host == nullptr) {
    return nullptr;
  }
  absl::StatusOr<std::unique_ptr<Database>> database =
      Database::Create(host, "nanommo", "nanommo", "nanommo");
  if (!database.ok()) {
    ADD_FAILURE() << database.status();
    return nullptr;
  }
  return *std::move(database);
}

/// How long a test waits for Redis, which on a shared CI runner can stall for
/// a moment as it writes its append-only file. The servers' 250 ms is for a
/// world tick, and a test that checks how they time out passes RedisTimeouts{}.
inline constexpr std::chrono::seconds kTestRedisAnswer{2};

/// The host and port of NANOMMO_REDIS_HOST, which can name its port as
/// host:port, as MySQL's can, for a Redis beside another on the same machine,
/// or 6379. Its host is empty when the variable isn't set.
inline std::pair<std::string, int> TestRedisAt() {
  const char* host = std::getenv("NANOMMO_REDIS_HOST");
  if (host == nullptr) {
    return {"", 0};
  }
  const std::vector<std::string> named = absl::StrSplit(host, ':');
  int port = 6379;
  if (named.size() == 2 && !absl::SimpleAtoi(named[1], &port)) {
    ADD_FAILURE() << "a Redis host's port that isn't a number: " << host;
  }
  return {named[0], port};
}

/// Redis at NANOMMO_REDIS_HOST, like TestDatabase.
inline std::unique_ptr<Redis> TestRedis(RedisTimeouts timeouts = {
                                            .answer = kTestRedisAnswer}) {
  const auto [host, port] = TestRedisAt();
  if (host.empty()) {
    return nullptr;
  }
  absl::StatusOr<std::unique_ptr<Redis>> redis =
      Redis::Create(host, port, timeouts);
  if (!redis.ok()) {
    ADD_FAILURE() << redis.status();
    return nullptr;
  }
  return *std::move(redis);
}

/// A port that takes connections, as the kernel does for a listening socket,
/// and never answers: a server that's hung, as it looks from outside.
class SilentListener {
 public:
  uint16_t port() const { return acceptor_.local_endpoint().port(); }

 private:
  asio::io_context io_;
  asio::ip::tcp::acceptor acceptor_{
      io_, asio::ip::tcp::endpoint(asio::ip::address_v4::loopback(), 0)};
};

inline std::string TestName() {
  return "test_" + std::to_string(std::random_device()() % 1000000000);
}

}  // namespace nanommo::testing

#endif  // NANOMMO_SERVER_TESTING_TEST_SERVICES_H_
