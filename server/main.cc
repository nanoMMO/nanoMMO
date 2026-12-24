#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_split.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"
#include "asio/ssl/context.hpp"
#include "asio/steady_timer.hpp"
#include "prometheus/exposer.h"

#include "common/content/content.h"
#include "common/protocol/settings.h"
#include "common/protocol/tls.h"
#include "common/protocol/version.h"
#include "server/login/consul.h"
#include "server/login/tokens.h"
#include "server/net/heartbeat.h"
#include "server/net/server.h"
#include "server/storage/chat_log.h"
#include "server/storage/database.h"
#include "server/storage/deliveries.h"
#include "server/storage/players.h"
#include "server/storage/redis.h"
#include "server/storage/storage_thread.h"
#include "server/telemetry/logging.h"
#include "server/telemetry/metrics.h"
#include "server/telemetry/tracing.h"
#include "server/world/battles.h"
#include "server/world/storyteller.h"
#include "server/world/tick.h"

namespace {

constexpr int kTicksPerSecond = 20;

struct Options {
  uint16_t port = 7777;
  uint16_t metrics_port = 9464;
  std::string name;
  uint32_t seed = 1;
  // Runs the battle land of Campus Martius alone.
  bool campus = false;
};

std::optional<uint16_t> ParsePort(std::string_view text) {
  int port = 0;
  if (!absl::SimpleAtoi(text, &port) || port < 1 || port > 65535) {
    return std::nullopt;
  }
  return static_cast<uint16_t>(port);
}

absl::StatusOr<Options> ReadOptions(int argc, char* argv[]) {
  Options options;
  if (argc > 1) {
    const std::optional<uint16_t> port = ParsePort(argv[1]);
    if (!port) {
      return absl::InvalidArgumentError(absl::StrCat(
          "the port should be a number from 1 to 65535, not ", argv[1]));
    }
    options.port = *port;
  }
  const std::string metrics = nanommo::Setting("NANOMMO_METRICS_PORT", "9464");
  const std::optional<uint16_t> metrics_port = ParsePort(metrics);
  if (!metrics_port) {
    return absl::InvalidArgumentError(absl::StrCat(
        "NANOMMO_METRICS_PORT should be a number from 1 to 65535, not ",
        metrics));
  }
  options.metrics_port = *metrics_port;
  options.name = nanommo::Setting("NANOMMO_WORLD", "Ember");
  if (options.name.empty() || options.name.size() > 16 ||
      !std::ranges::all_of(options.name, absl::ascii_isalnum)) {
    return absl::InvalidArgumentError(
        absl::StrCat("NANOMMO_WORLD should be up to 16 letters and digits, "
                     "not ",
                     options.name));
  }
  const std::string seed = nanommo::Setting("NANOMMO_WORLD_SEED", "1");
  if (!absl::SimpleAtoi(seed, &options.seed)) {
    return absl::InvalidArgumentError(
        absl::StrCat("NANOMMO_WORLD_SEED should be a whole number from 0 to "
                     "4294967295, not ",
                     seed));
  }
  options.campus = nanommo::Setting("NANOMMO_CAMPUS", "") == "1";
  return options;
}

absl::StatusOr<std::unique_ptr<prometheus::Exposer>> ServeMetrics(
    uint16_t port) {
  // civetweb throws if the port is taken.
  try {
    return std::make_unique<prometheus::Exposer>(
        absl::StrCat("0.0.0.0:", port));
  } catch (const std::exception& error) {
    return absl::UnavailableError(absl::StrCat(
        "couldn't serve metrics on port ", port, " (", error.what(),
        "). Is another server running here? Another world needs a different "
        "port, and a different NANOMMO_METRICS_PORT too"));
  }
}

// Two connections each, since one of a pair serves the game's thread and the
// other a thread that may wait.
struct Connections {
  std::unique_ptr<nanommo::Database> database;
  std::unique_ptr<nanommo::Database> shop;
  std::unique_ptr<nanommo::Redis> redis;
  std::unique_ptr<nanommo::Redis> storage_redis;
};

absl::StatusOr<Connections> Connect() {
  Connections connections;
  for (std::unique_ptr<nanommo::Database>* const database :
       {&connections.database, &connections.shop}) {
    absl::StatusOr<std::unique_ptr<nanommo::Database>> made =
        nanommo::Database::Create(
            nanommo::Setting("NANOMMO_MYSQL_HOST", "127.0.0.1"), "nanommo",
            nanommo::Setting("NANOMMO_MYSQL_PASSWORD", "nanommo"), "nanommo");
    if (!made.ok()) {
      return made.status();
    }
    *database = *std::move(made);
  }
  for (std::unique_ptr<nanommo::Redis>* const redis :
       {&connections.redis, &connections.storage_redis}) {
    absl::StatusOr<std::unique_ptr<nanommo::Redis>> made =
        nanommo::Redis::Create(
            nanommo::Setting("NANOMMO_REDIS_HOST", "127.0.0.1"));
    if (!made.ok()) {
      return made.status();
    }
    *redis = *std::move(made);
  }
  return connections;
}

// On a signal, hands the players over to the next instance of the world, and
// stops `io` once they have left or kHandOverTime has passed.
class Departure {
 public:
  static constexpr std::chrono::seconds kHandOverTime{10};

