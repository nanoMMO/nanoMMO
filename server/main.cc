#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <exception>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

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
  std::cout << "nanommo server: version " << nanommo::kVersion << std::endl;
  constexpr int kTicksPerSecond = 20;
  const absl::StatusOr<std::chrono::nanoseconds> interval =
      nanommo::TickInterval(kTicksPerSecond);
  if (!interval.ok()) {
    std::cerr << "nanommo server: " << interval.status() << "\n";
    return 1;
  }
  const std::optional<uint16_t> port =
      argc > 1 ? ParsePort(argv[1]) : uint16_t{7777};
  if (!port) {
    std::cerr
        << "nanommo server: the port should be a number from 1 to 65535, not "
        << argv[1] << "\n";
    return 1;
  }
  const std::string metrics_setting =
      nanommo::Setting("NANOMMO_METRICS_PORT", "9464");
  const std::optional<uint16_t> metrics_port = ParsePort(metrics_setting);
  if (!metrics_port) {
    std::cerr << "nanommo server: NANOMMO_METRICS_PORT should be a number from "
                 "1 to 65535, not "
              << metrics_setting << "\n";
    return 1;
  }

  const std::string name = nanommo::Setting("NANOMMO_WORLD", "Ember");
  if (name.empty() || name.size() > 16 ||
      !std::ranges::all_of(name, absl::ascii_isalnum)) {
    std::cerr << "nanommo server: NANOMMO_WORLD should be up to 16 letters "
                 "and digits, not "
              << name << "\n";
    return 1;
  }
  uint32_t seed = 1;
  const std::string seed_setting = nanommo::Setting("NANOMMO_WORLD_SEED", "1");
  if (!absl::SimpleAtoi(seed_setting, &seed)) {
    std::cerr << "nanommo server: NANOMMO_WORLD_SEED should be a whole number "
                 "from 0 to 4294967295, not "
              << seed_setting << "\n";
    return 1;
  }
  // As its world's Campus Martius, it runs the battle land alone.
  const bool campus = nanommo::Setting("NANOMMO_CAMPUS", "") == "1";
  const absl::StatusOr<nanommo::Content> content = nanommo::ReadContent(
      nanommo::FileSetting("NANOMMO_CONTENT", "data", "content"));
  if (!content.ok()) {
    std::cerr << "nanommo server: " << content.status() << "\n";
    return 1;
  }

  absl::StatusOr<asio::ssl::context> tls = nanommo::ServerTls(
      nanommo::FileSetting("NANOMMO_TLS_CERTIFICATE", "tls/server.crt"),
      nanommo::FileSetting("NANOMMO_TLS_KEY", "tls/server.key"));
  if (!tls.ok()) {
    std::cerr << "nanommo server: " << tls.status() << "\n";
    return 1;
  }

  nanommo::Metrics metrics;
  // civetweb throws when the port's taken, as by another world on this
  // machine, which would end the server without a word on why.
  std::optional<prometheus::Exposer> exposer;
  try {
    exposer.emplace("0.0.0.0:" + std::to_string(*metrics_port));
  } catch (const std::exception& error) {
    std::cerr << "nanommo server: couldn't serve metrics on port "
              << *metrics_port << " (" << error.what()
              << "). Is another server running here? Another world needs a "
                 "port of its own, and NANOMMO_METRICS_PORT too\n";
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
    std::cerr << "nanommo server: " << database_or.status() << "\n";
    return 1;
  }
  const std::unique_ptr<nanommo::Database> database = *std::move(database_or);
  absl::StatusOr<std::unique_ptr<nanommo::Database>> shop_or = connect();
  if (!shop_or.ok()) {
    std::cerr << "nanommo server: " << shop_or.status() << "\n";
    return 1;
  }
  const std::unique_ptr<nanommo::Database> shop = *std::move(shop_or);
  absl::StatusOr<std::unique_ptr<nanommo::Redis>> redis_or =
      nanommo::Redis::Create(
          nanommo::Setting("NANOMMO_REDIS_HOST", "127.0.0.1"));
  if (!redis_or.ok()) {
    std::cerr << "nanommo server: " << redis_or.status() << "\n";
    return 1;
  }
  const std::unique_ptr<nanommo::Redis> redis = *std::move(redis_or);
  nanommo::Tokens tokens(*redis);
  nanommo::Players players(*database, *redis);
  nanommo::Guilds guilds(*database, *redis);
  nanommo::Events events(*redis);
  nanommo::Battles battles(*redis);
  nanommo::ChatLog chat_log(*redis);

  asio::io_context io;
  nanommo::Storyteller storyteller(
      io, nanommo::Setting("NANOMMO_STORYTELLER_HOST", "127.0.0.1"));
  nanommo::Deliveries deliveries(io, *shop);
  absl::StatusOr<std::unique_ptr<nanommo::Server>> server_or =
      nanommo::Server::Create(io, *port, *tls, *interval, name, seed, *content,
                              metrics, tokens, players, guilds, events,
                              storyteller, campus ? &battles : nullptr);
  if (!server_or.ok()) {
    std::cerr << "nanommo server: " << server_or.status() << "\n";
    return 1;
  }
  const std::unique_ptr<nanommo::Server> server = *std::move(server_or);
  const std::string masters = nanommo::Setting("NANOMMO_GAME_MASTERS", "");
  server->SetGameMasters(absl::StrSplit(masters, ',', absl::SkipEmpty()));
  server->SetLiveParty(nanommo::Setting("NANOMMO_LIVE_PARTY", ""));
  server->SetCaller(&battles);
  server->SetDeliveries(&deliveries);
  server->SetChatLog(&chat_log);
  std::cout << "nanommo server: " << name << ", listening on port " << *port
            << ", " << kTicksPerSecond << " ticks/s, "
            << absl::FormatDuration(absl::FromChrono(*interval)) << " per tick"
            << ", world seed " << seed << std::endl;
  if (campus) {
    std::cout << "nanommo server: " << name << "'s Campus Martius" << std::endl;
  }
  const uint64_t content_hash = nanommo::ClientHash(*content);
  std::cout << "nanommo server: content "
            << absl::StrCat(absl::Hex(content_hash, absl::kZeroPad16))
            << std::endl;
  std::cout << "nanommo server: metrics on port " << *metrics_port
            << ", at /metrics" << std::endl;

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
  // As the instance, as two of a world's can run at once, to an OpenTelemetry
  // collector, such as Alloy, when there's one.
  const std::string collector = nanommo::Setting("NANOMMO_OTLP_ENDPOINT", "");
  if (!collector.empty()) {
    nanommo::StartTracing(instance, nanommo::PostTo(collector),
                          metrics.registry().get());
    std::cout << "nanommo server: sending spans to " << collector << std::endl;
  }
  // Consul gets its own thread, so that a slow answer can't hold up a tick.
  asio::thread_pool consul_thread(1);
  asio::post(consul_thread, [] { nanommo::NameThisThread("consul"); });
  // A beat still waiting on Consul is enough, so that beats can't pile up.
  std::atomic<bool> waiting = false;
  // The players, and when Campus Martius closes, as Consul has them.
  std::optional<std::tuple<int, int64_t, int64_t>> listed;
  std::string said;
  // Campus Martius finds its world, which it sends its players back to, and a
  // world its Campus Martius, on Consul's thread too, a look at a time, and
  // tells the server on the server's. Without an answer, it keeps what it had.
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
  // The lambda gets its own object as its first parameter, self, so that it
  // can wait on the timer again. It names its return type, which async_wait
  // checks, so that it doesn't depend on its early return coming first.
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
            // Registering again keeps a critical check critical, so each beat
            // passes it.
            if (status.ok()) {
              status = consul.Pass(nanommo::InstanceId(registration));
            }
            if (status.ok()) {
              listed = shown;
            } else {
              // Consul forgets the worlds when it restarts, so the next beat
              // registers ours again.
              listed.reset();
            }
            const std::string news = status.ok()
                                         ? "registered with Consul as " +
                                               nanommo::InstanceId(registration)
                                         : status.ToString();
            // Once when it changes, not with each heartbeat.
            if (news != said) {
              said = news;
              std::cout << "nanommo server: " << news << std::endl;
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

  // Each client leaves once it's in the next instance, within a few seconds.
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

  // As process one in a container, SIGTERM does nothing unless we handle it.
  asio::signal_set signals(io, SIGINT, SIGTERM);
  signals.async_wait([&](std::error_code, int) {
    heartbeat.cancel();
    consul_thread.join();
    const absl::Status deregistered = consul.Deregister(instance);
    if (!deregistered.ok()) {
      std::cerr << "nanommo server: " << deregistered << "\n";
    }
    // A deploy starts the world's next instance before it stops this one, so
    // with us gone from Consul, the world's newest instance is the next one.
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
    std::cout << "nanommo server: handing " << told
              << (told == 1 ? " player" : " players") << " over to "
              << next->host() << ":" << next->port() << std::endl;
    deadline = std::chrono::steady_clock::now() + kHandOverTime;
    wait({});
  });
  io.run();
  nanommo::StopTracing();
  std::cout << "nanommo server: stopped" << std::endl;
  return 0;
}
