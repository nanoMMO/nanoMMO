#ifndef NANOMMO_CLIENT_UI_DUEL_WINDOW_H_
#define NANOMMO_CLIENT_UI_DUEL_WINDOW_H_

#include <cstdint>
#include <optional>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Rounded up, to count down to 1.
uint32_t CountdownSeconds(uint32_t milliseconds);

/// Duel invitation, countdown and start signal.
class DuelWindow {
 public:
  /// Seconds.
  static constexpr double kFight = 1.0;

  /// Seconds to hide the invitation after an answer, until the
  /// server has processed it.
  static constexpr double kAnswering = 1.0;

  std::optional<protocol::DuelAction> Build(const protocol::Duel& duel);

 private:
  protocol::DuelState state_ = protocol::DUEL_NONE;
  double started_ = -kFight;
  double answered_ = -kAnswering;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_DUEL_WINDOW_H_
