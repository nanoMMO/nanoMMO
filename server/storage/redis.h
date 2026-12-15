#ifndef NANOMMO_SERVER_STORAGE_REDIS_H_
#define NANOMMO_SERVER_STORAGE_REDIS_H_

#include <hiredis.h>

#include <chrono>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "absl/status/statusor.h"

namespace nanommo {

/// How long Redis has to answer, and what happens when it doesn't. A world's
/// tick waits for its saves and its leases, so a Redis that hangs would hang
/// every world.
struct RedisTimeouts {
  /// For connecting, and then for each reply.
  std::chrono::milliseconds answer{250};
  /// After Redis didn't answer in time, or couldn't be reached, each call
  /// fails at once for this long, without asking it, so that a tick pays for
  /// one timeout a second, not one each call.
  std::chrono::milliseconds fail_fast{1000};
};

class Redis {
 public:
  /// Connects to Redis, or returns why it couldn't.
  static absl::StatusOr<std::unique_ptr<Redis>> Create(
      const std::string& host, int port = 6379, RedisTimeouts timeouts = {});
  ~Redis();

  Redis(const Redis&) = delete;
  Redis& operator=(const Redis&) = delete;

  /// Returns the reply as text, or NotFound for nil. A lost connection fails
  /// the command, the next reconnecting, while a timeout fails as Unavailable,
  /// as do those after until fail_fast ends, and drops the connection.
  absl::StatusOr<std::string> Command(const std::vector<std::string>& words);

  /// Sends all the commands before reading any reply, so they share a single
  /// round trip. Each reply comes back as a list of values, empty for nil.
  absl::StatusOr<std::vector<std::vector<std::string>>> Pipeline(
      const std::vector<std::vector<std::string>>& commands);

  /// Runs the commands between MULTI and EXEC in one round trip, which Redis
  /// runs together without others' commands between, or not at all if it
  /// refused one. Fails if one of them failed.
  absl::Status Transaction(
      const std::vector<std::vector<std::string>>& commands);

  /// Runs the commands as Transaction does if each key holds its paired value,
  /// checked by Lua in the same round trip. Returns the keys that don't, having
  /// run none, and fails on a failed command without undoing the rest.
  absl::StatusOr<std::vector<std::string>> TransactionIf(
      const std::map<std::string, std::string>& holding,
      const std::vector<std::vector<std::string>>& commands);

  /// An entry of a stream: its id, and its fields and values, one after the
  /// other.
  struct Entry {
    std::string id;
    std::vector<std::string> fields;
  };

  /// Reads a stream with XREAD or XREADGROUP, returning its entries, or none
  /// when a wait ended empty. A BLOCK waits that long plus the timeout, and
  /// BLOCK 0 waits as long as Redis does, until an entry comes.
  absl::StatusOr<std::vector<Entry>> Read(
      const std::vector<std::string>& words);

 private:
  Redis(redisContext* context, RedisTimeouts timeouts)
      : context_(context), timeouts_(timeouts) {}

  /// Whether to ask Redis at all: not while failing fast, and only once the
  /// connection's back, if it was lost.
  absl::Status Ready();
  /// The next reply, or why there's none.
  absl::StatusOr<std::unique_ptr<redisReply, decltype(&freeReplyObject)>>
  NextReply();
  /// Fails each call at once for the timeouts' fail_fast.
  void FailFast();

  redisContext* context_;
  RedisTimeouts timeouts_;
  std::chrono::steady_clock::time_point failing_until_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_STORAGE_REDIS_H_
