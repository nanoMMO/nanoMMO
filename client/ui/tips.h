#ifndef NANOMMO_CLIENT_UI_TIPS_H_
#define NANOMMO_CLIENT_UI_TIPS_H_

#include <cstddef>
#include <optional>
#include <span>

#include <imgui.h>

namespace nanommo {

/// Something worth knowing about the game, in English, which shows in the
/// player's language.
struct Tip {
  const char* text;
  /// Whether it's about a key, which a touch screen hasn't got.
  bool keys = false;
};

/// The tips on the loading screen, about the whole game, and on the death
/// screen, about staying alive.
std::span<const Tip> LoadingTips();
std::span<const Tip> DeathTips();

/// The tips of a screen that comes and goes, a tip each time it comes up, in
/// their order from one picked at random.
class Tips {
 public:
  explicit Tips(std::span<const Tip> tips) : tips_(tips) {}

  /// Moves on to the next tip as the screen comes up, from whether it's up,
  /// past the tips about keys on a touch screen.
  void Follow(bool up, bool touch);

  /// The tip to show, in English, or null before the first.
  const char* text() const { return at_ ? tips_[*at_].text : nullptr; }

 private:
  std::span<const Tip> tips_;
  std::optional<std::size_t> at_;
  bool up_ = false;
};

/// Draws a tip in the player's language in the middle of the screen's width,
/// under a small gold heading, wrapped to a comfortable width. It starts y down
/// the screen, or ends there when `above`, and shows as much as alpha says.
void DrawTip(ImDrawList* draw, const char* text, float y, bool above,
             float alpha);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_TIPS_H_
