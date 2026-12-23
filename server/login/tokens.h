#ifndef NANOMMO_SERVER_LOGIN_TOKENS_H_
#define NANOMMO_SERVER_LOGIN_TOKENS_H_

#include <chrono>
#include <cstdint>
#include <string>

#include "absl/status/statusor.h"

#include "server/storage/redis.h"
#include "server/telemetry/tracing.h"

namespace nanommo {

/// 32 random bytes in hex. Requires sodium_init(), which Tokens calls.
std::string RandomHex();

class Tokens {
 public:
  static constexpr std::chrono::seconds kLifetime{30};
  /// Counted from the last request.
  static constexpr std::chrono::minutes kSessionLifetime{30};

  explicit Tokens(Redis& redis);

  /// Single use. Stores the trace context with the player id.
  absl::StatusOr<std::string> Issue(uint32_t player_id);

  /// NotFound for an unknown, used or expired token.
  absl::StatusOr<uint32_t> Redeem(const std::string& token,
                                  SpanContext* issuer = nullptr);

  absl::StatusOr<std::string> Open(uint32_t account_id);

  /// Renews the session for kSessionLifetime. NotFound if it has expired.
  absl::StatusOr<uint32_t> AccountOf(const std::string& session);

 private:
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_LOGIN_TOKENS_H_
