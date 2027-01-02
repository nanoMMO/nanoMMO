#ifndef NANOMMO_CLIENT_UI_COMBAT_TEXT_H_
#define NANOMMO_CLIENT_UI_COMBAT_TEXT_H_

#include <cstdint>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A number that rises over a unit, such as a hit's damage, or the word of a
/// miss.
struct Popup {
  std::string text;
  /// A monster's id, or else a player's.
  uint32_t unit = 0;
  bool monster = false;
  /// The damage of one of your hits.
  bool hit = false;
  protocol::HitResult result = protocol::HIT_NORMAL;
  Color color = WHITE;
  float scale = 1.0f;
  /// From 0 for a hit like your usual ones or lighter to 1 for one that's more
  /// than twice as hard. Critical hits and misses stay at 0.
  float heavy = 0.0f;
  /// Counts the hits, which take turns at where they rise.
  uint32_t turn = 0;
  /// In seconds.
  float age = 0.0f;
};

/// How a number is drawn at an age. It lands large, settles and rises. Your
/// hits rise at once and are gone after 1.1 s, and the others can be read
/// before they rise. Your critical hits pop from 1.8 to 0.9 and back to 1 in
/// 0.22 s, and go on as your other hits do.
///
/// ```
///           your hits                  the others
///  scale    1.5 |.                     1.25 |.  ___
///               | '.                        | \/   ''--..
///             1 |   '-------.___  0.85    1 |            ''-- 0.85
///             s 0   0.13  0.75  1.1         0  0.18         1.5
/// ```
struct PopupPose {
  float scale = 1.0f;
  /// Share of the way up, [0, 1].
  float rise = 0.0f;
  float shown = 1.0f;
};

PopupPose PoseOf(const Popup& popup);

/// What the distance from you does to the numbers of the others, by the scale
/// and the share shown. The ones of a fight far away would be written over each
/// other.
PopupPose FromAfar(float meters);

/// Apart from the drawing, which lets it be tested without a window.
class CombatText {
 public:
  /// In seconds.
  static constexpr float kLife = 1.5f;
  /// Of your hits.
  static constexpr float kYours = 1.1f;
  /// How long your critical hits pop before they rise.
  static constexpr float kPops = 0.22f;
  /// Until a number over you has risen by the height of the digits.
  static constexpr float kClears = 0.8f;
  /// Places of the numbers over you.
  static constexpr uint32_t kOverYou = 3;

  void Add(const protocol::Event& event, uint32_t you);

  void Update(float seconds);

  const std::vector<Popup>& popups() const { return popups_; }

 private:
  /// Your hits take turns at a few places, and a quick fourth one would be
  /// written over the first.
  void LeavePlaceTo(const Popup& hit);
  void AddYourHit(Popup popup, const protocol::Event& event);
  /// Popup::turn of a hit by another player, counted for each unit.
  uint32_t TurnAt(const Popup& next) const;
  /// Popup::turn of a number over you, which is the first place whose last
  /// number has risen out of the way.
  uint32_t FreePlace(const Popup& next) const;
  /// Popup::heavy of a hit, which goes into the average.
  float Weigh(float damage);

  std::vector<Popup> popups_;
  /// The average of your last hits, or 0 before the first.
  float usual_ = 0.0f;
  uint32_t yours_ = 0;
};

/// `shown` is the opacity of all of them, [0, 1].
void DrawCombatText(const CombatText& text, const std::vector<Figure>& figures,
                    const Camera3D& camera, float shown);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_COMBAT_TEXT_H_
