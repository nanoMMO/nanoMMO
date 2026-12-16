#ifndef NANOMMO_CLIENT_UI_DESIGN_WINDOW_H_
#define NANOMMO_CLIENT_UI_DESIGN_WINDOW_H_

#include <array>
#include <optional>
#include <utility>
#include <vector>

#include "client/figures/animator.h"
#include "common/content/skills.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A window to design a skill in, from a shape, an element and a modifier or
/// none, which /design opens.
class DesignWindow {
 public:
  explicit DesignWindow(SkillTable skills) : skills_(std::move(skills)) {}

  void Open() { open_ = true; }
  bool open() const { return open_; }
  void Close() { open_ = false; }

  /// Draws the window while it's open, with the parts of each kind, greyed out
  /// past the player's level, what the picked ones make, and a field for its
  /// name. Returns the design the player sends.
  std::optional<protocol::Design> Build(const std::vector<Figure>& figures);

 private:
  SkillTable skills_;
  bool open_ = false;
  /// The part of each kind picked, by its id, or 0 for none.
  std::array<int, 3> picked_{};
  std::array<char, 21> name_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_DESIGN_WINDOW_H_