  Departure(asio::io_context& io, const nanommo::Consul& consul,
            nanommo::Server& server, nanommo::Heartbeat& heartbeat,
            std::string world)
      : io_(io),
        consul_(consul),
        server_(server),
        heartbeat_(heartbeat),
        world_(std::move(world)),
        // PID 1 in a container ignores SIGTERM without a handler.
        signals_(io, SIGINT, SIGTERM),
        timer_(io) {
    signals_.async_wait([this](std::error_code, int) { Leave(); });
  }

 private:
  void Leave() {
    heartbeat_.Stop();
    // On a deploy the next instance is already registered, and it's the newest.
    const absl::StatusOr<std::vector<nanommo::protocol::WorldListing>> worlds =
        consul_.Worlds();
    const nanommo::protocol::WorldListing* next = nullptr;
    if (worlds.ok()) {
      const auto found = std::ranges::find(
          *worlds, world_, &nanommo::protocol::WorldListing::name);
      next = found != worlds->end() ? &*found : nullptr;
    }
    if (next == nullptr || server_.players() == 0) {
      io_.stop();
      return;
    }
    const int told =
        server_.HandOver(next->host(), static_cast<uint16_t>(next->port()));
    LOG(INFO) << "handing " << told << (told == 1 ? " player" : " players")
              << " over to " << next->host() << ":" << next->port();
    deadline_ = std::chrono::steady_clock::now() + kHandOverTime;
    Wait();
  }

  void Wait() {
    if (server_.players() == 0 ||
        std::chrono::steady_clock::now() > deadline_) {
      io_.stop();
      return;
    }
    timer_.expires_after(std::chrono::milliseconds(100));
    timer_.async_wait([this](std::error_code) { Wait(); });
  }

