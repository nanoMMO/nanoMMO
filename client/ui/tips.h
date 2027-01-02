#ifndef NANOMMO_CLIENT_UI_TIPS_H_
#define NANOMMO_CLIENT_UI_TIPS_H_

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string>

#include <imgui.h>

#include "client/platform/key_table.h"

namespace nanommo {

struct Tip {
  const char* text;
  /// Is about the keyboard or the mouse, and left out on a touch screen.
  bool keys = false;
  /// Whose keys $0 and $1 stand for in the text.
  std::array<Action, 2> names{};
};

std::span<const Tip> LoadingTips();
std::span<const Tip> DeathTips();
/// For a player who dies with a healing potion in the bag.
const Tip& PotionTip();

/// Starts at a random tip and advances each time a screen opens.
class Tips {
 public:
  explicit Tips(std::span<const Tip> tips) : tips_(tips) {}

  /// `fitting` takes the place of the next one, unless it was the last one or
  /// is about keys on a touch screen.
  void Follow(bool up, bool touch, const Tip* fitting = nullptr);

  const char* text() const { return shown_ ? shown_->text : nullptr; }
  /// Translated and with the player's keys. Empty before the first one.
  std::string Words() const;

 private:
  std::span<const Tip> tips_;
  std::optional<std::size_t> at_;
  const Tip* shown_ = nullptr;
  bool up_ = false;
};

void DrawTip(ImDrawList* draw, ImFont* title, ImFont* text,
             const std::string& tip, float y, bool above, float alpha);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_TIPS_H_
