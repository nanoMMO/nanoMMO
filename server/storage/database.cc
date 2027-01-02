#include "server/storage/database.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <errmsg.h>
#include <mysqld_error.h>
#include "absl/memory/memory.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_split.h"

#include "server/telemetry/tracing.h"

namespace nanommo {

namespace {

// Buffer per column value. Longer values take a second fetch.
constexpr int kValueSize = 256;

// A deadlock fails at once, and its victim can go on as soon as the other one
// has committed. A lock wait fails after 2 s, in which the storage thread has
// waited for long enough.
constexpr std::chrono::milliseconds kRetriesFor(500);

using Length = std::remove_pointer_t<decltype(MYSQL_BIND::length)>;

struct Value {
  std::array<char, kValueSize> bytes;
  Length length = 0;
  bool null = false;
};

absl::Status Error(unsigned int code, const char* message) {
  if (code == ER_DUP_ENTRY) {
    return absl::AlreadyExistsError(message);
  }
  // Both can be retried.
  if (code == ER_LOCK_WAIT_TIMEOUT || code == ER_LOCK_DEADLOCK) {
    return absl::AbortedError(absl::StrCat("MySQL gave up: ", message));
  }
  if (code == CR_SERVER_GONE_ERROR || code == CR_SERVER_LOST ||
      code == ER_CLIENT_INTERACTION_TIMEOUT) {
    return absl::UnavailableError(
        absl::StrCat("lost the connection to MySQL: ", message));
  }
  return absl::InternalError(absl::StrCat("MySQL error ", code, ": ", message));
}

bool LostADeadlock(const absl::Status& status,
                   std::chrono::steady_clock::time_point start) {
  return absl::IsAborted(status) &&
         std::chrono::steady_clock::now() - start < kRetriesFor;
}

absl::Status StatementError(MYSQL_STMT* statement) {
  return Error(mysql_stmt_errno(statement), mysql_stmt_error(statement));
}

// Named after the verb and the table, as "SELECT players".
Span StartStatement(std::string_view sql) {
  if (!InTrace()) {
    return Span();
  }
  std::string_view operation;
  std::string_view table;
  bool table_next = false;
  for (const std::string_view word :
       absl::StrSplit(sql, absl::ByAnyChar(" (),\n"), absl::SkipEmpty())) {
    if (operation.empty()) {
      operation = word;
      table_next = operation == "UPDATE";
    } else if (table_next && word != "SELECT") {
      table = word;
      break;
    } else {
      table_next = word == "FROM" || word == "INTO";
    }
  }
  Span span = StartChildSpan(absl::StrCat("mysql ", operation, " ", table),
                             SpanKind::kClient);
  span.SetAttribute("db.system", "mysql");
  span.SetAttribute("db.operation", operation);
  span.SetAttribute("db.sql.table", table);
  // Batch statements have thousands of placeholders.
  span.SetAttribute("db.statement", sql.substr(0, 300));
  return span;
}

absl::StatusOr<Statement> Prepare(MYSQL* mysql, std::string_view sql) {
  Statement statement(mysql_stmt_init(mysql));
  if (!statement) {
    return Error(mysql_errno(mysql), mysql_error(mysql));
  }
  if (mysql_stmt_prepare(statement.get(), sql.data(), sql.size()) != 0) {
    return StatementError(statement.get());
  }
  return statement;
}

}  // namespace

absl::StatusOr<std::unique_ptr<Database>> Database::Create(
    const std::string& host, const std::string& user,
    const std::string& password, const std::string& name,
    MysqlTimeouts timeouts) {
  std::unique_ptr<Database> database =
      absl::WrapUnique(new Database(host, user, password, name, timeouts));
  const absl::Status connected = database->Connect();
  if (!connected.ok()) {
    return connected;
  }
  return database;
}

absl::Status Database::Connect() {
  MYSQL* mysql = mysql_init(nullptr);
  if (mysql == nullptr) {
    return absl::ResourceExhaustedError("out of memory");
  }
  mysql_options(mysql, MYSQL_SET_CHARSET_NAME, "utf8mb4");
  const auto connect = static_cast<unsigned int>(timeouts_.connect.count());
  const auto answer = static_cast<unsigned int>(timeouts_.answer.count());
  mysql_options(mysql, MYSQL_OPT_CONNECT_TIMEOUT, &connect);
  mysql_options(mysql, MYSQL_OPT_READ_TIMEOUT, &answer);
  mysql_options(mysql, MYSQL_OPT_WRITE_TIMEOUT, &answer);
  // host or host:port.
  const std::vector<std::string> host = absl::StrSplit(host_, ':');
  unsigned int port = 0;
  if (host.size() == 2 && !absl::SimpleAtoi(host[1], &port)) {
    mysql_close(mysql);
    return absl::InvalidArgumentError(
        absl::StrCat("a MySQL host's port that isn't a number: ", host_));
  }
  if (mysql_real_connect(mysql, host[0].c_str(), user_.c_str(),
                         password_.c_str(), name_.c_str(), port, nullptr,
                         0) == nullptr) {
    const absl::Status status = absl::UnavailableError(
        absl::StrCat("couldn't connect to MySQL: ", mysql_error(mysql)));
    mysql_close(mysql);
    failing_until_ = std::chrono::steady_clock::now() + timeouts_.fail_fast;
    return status;
  }
  // Seconds. Logins wait behind a locked query, and the default is 50.
  if (mysql_query(mysql, "SET SESSION innodb_lock_wait_timeout = 2") != 0) {
    const absl::Status status = Error(mysql_errno(mysql), mysql_error(mysql));
    mysql_close(mysql);
    return status;
  }
  // Prepared statements belong to the old connection.
  reads_.clear();
  mysql_close(mysql_);
  mysql_ = mysql;
  return absl::OkStatus();
}

Database::~Database() {
  reads_.clear();
  mysql_close(mysql_);
}

absl::Status Database::Ready() const {
  if (std::chrono::steady_clock::now() < failing_until_) {
    return absl::UnavailableError(
        "MySQL didn't answer a moment ago, so it isn't asked yet");
  }
  return absl::OkStatus();
}

bool Database::TimedOut(std::chrono::steady_clock::time_point start) const {
  return std::chrono::steady_clock::now() - start >= timeouts_.answer;
}

void Database::Notice(const absl::Status& status,
                      std::chrono::steady_clock::time_point start) {
  if (absl::IsUnavailable(status) && TimedOut(start)) {
    failing_until_ = std::chrono::steady_clock::now() + timeouts_.fail_fast;
  }
}

absl::StatusOr<Result> Database::Run(std::string_view sql,
                                     const std::vector<std::string>& values) {
  const Span span = StartStatement(sql);
  if (const absl::Status ready = Ready(); !ready.ok()) {
    return ready;
  }
  const auto start = std::chrono::steady_clock::now();
  absl::StatusOr<Result> result = RunOnce(sql, values, start);
  // Transaction() repeats all of its statements.
  while (!in_transaction_ && LostADeadlock(result.status(), start)) {
    result = RunOnce(sql, values, start);
  }
  Notice(result.status(), start);
  return result;
}

absl::StatusOr<Result> Database::RunOnce(
    std::string_view sql, const std::vector<std::string>& values,
    std::chrono::steady_clock::time_point start) {
  if (const auto kept = reads_.find(sql); kept != reads_.end()) {
    absl::StatusOr<Result> result = Execute(kept->second.get(), values);
    if (result.ok()) {
      return result;
    }
    reads_.erase(kept);
    // Stale connection. A read outside a transaction is safe to retry.
    if (!absl::IsUnavailable(result.status()) || in_transaction_ ||
        TimedOut(start)) {
      return result;
    }
  }
  absl::StatusOr<Statement> prepared = Prepare(mysql_, sql);
  // MySQL closes idle connections after 8 hours. No statement has run yet, so
  // reconnecting is safe.
  if (absl::IsUnavailable(prepared.status()) && !in_transaction_ &&
      !TimedOut(start)) {
    const absl::Status connected = Connect();
    if (!connected.ok()) {
      return connected;
    }
    prepared = Prepare(mysql_, sql);
  }
  if (!prepared.ok()) {
    return prepared.status();
  }
  Statement statement = *std::move(prepared);
  absl::StatusOr<Result> result = Execute(statement.get(), values);
  if (result.ok() && sql.starts_with("SELECT") && reads_.size() < kMostReads) {
    reads_.emplace(sql, std::move(statement));
  }
  return result;
}

absl::StatusOr<Result> Database::Execute(
    MYSQL_STMT* statement, const std::vector<std::string>& values) {
  if (mysql_stmt_param_count(statement) != values.size()) {
    return absl::InvalidArgumentError(
        "the statement needs a different number of values");
  }

  // Bound as text, and MySQL converts them to the column types.
  std::vector<MYSQL_BIND> params(values.size());
  for (std::size_t i = 0; i < values.size(); ++i) {
    params[i].buffer_type = MYSQL_TYPE_STRING;
    params[i].buffer = const_cast<char*>(values[i].data());
    params[i].buffer_length = values[i].size();
  }
  if ((!params.empty() &&
       mysql_stmt_bind_param(statement, params.data()) != 0) ||
      mysql_stmt_execute(statement) != 0) {
    return StatementError(statement);
  }

  Result result;
  result.insert_id = mysql_stmt_insert_id(statement);
  result.affected_rows = mysql_stmt_affected_rows(statement);
  const unsigned int columns = mysql_stmt_field_count(statement);
  if (columns == 0) {
    return result;
  }

  std::vector<Value> row(columns);
  std::vector<MYSQL_BIND> bound(columns);
  for (unsigned int i = 0; i < columns; ++i) {
    bound[i].buffer_type = MYSQL_TYPE_STRING;
    bound[i].buffer = row[i].bytes.data();
    bound[i].buffer_length = kValueSize;
    bound[i].length = &row[i].length;
    bound[i].is_null = &row[i].null;
  }
  if (mysql_stmt_bind_result(statement, bound.data()) != 0) {
    return StatementError(statement);
  }
  int status = 0;
  while ((status = mysql_stmt_fetch(statement)) == 0 ||
         status == MYSQL_DATA_TRUNCATED) {
    std::vector<std::string>& copy = result.rows.emplace_back();
    for (unsigned int i = 0; i < columns; ++i) {
      const Value& value = row[i];
      if (value.null || value.length <= kValueSize) {
        copy.emplace_back(value.bytes.data(), value.null ? 0 : value.length);
        continue;
      }
      std::string& whole = copy.emplace_back(value.length, '\0');
      MYSQL_BIND rest = bound[i];
      rest.buffer = whole.data();
      rest.buffer_length = value.length;
      if (mysql_stmt_fetch_column(statement, &rest, i, 0) != 0) {
        return StatementError(statement);
      }
    }
  }
  if (status != MYSQL_NO_DATA) {
    return StatementError(statement);
  }
  return result;
}

absl::Status Database::Transaction(
    const std::function<absl::Status()>& statements) {
  const Span span = StartChildSpan("mysql transaction", SpanKind::kInternal);
  if (const absl::Status ready = Ready(); !ready.ok()) {
    return ready;
  }
  const auto start = std::chrono::steady_clock::now();
  absl::Status status = TransactionOnce(statements, start);
  while (LostADeadlock(status, start)) {
    status = TransactionOnce(statements, start);
  }
  Notice(status, start);
  return status;
}

absl::Status Database::TransactionOnce(
    const std::function<absl::Status()>& statements,
    std::chrono::steady_clock::time_point start) {
  // Detects a stale connection before the first statement.
  if (mysql_autocommit(mysql_, false) != 0) {
    const absl::Status connected =
        TimedOut(start) ? absl::UnavailableError("MySQL didn't answer in time")
                        : Connect();
    if (!connected.ok()) {
      return connected;
    }
    if (mysql_autocommit(mysql_, false) != 0) {
      return Error(mysql_errno(mysql_), mysql_error(mysql_));
    }
  }
  in_transaction_ = true;
  absl::Status status = statements();
  in_transaction_ = false;
  if (status.ok() && mysql_commit(mysql_) != 0) {
    status = Error(mysql_errno(mysql_), mysql_error(mysql_));
  }
  if (!status.ok()) {
    mysql_rollback(mysql_);
  }
  mysql_autocommit(mysql_, true);
  return status;
}

}  // namespace nanommo
