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

/// A world's tick waits for Redis, and one that hangs would hang the worlds.
struct RedisTimeouts {
  std::chrono::milliseconds answer{250};
  /// After a timeout, calls fail at once for this long.
  std::chrono::milliseconds fail_fast{1000};
};

class Redis {
 public:
  static absl::StatusOr<std::unique_ptr<Redis>> Create(
      const std::string& host, int port = 6379, RedisTimeouts timeouts = {});
  ~Redis();

  Redis(const Redis&) = delete;
  Redis& operator=(const Redis&) = delete;

  /// NotFound for nil. A timeout is Unavailable and drops the connection,
  /// and fails the calls after it. A lost one connects again next time.
  absl::StatusOr<std::string> Command(const std::vector<std::string>& words);

  /// One round trip. Nil comes back as an empty value.
  absl::StatusOr<std::vector<std::vector<std::string>>> Pipeline(
      const std::vector<std::vector<std::string>>& commands);

  /// Between MULTI and EXEC. Fails if one of the commands failed.
  absl::Status Transaction(
      const std::vector<std::vector<std::string>>& commands);

  /// Runs the commands if each key holds its value. Returns those that don't,
  /// having run none.
  absl::StatusOr<std::vector<std::string>> TransactionIf(
      const std::map<std::string, std::string>& holding,
      const std::vector<std::vector<std::string>>& commands);

  /// The fields and values are one after the other.
  struct Entry {
    std::string id;
    std::vector<std::string> fields;
  };

  /// XREAD or XREADGROUP. None when the wait ended. BLOCK 0 waits forever.
  absl::StatusOr<std::vector<Entry>> Read(
      const std::vector<std::string>& words);

 private:
  Redis(redisContext* context, RedisTimeouts timeouts)
      : context_(context), timeouts_(timeouts) {}

  /// Fails while failing fast, and connects again after a lost connection.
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
