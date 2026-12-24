#ifndef NANOMMO_SERVER_TELEMETRY_LOGGING_H_
#define NANOMMO_SERVER_TELEMETRY_LOGGING_H_

#include <cstdio>

#include "absl/log/log_entry.h"
#include "absl/log/log_sink.h"

namespace nanommo {

/// Writes INFO and WARNING to `out` and ERROR to `errors`, an entry per line in
/// one write, with the trace_id of the logging thread's current span:
///
///   I1224 11:04:05.123456    1234 server.cc:592] bob left trace_id=4bf92f...
///
/// Skips FATAL, which Abseil writes to stderr with the stack trace.
class LogWriter : public absl::LogSink {
 public:
  LogWriter(std::FILE* out, std::FILE* errors) : out_(out), errors_(errors) {}

  void Send(const absl::LogEntry& entry) override;

 private:
  std::FILE* const out_;
  std::FILE* const errors_;
};

/// Sends LOG() to stdout and stderr through a LogWriter. Call once, first in
/// main. Without it Abseil writes all levels to stderr.
void StartLogging();

}  // namespace nanommo

#endif  // NANOMMO_SERVER_TELEMETRY_LOGGING_H_
