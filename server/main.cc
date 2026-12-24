#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "absl/log/log.h"
#include "absl/status/statusor.h"
#include "absl/strings/ascii.h"
#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_split.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "asio/io_context.hpp"
#include "asio/post.hpp"
#include "asio/signal_set.hpp"
#include "asio/ssl/context.hpp"
#include "asio/steady_timer.hpp"
#include "asio/thread_pool.hpp"
#include "prometheus/exposer.h"

#include "common/content/content.h"
#include "common/protocol/settings.h"
#include "common/protocol/tls.h"
#include "common/protocol/version.h"
#include "server/login/consul.h"
#include "server/login/tokens.h"
#include "server/net/server.h"
#include "server/net/threads.h"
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

std::optional<uint16_t> ParsePort(std::string_view text) {
  int port = 0;
  if (!absl::SimpleAtoi(text, &port) || port < 1 || port > 65535) {
    return std::nullopt;
  }
  return static_cast<uint16_t>(port);
}

}  // namespace

int main(int argc, char* argv[]) {
  nanommo::StartLogging();
  LOG(INFO) << "nanommo server " << nanommo::kVersion;
  constexpr int kTicksPerSecond = 20;
  const absl::StatusOr<std::chrono::nanoseconds> interval =
      nanommo::TickInterval(kTicksPerSecond);
  if (!interval.ok()) {
    LOG(ERROR) << interval.status();
    return 1;
  }
  const std::optional<uint16_t> port =
      argc > 1 ? ParsePort(argv[1]) : uint16_t{7777};
  if (!port) {
    LOG(ERROR) << "the port should be a number from 1 to 65535, not "
               << argv[1];
    return 1;
  }
  const std::string metrics_setting =
      nanommo::Setting("NANOMMO_METRICS_PORT", "9464");
  const std::optional<uint16_t> metrics_port = ParsePort(metrics_setting);
  if (!metrics_port) {
    LOG(ERROR) << "NANOMMO_METRICS_PORT should be a number from "
                  "1 to 65535, not "
               << metrics_setting;
    return 1;
  }

  const std::string name = nanommo::Setting("NANOMMO_WORLD", "Ember");
  if (name.empty() || name.size() > 16 ||
      !std::ranges::all_of(name, absl::ascii_isalnum)) {
    LOG(ERROR) << "NANOMMO_WORLD should be up to 16 letters "
                  "and digits, not "
               << name;
    return 1;
  }
  uint32_t seed = 1;
  const std::string seed_setting = nanommo::Setting("NANOMMO_WORLD_SEED", "1");
  if (!absl::SimpleAtoi(seed_setting, &seed)) {
    LOG(ERROR) << "NANOMMO_WORLD_SEED should be a whole number "
                  "from 0 to 4294967295, not "
               << seed_setting;
    return 1;
  }
  // Runs the battle land of Campus Martius alone.
  const bool campus = nanommo::Setting("NANOMMO_CAMPUS", "") == "1";
  const absl::StatusOr<nanommo::Content> content = nanommo::ReadContent(
      nanommo::FileSetting("NANOMMO_CONTENT", "data", "content"));
  if (!content.ok()) {
    LOG(ERROR) << content.status();
    return 1;
  }

  absl::StatusOr<asio::ssl::context> tls = nanommo::ServerTls(
      nanommo::FileSetting("NANOMMO_TLS_CERTIFICATE", "tls/server.crt"),
      nanommo::FileSetting("NANOMMO_TLS_KEY", "tls/server.key"));
  if (!tls.ok()) {
    LOG(ERROR) << tls.status();
    return 1;
  }

  nanommo::Metrics metrics;
  // civetweb throws if the port is taken.
  std::optional<prometheus::Exposer> exposer;
  try {
    exposer.emplace("0.0.0.0:" + std::to_string(*metrics_port));
  } catch (const std::exception& error) {
    LOG(ERROR) << "couldn't serve metrics on port " << *metrics_port << " ("
               << error.what()
               << "). Is another server running here? Another world needs a "
                  "different port, and a different NANOMMO_METRICS_PORT too";
    return 1;
  }
  exposer->RegisterCollectable(metrics.registry());

  const auto connect = [] {
    return nanommo::Database::Create(
        nanommo::Setting("NANOMMO_MYSQL_HOST", "127.0.0.1"), "nanommo",
        nanommo::Setting("NANOMMO_MYSQL_PASSWORD", "nanommo"), "nanommo");
  };
  absl::StatusOr<std::unique_ptr<nanommo::Database>> database_or = connect();
  if (!database_or.ok()) {
    LOG(ERROR) << database_or.status();
    return 1;
  }
  const std::unique_ptr<nanommo::Database> database = *std::move(database_or);
  absl::StatusOr<std::unique_ptr<nanommo::Database>> shop_or = connect();
  if (!shop_or.ok()) {
    LOG(ERROR) << shop_or.status();
    return 1;
  }
  const std::unique_ptr<nanommo::Database> shop = *std::move(shop_or);
  const auto connect_redis = [] {
    return nanommo::Redis::Create(
        nanommo::Setting("NANOMMO_REDIS_HOST", "127.0.0.1"));
  };
  absl::StatusOr<std::unique_ptr<nanommo::Redis>> redis_or = connect_redis();
  if (!redis_or.ok()) {
    LOG(ERROR) << redis_or.status();
    return 1;
  }
  const std::unique_ptr<nanommo::Redis> redis = *std::move(redis_or);
  redis_or = connect_redis();
  if (!redis_or.ok()) {
    LOG(ERROR) << redis_or.status();
    return 1;
  }
  const std::unique_ptr<nanommo::Redis> storage_redis = *std::move(redis_or);
  nanommo::Tokens tokens(*redis);
  nanommo::PlayerCache players(*redis);
  nanommo::Events events(*redis);
  nanommo::Battles battles(*redis);
  nanommo::ChatLog chat_log(*redis);

  asio::io_context io;
  nanommo::Storyteller storyteller(
      io, nanommo::Setting("NANOMMO_STORYTELLER_HOST", "127.0.0.1"));
  nanommo::StorageThread storage(io, *database, *storage_redis, metrics);
  nanommo::Deliveries deliveries(io, *shop);
  absl::StatusOr<std::unique_ptr<nanommo::Server>> server_or =
      nanommo::Server::Create(
          io, *port, *tls, {.name = name, .seed = seed, .interval = *interval},
          *content,
          {.metrics = metrics,
           .tokens = tokens,
           .players = players,
           .events = events,
           .storage = storage,
           .storyteller = storyteller,
           .battles = campus ? &battles : nullptr,
           .caller = &battles,
           .deliveries = &deliveries,
           .chat_log = &chat_log});
  if (!server_or.ok()) {
    LOG(ERROR) << server_or.status();
    return 1;
  }
  const std::unique_ptr<nanommo::Server> server = *std::move(server_or);
  const std::string masters = nanommo::Setting("NANOMMO_GAME_MASTERS", "");
  server->SetGameMasters(absl::StrSplit(masters, ',', absl::SkipEmpty()));
  server->SetLiveParty(nanommo::Setting("NANOMMO_LIVE_PARTY", ""));
  LOG(INFO) << name << ", listening on port " << *port << ", "
            << kTicksPerSecond << " ticks/s, "
            << absl::FormatDuration(absl::FromChrono(*interval)) << " per tick"
            << ", world seed " << seed;
  if (campus) {
    LOG(INFO) << name << "'s Campus Martius";
  }
  const uint64_t content_hash = nanommo::ClientHash(*content);
  LOG(INFO) << "content "
            << absl::StrCat(absl::Hex(content_hash, absl::kZeroPad16));
  LOG(INFO) << "metrics on port " << *metrics_port << ", at /metrics";

  nanommo::Consul consul(nanommo::Setting("NANOMMO_CONSUL_HOST", "127.0.0.1"));
  nanommo::WorldRegistration registration{
      .name = name,
      .public_host = nanommo::Setting("NANOMMO_PUBLIC_HOST", "localhost"),
      .port = *port,
      .metrics_port = *metrics_port,
      .content = content_hash,
      .started = absl::ToUnixSeconds(absl::Now()),
      .campus = campus,
  };
  const std::string instance = nanommo::InstanceId(registration);
  const std::string collector = nanommo::Setting("NANOMMO_OTLP_ENDPOINT", "");
  if (!collector.empty()) {
    nanommo::StartTracing(instance, nanommo::PostTo(collector),
                          metrics.registry().get());
    LOG(INFO) << "sending spans to " << collector;
  }
  asio::thread_pool consul_thread(1);
  asio::post(consul_thread, [] { nanommo::NameThisThread("consul"); });
  // Skip a heartbeat while one is still waiting for Consul.
  std::atomic<bool> waiting = false;
  std::optional<std::tuple<int, int64_t, int64_t>> listed;
  std::string said;
  std::atomic<bool> looking = false;
  auto look = [&consul, &io, &server, &looking, campus, &name] {
    if (campus) {
      const absl::StatusOr<std::vector<nanommo::protocol::WorldListing>>
          worlds = consul.Worlds();
      if (worlds.ok()) {
        std::optional<nanommo::protocol::WorldListing> home;
        if (const auto found = std::ranges::find(
                *worlds, name, &nanommo::protocol::WorldListing::name);
            found != worlds->end()) {
          home = *found;
        }
        asio::post(io, [&server, home] { server->SetHome(home); });
      }
    } else if (absl::StatusOr<std::optional<nanommo::CampusListing>> field =
                   consul.Campus(name);
               field.ok()) {
      asio::post(io, [&server, field = *std::move(field)] {
        server->SetCampus(field);
      });
    }
    looking = false;
  };
  constexpr std::chrono::seconds kHeartbeat{2};
  asio::steady_timer heartbeat(io);
  auto beat = [&](this auto self, std::error_code error) -> void {
    if (error) {
      return;
    }
    registration.players = server->players();
    registration.closes = server->closes();
    registration.fights = server->fights();
    if (!waiting.exchange(true)) {
      asio::post(
          consul_thread, [&consul, &listed, &said, &waiting, registration] {
            absl::Status status = absl::OkStatus();
            const std::tuple shown{registration.players, registration.closes,
                                   registration.fights};
            if (listed != shown) {
              status = consul.Register(registration);
            }
            // Registering keeps a critical check critical, and Pass clears it.
            if (status.ok()) {
              status = consul.Pass(nanommo::InstanceId(registration));
            }
            if (status.ok()) {
              listed = shown;
            } else {
              // Consul loses its services on a restart, so register again.
              listed.reset();
            }
            // Log changes of state, not each heartbeat.
            const std::string news = status.ToString();
            if (news != said) {
              said = news;
              if (status.ok()) {
                LOG(INFO) << "registered with Consul as "
                          << nanommo::InstanceId(registration);
              } else {
                LOG(ERROR) << "couldn't register with Consul: " << status;
              }
            }
            waiting = false;
          });
    }
    if (!looking.exchange(true)) {
      asio::post(consul_thread, look);
    }
    heartbeat.expires_after(kHeartbeat);
    heartbeat.async_wait(self);
  };
  beat({});

  constexpr std::chrono::seconds kHandOverTime{10};
  asio::steady_timer leaving(io);
  std::chrono::steady_clock::time_point deadline;
  auto wait = [&](this auto self, std::error_code) -> void {
    if (server->players() == 0 || std::chrono::steady_clock::now() > deadline) {
      io.stop();
      return;
    }
    leaving.expires_after(std::chrono::milliseconds(100));
    leaving.async_wait(self);
  };

  // PID 1 in a container ignores SIGTERM without a handler.
  asio::signal_set signals(io, SIGINT, SIGTERM);
  signals.async_wait([&](std::error_code, int) {
    heartbeat.cancel();
    consul_thread.join();
    const absl::Status deregistered = consul.Deregister(instance);
    if (!deregistered.ok()) {
      LOG(ERROR) << deregistered;
    }
    // On a deploy the next instance is already registered, and it's the newest.
    const absl::StatusOr<std::vector<nanommo::protocol::WorldListing>> worlds =
        consul.Worlds();
    const nanommo::protocol::WorldListing* next = nullptr;
    if (worlds.ok()) {
      const auto found = std::ranges::find(
          *worlds, name, &nanommo::protocol::WorldListing::name);
      next = found != worlds->end() ? &*found : nullptr;
    }
    if (next == nullptr || server->players() == 0) {
      io.stop();
      return;
    }
    const int told =
        server->HandOver(next->host(), static_cast<uint16_t>(next->port()));
    LOG(INFO) << "handing " << told << (told == 1 ? " player" : " players")
              << " over to " << next->host() << ":" << next->port();
    deadline = std::chrono::steady_clock::now() + kHandOverTime;
    wait({});
  });
  io.run();
  nanommo::StopTracing();
  LOG(INFO) << "stopped";
  return 0;
}
