#include "server/telemetry/logging.h"

#include <cstdio>
#include <string>

#include "absl/base/log_severity.h"
#include "absl/base/no_destructor.h"
#include "absl/log/globals.h"
#include "absl/log/initialize.h"
#include "absl/log/log_entry.h"
#include "absl/log/log_sink_registry.h"
#include "absl/strings/ascii.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_replace.h"

#include "server/telemetry/tracing.h"

namespace nanommo {

void LogWriter::Send(const absl::LogEntry& entry) {
  if (entry.log_severity() == absl::LogSeverity::kFatal) {
    return;
  }
  // Statuses print the places they came through on separate lines, which
  // Loki would take for separate entries.
  const std::string line = absl::StrCat(
      absl::StrReplaceAll(
          absl::StripTrailingAsciiWhitespace(entry.text_message_with_prefix()),
          {{"\n", " "}}),
      TraceField(), "\n");
  std::FILE* const stream =
      entry.log_severity() == absl::LogSeverity::kError ? errors_ : out_;
  std::fwrite(line.data(), 1, line.size(), stream);
  // stdout is fully buffered when it's a pipe, as in a container.
  std::fflush(stream);
}

void StartLogging() {
  static absl::NoDestructor<LogWriter> writer(stdout, stderr);
  absl::SetStderrThreshold(absl::LogSeverityAtLeast::kFatal);
  absl::AddLogSink(writer.get());
  absl::InitializeLog();
}

}  // namespace nanommo
