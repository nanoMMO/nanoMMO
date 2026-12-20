#ifndef NANOMMO_SERVER_LOGIN_LOGIN_SERVER_H_
#define NANOMMO_SERVER_LOGIN_LOGIN_SERVER_H_

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "asio/io_context.hpp"
#include "asio/ip/address.hpp"
#include "asio/ip/tcp.hpp"
#include "asio/ssl/context.hpp"

#include "common/protocol/nanommo.pb.h"
#include "server/login/accounts.h"
#include "server/login/characters.h"
#include "server/login/consul.h"
#include "server/login/tokens.h"
#include "server/net/token_bucket.h"
#include "server/telemetry/metrics.h"

namespace nanommo {

/// Answers a login or new account with a session and characters, then new or
/// deleted characters or a world token, with the characters after. Player
/// mistakes are readable errors, and a status means MySQL or Redis is down.
absl::StatusOr<protocol::LoginReply> HandleLogin(
    const protocol::LoginRequest& request, Accounts& accounts, Tokens& tokens,
    Characters& characters);

/// What came of a request, for the metrics: "ok", "refused" when the reply
/// says why not, as for a wrong password, which is the player's mistake, or
/// "failed" when the servers couldn't answer it.
const char* Outcome(const absl::StatusOr<protocol::LoginReply>& handled);

class LoginServer {
 public:
  /// Starts listening on the port, or returns why it couldn't. Each client
  /// talks to it over TLS, with the context. Each request it answers goes
  /// into the metrics, with how long it took.
  static absl::StatusOr<std::unique_ptr<LoginServer>> Create(
      asio::io_context& io, uint16_t port, asio::ssl::context& tls,
      Accounts& accounts, Tokens& tokens, Characters& characters,
      Consul& consul, LoginMetrics& metrics);

 private:
  LoginServer(asio::io_context& io, asio::ssl::context& tls, Accounts& accounts,
              Tokens& tokens, Characters& characters, Consul& consul,
              LoginMetrics& metrics);

  absl::Status Start(uint16_t port);
  void Accept();
  protocol::LoginReply ListWorlds();
  bool Allow(const asio::ip::address& address, const std::string& username);

  asio::ip::tcp::acceptor acceptor_;
  asio::ssl::context& tls_;
  Accounts& accounts_;
  Tokens& tokens_;
  Characters& characters_;
  Consul& consul_;
  LoginMetrics& metrics_;
  protocol::LoginReply worlds_;
  std::chrono::steady_clock::time_point worlds_at_;
  TokenBuckets address_limits_;
  TokenBuckets account_limits_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_LOGIN_LOGIN_SERVER_H_
