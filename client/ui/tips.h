#ifndef NANOMMO_CLIENT_UI_TIPS_H_
#define NANOMMO_CLIENT_UI_TIPS_H_

#include <cstddef>
#include <optional>
#include <span>

#include <imgui.h>

namespace nanommo {

/// English text, translated when shown.
struct Tip {
  const char* text;
  bool keys = false;
};

std::span<const Tip> LoadingTips();
std::span<const Tip> DeathTips();

/// Cycles through tips, starting at a random one. Advances
/// each time a screen opens.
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

/// Uses title for the heading and text for the tip.
void DrawTip(ImDrawList* draw, ImFont* title, ImFont* text, const char* tip,
             float y, bool above, float alpha);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_TIPS_H_
