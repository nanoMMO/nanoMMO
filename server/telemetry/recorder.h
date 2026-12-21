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

/// Takes the events from the worlds' Redis stream to the sink, in batches.
class Recorder {
 public:
  using Sink = std::function<absl::Status(std::string_view rows)>;

  /// Redis gives each entry to one consumer of this group, until acknowledged.
  static constexpr char kGroup[] = "recorder";

  static constexpr int kBatch = 10'000;

  Recorder(Redis& redis, std::string consumer, Sink sink,
           std::chrono::milliseconds wait = std::chrono::seconds(1));

  /// Takes what it couldn't store before first. Returns how many it stored.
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
