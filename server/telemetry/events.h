#ifndef NANOMMO_SERVER_TELEMETRY_EVENTS_H_
#define NANOMMO_SERVER_TELEMETRY_EVENTS_H_

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "absl/status/status.h"
#include "absl/time/time.h"

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "server/storage/redis.h"
#include "server/world/world.h"

namespace nanommo {

/// The worlds add to it, and the recorder moves it into ClickHouse.
inline constexpr char kEventStream[] = "events";

/// A line of JSON for ClickHouse's JSONEachRow format.
std::string Row(const Event& event, const Content& content,
                std::string_view world, absl::Time time);

/// Hits are left out, at about one a second for each player in a fight.
bool ForAnalytics(Event::Kind kind);

/// In Redis, as a tick mustn't wait on the analytics.
class Events {
 public:
  /// About the newest this many stay, or a stopped recorder would fill Redis.
  static constexpr int kKeep = 1'000'000;

  explicit Events(Redis& redis) : redis_(redis) {}

  absl::Status Add(const std::vector<std::string>& rows);

 private:
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_TELEMETRY_EVENTS_H_
