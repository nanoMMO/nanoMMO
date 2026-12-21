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

/// A trace id of 16 bytes and a span id of 8. A span id of 0 is no span.
struct SpanContext {
  uint64_t trace_high = 0;
  uint64_t trace_low = 0;
  uint64_t span = 0;

  bool valid() const { return span != 0; }
  std::string trace_id() const;

  bool operator==(const SpanContext&) const = default;
};

/// `00-<trace id>-<span id>-01`, W3C Trace Context's traceparent.
std::string Traceparent(const SpanContext& context);

absl::StatusOr<SpanContext> ParseTraceparent(std::string_view traceparent);

/// The numbers are OpenTelemetry's.
enum class SpanKind {
  kInternal = 1,
  kServer = 2,
  kClient = 3,
  kProducer = 4,
  kConsumer = 5,
};

/// While it's open it's the thread's current span, and the next one's parent.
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
  /// No trace and no span when it isn't recording.
  SpanContext context() const;

  void SetAttribute(std::string_view key, std::string_view value);
  void SetAttribute(std::string_view key, int64_t value);
  void SetError(std::string_view message);
  /// For a batch, whose work is for the spans of many traces.
  void AddLink(const SpanContext& other);

  /// Makes the span before it current again, as going out of scope does.
  void End();

 private:
  std::unique_ptr<Data> data_;
  SpanContext previous_;
};

using SendSpans = std::function<absl::Status(const std::string& json)>;

/// At /v1/traces of the endpoint, such as http://alloy:4318.
SendSpans PostTo(const std::string& endpoint);

/// Spans that end while this many wait are dropped.
inline constexpr std::size_t kMostWaitingSpans = 4096;

/// Off until this is called, which keeps tests quiet.
/// The registry counts the dropped spans.
void StartTracing(std::string service, SendSpans send,
                  prometheus::Registry* registry = nullptr);

/// Waits up to two seconds. Call it once the threads with spans have stopped.
void StopTracing();

/// Under the thread's current span, or the first of a new trace.
Span StartSpan(std::string_view name, SpanKind kind);

/// For work that started before its trace was known.
Span StartSpan(std::string_view name, SpanKind kind, const SpanContext& parent,
               absl::Time start = absl::Now());

/// For the end of a log line, which Grafana links to the trace.
std::string TraceField();

bool InTrace();

/// Records no data outside a trace, which keeps the tick's calls out.
Span StartChildSpan(std::string_view name, SpanKind kind);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_TELEMETRY_TRACING_H_
