#ifndef NANOMMO_CLIENT_UI_TIPS_H_
#define NANOMMO_CLIENT_UI_TIPS_H_

#include <cstddef>
#include <optional>
#include <span>

#include <imgui.h>

namespace nanommo {

/// In English, and shown in the player's language.
struct Tip {
  const char* text;
  bool keys = false;
};

std::span<const Tip> LoadingTips();
std::span<const Tip> DeathTips();

/// A tip each time a screen comes up, in order from one picked at random.
class Tips {
 public:
  explicit Tips(std::span<const Tip> tips) : tips_(tips) {}

  void Follow(bool up, bool touch);

  const char* text() const { return at_ ? tips_[*at_].text : nullptr; }

 private:
  std::span<const Tip> tips_;
  std::optional<std::size_t> at_;
  bool up_ = false;
};

/// With the heading in the title's font, and the tip in the text's.
void DrawTip(ImDrawList* draw, ImFont* title, ImFont* text, const char* tip,
             float y, bool above, float alpha);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_TIPS_H_
