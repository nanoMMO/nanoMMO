#ifndef NANOMMO_SERVER_TELEMETRY_RECORDER_H_
#define NANOMMO_SERVER_TELEMETRY_RECORDER_H_

#include <chrono>
#include <functional>
#include <string>
#include <string_view>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

#include "server/storage/redis.h"

namespace nanommo {

/// Consumer side of the pipeline in events.h. Moves batches to the sink.
class Recorder {
 public:
  using Sink = std::function<absl::Status(std::string_view rows)>;

  /// Consumer group. Entries stay pending until acknowledged.
  static constexpr char kGroup[] = "recorder";

  static constexpr int kBatch = 10'000;

  Recorder(Redis& redis, std::string consumer, Sink sink,
           std::chrono::milliseconds wait = std::chrono::seconds(1));

  /// Retries pending entries first. Returns the number stored.
  absl::StatusOr<int> Record();

 private:
  Redis& redis_;
  std::string consumer_;
  Sink sink_;
  std::chrono::milliseconds wait_;
  bool grouped_ = false;
  bool pending_ = true;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_TELEMETRY_RECORDER_H_
