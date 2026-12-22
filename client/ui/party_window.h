#ifndef NANOMMO_CLIENT_UI_PARTY_WINDOW_H_
#define NANOMMO_CLIENT_UI_PARTY_WINDOW_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include <raylib.h>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// The others in your party, and the question when someone asks you to join.
class PartyWindow {
 public:
  /// The rest are a scroll away.
  static constexpr std::size_t kShown = 10;

  /// In seconds, as a duel's answer does.
  static constexpr double kAnswering = 1.0;

  /// Without rows, the question alone. Returns the answer, once.
  std::optional<protocol::PartyAction> Build(const protocol::Party& party,
                                             uint32_t you, Vector2 corner,
                                             bool rows);

  bool* mutable_visible() { return &visible_; }
  void Toggle() { visible_ = !visible_; }

 private:
  std::optional<protocol::PartyAction> BuildQuestion(const std::string& from);

  bool visible_ = true;
  int members_ = 0;
  std::string asked_by_;
  double answered_ = -kAnswering;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PARTY_WINDOW_H_
