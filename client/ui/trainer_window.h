#ifndef NANOMMO_CLIENT_UI_TRAINER_WINDOW_H_
#define NANOMMO_CLIENT_UI_TRAINER_WINDOW_H_

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "client/figures/animator.h"
#include "common/content/skills.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A window with the skills a trainer teaches, which opens when the player
/// clicks the trainer.
class TrainerWindow {
 public:
  explicit TrainerWindow(const SkillTable& skills) : skills_(skills) {}

  void Open(uint32_t npc, std::string name, std::vector<uint32_t> teaches);

  bool open() const { return npc_.has_value(); }
  void Close() { npc_.reset(); }

  /// Draws the window, while it's open: each skill, with a button to learn
  /// it, once the player has reached its level. Returns the skill the player
  /// asks for.
  std::optional<protocol::Learn> Build(const std::vector<Figure>& figures,
                                       const protocol::World& world);

 private:
  const SkillTable& skills_;
  std::optional<uint32_t> npc_;
  std::string name_;
  std::vector<uint32_t> teaches_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_TRAINER_WINDOW_H_
