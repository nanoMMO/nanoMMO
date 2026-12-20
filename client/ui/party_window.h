#ifndef NANOMMO_CLIENT_UI_PARTY_WINDOW_H_
#define NANOMMO_CLIENT_UI_PARTY_WINDOW_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

#include <raylib.h>

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Your party, first under your frame and then wherever you drag it by its
/// title, with a row for each of its other players, the first ten, showing
/// their name, level and health, a crown on its leader, and a question when a
/// player asks you to join theirs, with Join and Not now. Closed, it opens
/// again on Y or when someone joins.
class PartyWindow {
 public:
  static constexpr std::size_t kShown = 10;

  /// How long an answer hides the question, in seconds, while the server
  /// hears it, as a duel's does.
  static constexpr double kAnswering = 1.0;

  /// Draws the party from its top left corner, for your character id, with
  /// its rows or, as on a touch screen, the question alone. Returns your
  /// answer to the question, once.
  std::optional<protocol::PartyAction> Build(const protocol::Party& party,
                                             uint32_t you, Vector2 corner,
                                             bool rows);

  bool* mutable_visible() { return &visible_; }
  void Toggle() { visible_ = !visible_; }

 private:
  std::optional<protocol::PartyAction> BuildQuestion(const std::string& from);

  bool visible_ = true;
  /// How many players the party had, which opens it again when it grows.
  int members_ = 0;
  /// Who asked us last, and when we answered them, by ImGui's clock.
  std::string asked_by_;
  double answered_ = -kAnswering;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_PARTY_WINDOW_H_
