#ifndef NANOMMO_CLIENT_UI_DESIGN_WINDOW_H_
#define NANOMMO_CLIENT_UI_DESIGN_WINDOW_H_

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "client/figures/animator.h"
#include "common/content/skills.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Such as "Fire Bolt of Reach", in English, since the server takes only the
/// letters A to Z and at most 20 of them. Leaves out the element if it doesn't
/// fit.
std::string SuggestedName(const skills::Part& shape,
                          const skills::Part& element,
                          const skills::Part* modifier);

/// Builds a skill out of parts, opened by /design and from the menu.
class DesignWindow {
 public:
  explicit DesignWindow(SkillTable skills) : skills_(std::move(skills)) {}

  void Open() { open_ = true; }
  bool open() const { return open_; }
  void Close() { open_ = false; }

  std::optional<protocol::Design> Build(const std::vector<Figure>& figures,
                                        const protocol::World& world);

 private:
  SkillTable skills_;
  bool open_ = false;
  /// Selected part id by part kind, 0 for none.
  std::array<int, 3> picked_{};
  /// Empty for the suggested name.
  std::array<char, 21> name_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_DESIGN_WINDOW_H_
