#ifndef NANOMMO_SERVER_TELEMETRY_TRACING_H_
#define NANOMMO_SERVER_TELEMETRY_TRACING_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "prometheus/registry.h"

namespace nanommo {

/// 16-byte trace id and 8-byte span id. A span id of 0 is invalid.
struct SpanContext {
  uint64_t trace_high = 0;
  uint64_t trace_low = 0;
  uint64_t span = 0;

  bool valid() const { return span != 0; }
  std::string trace_id() const;

  bool operator==(const SpanContext&) const = default;
};

/// W3C Trace Context header, `00-<trace id>-<span id>-01`.
std::string Traceparent(const SpanContext& context);

absl::StatusOr<SpanContext> ParseTraceparent(std::string_view traceparent);

/// Values from OpenTelemetry.
enum class SpanKind {
  kInternal = 1,
  kServer = 2,
  kClient = 3,
  kProducer = 4,
  kConsumer = 5,
};

/// RAII. While open, it's the thread's current span and the parent of new ones.
class Span {
 public:
  struct Data;

  Span();
  explicit Span(std::unique_ptr<Data> data);
  ~Span();

  Span(Span&& other) noexcept;
  Span(const Span&) = delete;
  Span& operator=(const Span&) = delete;

  bool recording() const { return data_ != nullptr; }
  /// Empty if not recording.
  SpanContext context() const;

  void SetAttribute(std::string_view key, std::string_view value);
  void SetAttribute(std::string_view key, int64_t value);
  void SetError(std::string_view message);
  /// For batch work that belongs to several traces.
  void AddLink(const SpanContext& other);

  /// Restores the previous current span. The destructor does the same.
  void End();

 private:
  std::unique_ptr<Data> data_;
  SpanContext previous_;
};

using SendSpans = std::function<absl::Status(const std::string& json)>;

/// POSTs to /v1/traces of the endpoint, such as http://alloy:4318.
SendSpans PostTo(const std::string& endpoint);

/// Queue limit. Spans that end while it's full are dropped.
inline constexpr std::size_t kMostWaitingSpans = 4096;

/// Tracing is off until this call. registry counts the dropped spans.
void StartTracing(std::string service, SendSpans send,
                  prometheus::Registry* registry = nullptr);

/// Flushes for up to 2 s. Call after the threads that open spans have stopped.
void StopTracing();

/// Child of the current span, or the root of a new trace.
Span StartSpan(std::string_view name, SpanKind kind);

/// With an explicit parent, and an optional start time in the past.
Span StartSpan(std::string_view name, SpanKind kind, const SpanContext& parent,
               absl::Time start = absl::Now());

/// Suffix for log lines, which Grafana links to the trace.
std::string TraceField();

bool InTrace();

/// Not recorded outside a trace, which excludes the calls of the tick.
Span StartChildSpan(std::string_view name, SpanKind kind);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_TELEMETRY_TRACING_H_
