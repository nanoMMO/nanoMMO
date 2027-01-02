#ifndef NANOMMO_SERVER_STORAGE_REDIS_H_
#define NANOMMO_SERVER_STORAGE_REDIS_H_

#include <chrono>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <hiredis.h>
#include "absl/status/statusor.h"

namespace nanommo {

/// Bounds how long a call can block the tick.
struct RedisTimeouts {
  std::chrono::milliseconds answer{250};
  /// After a timeout, calls fail immediately for this long.
  std::chrono::milliseconds fail_fast{1000};
};

class Redis {
 public:
  static absl::StatusOr<std::unique_ptr<Redis>> Create(
      const std::string& host, int port = 6379, RedisTimeouts timeouts = {});
  ~Redis();

  Redis(const Redis&) = delete;
  Redis& operator=(const Redis&) = delete;

  /// NotFound for nil. A timeout is Unavailable, and calls fail for the next
  /// fail_fast. A lost connection is reopened by the next call.
  absl::StatusOr<std::string> Command(const std::vector<std::string>& words);

  /// One round trip. Nil is returned as an empty value.
  absl::StatusOr<std::vector<std::vector<std::string>>> Pipeline(
      const std::vector<std::vector<std::string>>& commands);

  /// MULTI/EXEC. Returns an error if a command failed.
  absl::Status Transaction(
      const std::vector<std::vector<std::string>>& commands);

  /// Runs the commands if the keys have these values, else returns those that
  /// don't.
  absl::StatusOr<std::vector<std::string>> TransactionIf(
      const std::map<std::string, std::string>& holding,
      const std::vector<std::vector<std::string>>& commands);

  /// fields alternates names and values.
  struct Entry {
    std::string id;
    std::vector<std::string> fields;
  };

  /// XREAD or XREADGROUP. Empty if BLOCK expired. BLOCK 0 waits forever.
  absl::StatusOr<std::vector<Entry>> Read(
      const std::vector<std::string>& words);

 private:
  Redis(redisContext* context, RedisTimeouts timeouts)
      : context_(context), timeouts_(timeouts) {}

  /// Fails during fail_fast, and reconnects if the connection was lost.
  absl::Status Ready();
  absl::StatusOr<std::unique_ptr<redisReply, decltype(&freeReplyObject)>>
  NextReply();
  void FailFast();

  redisContext* context_;
  RedisTimeouts timeouts_;
  std::chrono::steady_clock::time_point failing_until_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_STORAGE_REDIS_H_