  asio::io_context& io_;
  const nanommo::Consul& consul_;
  nanommo::Server& server_;
  nanommo::Heartbeat& heartbeat_;
  std::string world_;
  asio::signal_set signals_;
  asio::steady_timer timer_;
  std::chrono::steady_clock::time_point deadline_;
};

absl::Status Run(const Options& options) {
  const absl::StatusOr<std::chrono::nanoseconds> interval =
      nanommo::TickInterval(kTicksPerSecond);
  if (!interval.ok()) {
    return interval.status();
  }
  const absl::StatusOr<nanommo::Content> content = nanommo::ReadContent(
      nanommo::FileSetting("NANOMMO_CONTENT", "data", "content"));
  if (!content.ok()) {
    return content.status();
  }
  absl::StatusOr<asio::ssl::context> tls = nanommo::ServerTls(
      nanommo::FileSetting("NANOMMO_TLS_CERTIFICATE", "tls/server.crt"),
      nanommo::FileSetting("NANOMMO_TLS_KEY", "tls/server.key"));
  if (!tls.ok()) {
    return tls.status();
  }
  nanommo::Metrics metrics;
  const absl::StatusOr<std::unique_ptr<prometheus::Exposer>> exposer =
      ServeMetrics(options.metrics_port);
  if (!exposer.ok()) {
    return exposer.status();
  }
  (*exposer)->RegisterCollectable(metrics.registry());
  const absl::StatusOr<Connections> connections = Connect();
  if (!connections.ok()) {
    return connections.status();
  }

  nanommo::Redis& redis = *connections->redis;
  nanommo::Tokens tokens(redis);
  nanommo::PlayerCache players(redis);
  nanommo::Events events(redis);
  nanommo::Battles battles(redis);
  nanommo::ChatLog chat_log(redis);
  asio::io_context io;
  nanommo::Storyteller storyteller(
      io, nanommo::Setting("NANOMMO_STORYTELLER_HOST", "127.0.0.1"));
  nanommo::StorageThread storage(io, *connections->database,
                                 *connections->storage_redis, metrics);
  nanommo::Deliveries deliveries(io, *connections->shop);
  const absl::StatusOr<std::unique_ptr<nanommo::Server>> server =
      nanommo::Server::Create(
          io, options.port, *tls,
          {.name = options.name, .seed = options.seed, .interval = *interval},
          *content,
          {.metrics = metrics,
           .tokens = tokens,
           .players = players,
           .events = events,
           .storage = storage,
           .storyteller = storyteller,
           .battles = options.campus ? &battles : nullptr,
           .caller = &battles,
           .deliveries = &deliveries,
           .chat_log = &chat_log});
  if (!server.ok()) {
    return server.status();
  }
  const std::string masters = nanommo::Setting("NANOMMO_GAME_MASTERS", "");
  (*server)->SetGameMasters(absl::StrSplit(masters, ',', absl::SkipEmpty()));
  (*server)->SetLiveParty(nanommo::Setting("NANOMMO_LIVE_PARTY", ""));
  LOG(INFO) << options.name << ", listening on port " << options.port << ", "
            << kTicksPerSecond << " ticks/s, "
            << absl::FormatDuration(absl::FromChrono(*interval)) << " per tick"
            << ", world seed " << options.seed;
  if (options.campus) {
    LOG(INFO) << options.name << "'s Campus Martius";
  }
  const uint64_t content_hash = nanommo::ClientHash(*content);
  LOG(INFO) << "content "
            << absl::StrCat(absl::Hex(content_hash, absl::kZeroPad16));
  LOG(INFO) << "metrics on port " << options.metrics_port << ", at /metrics";

  const nanommo::WorldRegistration registration{
      .name = options.name,
      .public_host = nanommo::Setting("NANOMMO_PUBLIC_HOST", "localhost"),
      .port = options.port,
      .metrics_port = options.metrics_port,
      .content = content_hash,
      .started = absl::ToUnixSeconds(absl::Now()),
      .campus = options.campus,
  };
  const std::string collector = nanommo::Setting("NANOMMO_OTLP_ENDPOINT", "");
  if (!collector.empty()) {
    nanommo::StartTracing(nanommo::InstanceId(registration),
                          nanommo::PostTo(collector), metrics.registry().get());
    LOG(INFO) << "sending spans to " << collector;
  }
  const nanommo::Consul consul(
      nanommo::Setting("NANOMMO_CONSUL_HOST", "127.0.0.1"));
  nanommo::Heartbeat heartbeat(io, consul, **server, registration);
  heartbeat.Start();
  const Departure departure(io, consul, **server, heartbeat, options.name);
  io.run();
  nanommo::StopTracing();
  LOG(INFO) << "stopped";
  return absl::OkStatus();
}

}  // namespace

int main(int argc, char* argv[]) {
  nanommo::StartLogging();
  LOG(INFO) << "nanommo server " << nanommo::kVersion;
  const absl::StatusOr<Options> options = ReadOptions(argc, argv);
  if (!options.ok()) {
    LOG(ERROR) << options.status().message();
    return 1;
  }
  if (const absl::Status ran = Run(*options); !ran.ok()) {
    LOG(ERROR) << ran;
    return 1;
  }
  return 0;
}
