#ifndef NANOMMO_CLIENT_UI_DUEL_WINDOW_H_
#define NANOMMO_CLIENT_UI_DUEL_WINDOW_H_

#include <cstdint>
#include <optional>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Rounded up, which shows 1 until the duel starts.
uint32_t CountdownSeconds(uint32_t milliseconds);

/// The question, the countdown and Fight! of a duel.
class DuelWindow {
 public:
  /// In seconds.
  static constexpr double kFight = 1.0;

  /// In seconds, for the server to hear the answer.
  static constexpr double kAnswering = 1.0;

  std::optional<protocol::DuelAction> Build(const protocol::Duel& duel);

 private:
  protocol::DuelState state_ = protocol::DUEL_NONE;
  double started_ = -kFight;
  double answered_ = -kAnswering;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_DUEL_WINDOW_H_
