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

/// Where a player makes a skill of their own out of parts, on /design.
class DesignWindow {
 public:
  explicit DesignWindow(SkillTable skills) : skills_(std::move(skills)) {}

  void Open() { open_ = true; }
  bool open() const { return open_; }
  void Close() { open_ = false; }

  std::optional<protocol::Design> Build(const std::vector<Figure>& figures);

 private:
  SkillTable skills_;
  bool open_ = false;
  /// The picked part of each kind, by its id, or 0 for none.
  std::array<int, 3> picked_{};
  std::array<char, 21> name_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_DESIGN_WINDOW_H_
