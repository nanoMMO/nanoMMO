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

/// Builds a skill out of parts, opened by /design.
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
  /// Selected part id by part kind, 0 for none.
  std::array<int, 3> picked_{};
  std::array<char, 21> name_{};
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_DESIGN_WINDOW_H_
