#include <csignal>
#include <cstdint>
#include <exception>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "absl/log/log.h"
#include "absl/status/statusor.h"
#include "asio/io_context.hpp"
#include "asio/signal_set.hpp"
#include "asio/ssl/context.hpp"
#include "prometheus/exposer.h"

#include "common/protocol/settings.h"
#include "common/protocol/tls.h"
#include "common/protocol/version.h"
#include "server/login/accounts.h"
#include "server/login/characters.h"
#include "server/login/consul.h"
#include "server/login/login_server.h"
#include "server/login/tokens.h"
#include "server/storage/database.h"
#include "server/storage/redis.h"
#include "server/telemetry/logging.h"
#include "server/telemetry/metrics.h"
#include "server/telemetry/tracing.h"

int main() {
  nanommo::StartLogging();
  LOG(INFO) << "nanommo login " << nanommo::kVersion;
  constexpr uint16_t kPort = 7778;
  absl::StatusOr<asio::ssl::context> tls = nanommo::ServerTls(
      nanommo::FileSetting("NANOMMO_TLS_CERTIFICATE", "tls/server.crt"),
      nanommo::FileSetting("NANOMMO_TLS_KEY", "tls/server.key"));
  if (!tls.ok()) {
    LOG(ERROR) << tls.status();
    return 1;
  }

  // libmysqlclient takes localhost for a Unix socket.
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
  nanommo::Accounts accounts(*database);
  nanommo::Tokens tokens(*redis);
  nanommo::Characters characters(*database);
  nanommo::Consul consul(nanommo::Setting("NANOMMO_CONSUL_HOST", "127.0.0.1"));

  nanommo::LoginMetrics metrics;
  const std::string metrics_port =
      nanommo::Setting("NANOMMO_METRICS_PORT", "9467");
  std::optional<prometheus::Exposer> exposer;
  try {
    exposer.emplace("0.0.0.0:" + metrics_port);
  } catch (const std::exception& error) {
    LOG(ERROR) << "couldn't serve metrics on port " << metrics_port << " ("
               << error.what() << ")";
    return 1;
  }
  exposer->RegisterCollectable(metrics.registry());
  LOG(INFO) << "metrics on port " << metrics_port << ", at /metrics";

  const std::string collector = nanommo::Setting("NANOMMO_OTLP_ENDPOINT", "");
  if (!collector.empty()) {
    nanommo::StartTracing("login", nanommo::PostTo(collector),
                          metrics.registry().get());
    LOG(INFO) << "sending spans to " << collector;
  }

  asio::io_context io;
  absl::StatusOr<std::unique_ptr<nanommo::LoginServer>> server_or =
      nanommo::LoginServer::Create(io, kPort, *tls, accounts, tokens,
                                   characters, consul, metrics);
  if (!server_or.ok()) {
    LOG(ERROR) << server_or.status();
    return 1;
  }
  const std::unique_ptr<nanommo::LoginServer> server = *std::move(server_or);
  LOG(INFO) << "listening on port " << kPort;

  asio::signal_set signals(io, SIGINT, SIGTERM);
  signals.async_wait([&io](std::error_code, int) { io.stop(); });
  io.run();
  nanommo::StopTracing();
  LOG(INFO) << "stopped";
  return 0;
}
