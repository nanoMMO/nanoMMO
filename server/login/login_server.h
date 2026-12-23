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

/// Returns an error if MySQL or Redis fails. Client errors go in the reply.
absl::StatusOr<protocol::LoginReply> HandleLogin(
    const protocol::LoginRequest& request, Accounts& accounts, Tokens& tokens,
    Characters& characters);

/// "ok", "refused" for client errors or "failed" for server errors.
const char* Outcome(const absl::StatusOr<protocol::LoginReply>& handled);

/// Logins, characters and the world list, on the io_context thread. The client
/// opens a TLS connection here, then one to a world.
///
/// ```
/// client              login server          MySQL     Redis           world
///   |--username, password-->|                 |         |               |
///   |                       |--SELECT account>|         |               |
///   |                       | Argon2id verify |         |               |
///   |                       |--SET session:<hex>------->|               |
///   |                       |--SELECT players>|         |               |
///   |<--session, characters-|                 |         |               |
///   |                       |                 |         |               |
///   |--session, enter------>|                 |         |               |
///   |                       |--GETEX session:<hex>----->|               |
///   |                       |--SET token:<hex>--------->|               |
///   |<--token---------------|                 |         |               |
///   |                       |                 |         |               |
///   |--Hello{token}, TCP and then UDP---------------------------------->|
///   |                       |                 |         |<--GETDEL token|
///   |                       |                 |         |<--EVAL kTake--|
///   |                       |                 |<--Players::Load()-------|
///   |<--snapshots, UDP--------------------------------------------------|
/// ```
///
/// Sessions last 30 minutes after the last request, tokens 30 seconds and one
/// use. The list of worlds comes from Consul.
class LoginServer {
 public:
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
