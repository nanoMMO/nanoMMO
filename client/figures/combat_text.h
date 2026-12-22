#ifndef NANOMMO_CLIENT_FIGURES_COMBAT_TEXT_H_
#define NANOMMO_CLIENT_FIGURES_COMBAT_TEXT_H_

#include <cstdint>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A number that rises over a unit, such as a hit's damage.
struct Popup {
  std::string text;
  /// A monster's id, or else a player's.
  uint32_t unit = 0;
  bool monster = false;
  Color color = WHITE;
  float scale = 1.0f;
  /// Counts the hits, which take turns at where they rise.
  uint32_t turn = 0;
  /// In seconds.
  float age = 0.0f;
};

/// Apart from the drawing, which lets it be tested without a window.
class CombatText {
 public:
  /// In seconds.
  static constexpr float kLife = 1.5f;

  void Add(const protocol::Event& event, uint32_t you);

  void Update(float seconds);

  const std::vector<Popup>& popups() const { return popups_; }

 private:
  std::vector<Popup> popups_;
  uint32_t yours_ = 0;
  uint32_t theirs_ = 0;
};

void DrawCombatText(const CombatText& text, const std::vector<Figure>& figures,
                    const Camera3D& camera);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_COMBAT_TEXT_H_
