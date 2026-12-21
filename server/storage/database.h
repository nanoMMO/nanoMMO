#ifndef NANOMMO_SERVER_STORAGE_DATABASE_H_
#define NANOMMO_SERVER_STORAGE_DATABASE_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <mysql.h>
#include "absl/status/status.h"
#include "absl/status/statusor.h"

namespace nanommo {

struct CloseStatement {
  void operator()(MYSQL_STMT* statement) const { mysql_stmt_close(statement); }
};
using Statement = std::unique_ptr<MYSQL_STMT, CloseStatement>;

struct Result {
  std::vector<std::vector<std::string>> rows;
  uint64_t insert_id = 0;
  uint64_t affected_rows = 0;
};

/// A world's tick waits for some reads, and a MySQL that hangs would hang it.
struct MysqlTimeouts {
  std::chrono::seconds connect{1};
  /// Longer than the two seconds a statement waits for a lock.
  std::chrono::seconds answer{3};
  /// After a timeout, calls fail at once for this long.
  std::chrono::milliseconds fail_fast{5000};
};

class Database {
 public:
  static absl::StatusOr<std::unique_ptr<Database>> Create(
      const std::string& host, const std::string& user,
      const std::string& password, const std::string& name,
      MysqlTimeouts timeouts = {});
  ~Database();

  Database(const Database&) = delete;
  Database& operator=(const Database&) = delete;

  static constexpr std::size_t kMostReads = 64;

  /// Values bind to each ?. AlreadyExists for a duplicate key, Aborted for lock
  /// waits and deadlocks, and Unavailable for lost connections and timeouts.
  absl::StatusOr<Result> Run(std::string_view sql,
                             const std::vector<std::string>& values = {});

  /// Rolls back whole on a failure, and doesn't retry a lost connection.
  absl::Status Transaction(const std::function<absl::Status()>& statements);

 private:
  Database(std::string host, std::string user, std::string password,
           std::string name, MysqlTimeouts timeouts)
      : host_(std::move(host)),
        user_(std::move(user)),
        password_(std::move(password)),
        name_(std::move(name)),
        timeouts_(timeouts) {}

  absl::Status Connect();
  absl::StatusOr<Result> RunOnce(std::string_view sql,
                                 const std::vector<std::string>& values,
                                 std::chrono::steady_clock::time_point start);
  absl::Status Ready() const;
  /// Whether the call failed by its timeout, and not on a lost connection.
  bool TimedOut(std::chrono::steady_clock::time_point start) const;
  void Notice(const absl::Status& status,
              std::chrono::steady_clock::time_point start);
  absl::StatusOr<Result> Execute(MYSQL_STMT* statement,
                                 const std::vector<std::string>& values);

  std::string host_;
  std::string user_;
  std::string password_;
  std::string name_;
  MysqlTimeouts timeouts_;
  std::chrono::steady_clock::time_point failing_until_;
  MYSQL* mysql_ = nullptr;
  bool in_transaction_ = false;
  std::map<std::string, Statement, std::less<>> reads_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_STORAGE_DATABASE_H_
