#ifndef NANOMMO_CLIENT_FIGURES_SLINGS_H_
#define NANOMMO_CLIENT_FIGURES_SLINGS_H_

#include <array>
#include <span>

#include <raylib.h>

namespace nanommo {

/// What a hand holds, on the way to the back and from it.
struct Stow {
  /// In seconds, from when a hand last needed it to when it's put away.
  static constexpr float kRest = 6.0f;
  /// In seconds, for all of the way there and all of the way back.
  static constexpr float kAway = 0.85f;
  static constexpr float kDraw = 0.22f;
  /// The share at which the hand lets go of it on the back, or takes it.
  static constexpr float kHung = 0.6f;

  /// In seconds, since a hand last needed it.
  float rest = 0.0f;
  /// From 0 in the hand to 1 on the back, with the hand down again.
  float share = 0.0f;
  /// In the last update, a hand hung it up or took it.
  bool changed = false;

  /// A blow keeps out what's in the hand, and an attack or a skill draws it.
  void Update(bool used, bool hurt, float seconds);

  bool hung() const { return share >= kHung; }

  /// How far up the way to the back the hand is, from 0 to 1.
  float Climb() const;

  bool operator==(const Stow&) const = default;
};

/// In the hand, for a figure that doesn't put it away.
inline constexpr Stow kKept{.rest = -1.0f};

/// On the back, for one that comes into sight.
inline constexpr Stow kStowed{.rest = Stow::kRest, .share = 1.0f};

/// A weapon's shape as it lies on a back, in meters. It's along y, with the
/// grip at 0 and the flat along z.
struct Sling {
  float foot = 0.0f;
  float tip = 0.0f;
  /// Half the width, and half the thickness near the grip and near the tip.
  float wide = 0.0f;
  float slim = 0.0f;
  float thick = 0.0f;
  float guard = 0.0f;
  /// With the tip up, as what's held by the middle goes.
  bool upright = false;
  /// A shield, with the foot down and the front, z, away from the back.
  bool flat = false;
  /// Where a hand takes it on the back.
  float take = 0.0f;
  /// In radians from upright.
  float slant = 0.0f;
  /// How much higher than that of the shoulder it's taken.
  float raised = 0.0f;
};

Sling SlingOf(std::span<const Vector3> corners, bool upright);
Sling ShieldSlingOf(std::span<const Vector3> corners);

/// How far a figure's back is behind the rig's middle, at the chest and at the
/// waist, and how far out a shoulder's joint is.
struct Rear {
  float high = 0.0f;
  float low = 0.0f;
  float head = 0.0f;
  float shoulder = 0.16f;

  void Cover(const Rear& other);

  /// Over all the rest.
  void Cloak();
};

/// What of a mesh lies on the back, by the corners as the rig stands.
Rear RearOf(const Mesh& mesh);

/// From the weapon's space to the rig's as it stands. `side` is -1 for
/// what the right hand takes and 1 for the left.
Matrix OnBack(const Sling& sling, const Rear& rear, float side);

/// From a shield's space to that of the forearm between two joints. `out`
/// is the way the front faces and `up` the chest's, which it keeps to as the
/// arm turns.
Matrix OnArm(Vector3 elbow, Vector3 wrist, Vector3 out, Vector3 up);

/// What lies over the cloth of a cloak, from end to end, in the world.
struct Slung {
  Vector3 from;
  Vector3 to;
  float wide;
  float thick;
};

/// What a hand takes to the back, from item space to the model's.
struct Load {
  Matrix held;
  Matrix hung;
  /// In item space, where the hand has it now and where it takes it there.
  Vector3 grip;
  Vector3 take;
};

/// The way round the shoulder, where `chest` is the chest's matrix.
struct Way {
  std::array<Vector3, 2> hand;
  std::array<Quaternion, 2> turns;
  /// The ways the elbow points, halfway there and at the top.
  std::array<Vector3, 2> elbow;
};

Way WayOf(const Load& load, const Matrix& chest, float side,
          const Sling& sling);

/// Where the hand is, `climb` of the way.
Vector3 HandAt(const Load& load, const Way& way, float climb);

/// What it takes there goes along, as it was in the hand at 0.
Matrix CarriedAt(const Load& load, const Way& way, float climb);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SLINGS_H_
