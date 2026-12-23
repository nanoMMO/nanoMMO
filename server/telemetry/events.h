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

/// Redis stream between the worlds and the recorder.
inline constexpr char kEventStream[] = "events";

/// One line in ClickHouse's JSONEachRow format.
std::string Row(const Event& event, const Content& content,
                std::string_view world, absl::Time time);

/// False for hit, hurt and heal, which are too frequent.
bool ForAnalytics(Event::Kind kind);

/// Producer side of the analytics pipeline.
///
/// ```
///  World::Record() --> Copies::TakeEvents() --+--> Server::ShowEvents()
///                                             |      nearby clients, TCP
///                                             v
///                               Events::Add(), XADD events
///                                             |
///                              Redis stream, about kKeep entries
///                                             |
///                                             | XREADGROUP
///                                             v
///  ClickHouse <--INSERT, FORMAT JSONEachRow-- Recorder --XACK--> Redis
/// ```
///
/// The recorder acknowledges after the INSERT, so delivery is at least once.
class Events {
 public:
  /// Approximate stream length, a bound for when the recorder is down.
  static constexpr int kKeep = 1'000'000;

  explicit Events(Redis& redis) : redis_(redis) {}

  absl::Status Add(const std::vector<std::string>& rows);

 private:
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_TELEMETRY_EVENTS_H_
