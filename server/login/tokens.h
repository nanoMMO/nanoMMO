#ifndef NANOMMO_SERVER_LOGIN_TOKENS_H_
#define NANOMMO_SERVER_LOGIN_TOKENS_H_

#include <chrono>
#include <cstdint>
#include <string>

#include "absl/status/statusor.h"

#include "server/storage/redis.h"
#include "server/telemetry/tracing.h"

namespace nanommo {

/// 32 random bytes, in hex. Tokens starts libsodium, which this needs.
std::string RandomHex();

class Tokens {
 public:
  static constexpr std::chrono::seconds kLifetime{30};
  /// After its last request.
  static constexpr std::chrono::minutes kSessionLifetime{30};

  explicit Tokens(Redis& redis);

  /// Good for one entry to a world. It carries the request's trace on.
  absl::StatusOr<std::string> Issue(uint32_t player_id);

  /// NotFound for an unknown, used or expired token. The issuer gets the span
  /// that issued it.
  absl::StatusOr<uint32_t> Redeem(const std::string& token,
                                  SpanContext* issuer = nullptr);

  absl::StatusOr<std::string> Open(uint32_t account_id);

  /// Starts kSessionLifetime again. NotFound once it's run out.
  absl::StatusOr<uint32_t> AccountOf(const std::string& session);

 private:
  Redis& redis_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_LOGIN_TOKENS_H_
