#include <chrono>
#include <csignal>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "absl/log/log.h"
#include "absl/status/statusor.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"
#include "asio/steady_timer.hpp"
#include "prometheus/exposer.h"
#include "prometheus/gauge.h"
#include "prometheus/registry.h"

#include "common/protocol/settings.h"
#include "server/storage/database.h"
#include "server/storage/players.h"
#include "server/storage/redis.h"
#include "server/telemetry/logging.h"
#include "server/telemetry/tracing.h"

namespace {

constexpr std::chrono::seconds kInterval(5);
constexpr uint16_t kMetricsPort = 9466;

struct Gauges {
  prometheus::Gauge& duplicates;
  prometheus::Gauge& flushed;
  prometheus::Gauge& unsaved;
};

void Flush(nanommo::Players& players, const Gauges& gauges) {
  const auto start = std::chrono::steady_clock::now();
  const absl::StatusOr<int> saved = players.Flush();
  if (!saved.ok()) {
    LOG(ERROR) << saved.status();
  } else {
    // Alerts fire on the age of this timestamp.
    gauges.flushed.Set(absl::ToDoubleSeconds(absl::Now() - absl::UnixEpoch()));
    if (*saved > 0) {
      LOG(INFO) << "saved " << *saved << " players in "
                << absl::FormatDuration(absl::FromChrono(
                       std::chrono::steady_clock::now() - start));
    }
  }
  const absl::StatusOr<int> waiting = players.Unsaved();
  if (waiting.ok()) {
    gauges.unsaved.Set(*waiting);
  }
  const absl::StatusOr<int> twice = players.Duplicates();
  if (!twice.ok()) {
    LOG(ERROR) << twice.status();
    return;
  }
  gauges.duplicates.Set(*twice);
}

}  // namespace

int main() {
  nanommo::StartLogging();
  absl::StatusOr<std::unique_ptr<nanommo::Database>> database_or =
      nanommo::Database::Create(
          nanommo::Setting("NANOMMO_MYSQL_HOST", "127.0.0.1"), "nanommo",
          nanommo::Setting("NANOMMO_MYSQL_PASSWORD", "nanommo"), "nanommo");
  if (!database_or.ok()) {
    LOG(ERROR) << database_or.status();
    return 1;
  }
  const std::unique_ptr<nanommo::Database> database = *std::move(database_or);
  absl::StatusOr<std::unique_ptr<nanommo::Redis>> redis_or =
      nanommo::Redis::Create(
          nanommo::Setting("NANOMMO_REDIS_HOST", "127.0.0.1"));
  if (!redis_or.ok()) {
    LOG(ERROR) << redis_or.status();
    return 1;
  }
  const std::unique_ptr<nanommo::Redis> redis = *std::move(redis_or);
  nanommo::Players players(*database, *redis);
  LOG(INFO) << "saving to MySQL every "
            << absl::FormatDuration(absl::FromChrono(kInterval));

  auto registry = std::make_shared<prometheus::Registry>();
  const Gauges gauges{
      .duplicates = prometheus::BuildGauge()
                        .Name("nanommo_duplicate_items")
                        .Help("Serials that more than one item in MySQL has")
                        .Register(*registry)
                        .Add({}),
      .flushed = prometheus::BuildGauge()
                     .Name("nanommo_saver_flushed_timestamp_seconds")
                     .Help("When the last flush that saved everyone ended")
                     .Register(*registry)
                     .Add({}),
      .unsaved = prometheus::BuildGauge()
                     .Name("nanommo_unsaved_players")
                     .Help("Players in Redis waiting for the next flush")
                     .Register(*registry)
                     .Add({}),
  };
  prometheus::Exposer exposer("0.0.0.0:" + std::to_string(kMetricsPort));
  exposer.RegisterCollectable(registry);
  // Start the age at 0, or the alert would fire before the first flush.
  gauges.flushed.Set(absl::ToDoubleSeconds(absl::Now() - absl::UnixEpoch()));

  const std::string collector = nanommo::Setting("NANOMMO_OTLP_ENDPOINT", "");
  if (!collector.empty()) {
    nanommo::StartTracing("saver", nanommo::PostTo(collector), registry.get());
    LOG(INFO) << "sending spans to " << collector;
  }

  asio::io_context io;
  asio::steady_timer timer(io, kInterval);
  auto tick = [&](this auto self, std::error_code error) -> void {
    if (error) {
      return;
    }
    Flush(players, gauges);
    timer.expires_at(timer.expiry() + kInterval);
    timer.async_wait(self);
  };
  timer.async_wait(tick);

  asio::signal_set signals(io, SIGINT, SIGTERM);
  signals.async_wait([&io](std::error_code, int) { io.stop(); });
  io.run();
  Flush(players, gauges);
  nanommo::StopTracing();
  LOG(INFO) << "saved what was left, and stopped";
  return 0;
}
