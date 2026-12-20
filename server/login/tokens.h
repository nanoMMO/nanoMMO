#ifndef NANOMMO_SERVER_LOGIN_TOKENS_H_
#define NANOMMO_SERVER_LOGIN_TOKENS_H_

#include <chrono>
#include <cstdint>
#include <string>

#include "absl/status/statusor.h"

#include "server/storage/redis.h"
#include "server/telemetry/tracing.h"

namespace nanommo {

/// 32 random bytes, in hex, which nobody can guess or make again: a token, a
/// session, or a trade's id. Tokens initialises libsodium, which it needs.
std::string RandomHex();

class Tokens {
 public:
  static constexpr std::chrono::seconds kLifetime{30};
  /// How long a login's session lasts after its last request.
  static constexpr std::chrono::minutes kSessionLifetime{30};

  explicit Tokens(Redis& redis);

  /// A token to enter a world with, once, as the player with the id: a
  /// character, from the login server, or one moving to another instance.
  /// Issued for a traced request, its record carries on the trace.
  absl::StatusOr<std::string> Issue(uint32_t player_id);

  /// Returns NotFound for an unknown, used or expired token. With an issuer, it
  /// gets the span that issued the token, for the redeeming request to carry on
  /// from, or none if that wasn't traced.
  absl::StatusOr<uint32_t> Redeem(const std::string& token,
                                  SpanContext* issuer = nullptr);

  /// A session for the account, which its next requests to the login server
  /// go with in place of the name and the password.
  absl::StatusOr<std::string> Open(uint32_t account_id);

  /// The account the session is for, which keeps it going for another
  /// kSessionLifetime, or a NotFound error once it's run out.
  absl::StatusOr<uint32_t> AccountOf(const std::string& session);

 private:
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_LOGIN_TOKENS_H_
