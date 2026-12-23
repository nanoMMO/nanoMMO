#ifndef NANOMMO_CLIENT_FIGURES_SLINGS_H_
#define NANOMMO_CLIENT_FIGURES_SLINGS_H_

#include <array>
#include <span>

#include <raylib.h>

namespace nanommo {

/// What a hand holds, on its way to the back and from it.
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

  /// How far up its way to the back the hand is, from 0 to 1.
  float Climb() const;

  bool operator==(const Stow&) const = default;
};

/// In the hand, for a figure that doesn't put it away.
inline constexpr Stow kKept{.rest = -1.0f};

/// On the back, for one that comes into sight.
inline constexpr Stow kStowed{.rest = Stow::kRest, .share = 1.0f};

/// A weapon's shape as it lies on a back, in meters. It's along y, with its
/// grip at 0 and its flat along z.
struct Sling {
  float foot = 0.0f;
  float tip = 0.0f;
  /// Half its width, and half its thickness near the grip and near the tip.
  float wide = 0.0f;
  float slim = 0.0f;
  float thick = 0.0f;
  float guard = 0.0f;
  /// With its tip up, as what's held by its middle goes.
  bool upright = false;
  /// Where a hand takes it on the back.
  float take = 0.0f;
  /// In radians from upright.
  float slant = 0.0f;
  /// How much higher than the shoulder's own it's taken.
  float raised = 0.0f;
};

Sling SlingOf(std::span<const Vector3> corners, bool upright);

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

/// What of a mesh lies on the back, by its corners as the rig stands.
Rear RearOf(const Mesh& mesh);

/// From the weapon's own space to the rig's as it stands. `side` is -1 for
/// what the right hand takes and 1 for the left.
Matrix OnBack(const Sling& sling, const Rear& rear, float side);

/// A shield, flat against the back.
struct Plate {
  Vector3 middle{0.0f, 0.0f, 0.0f};
  float thick = 0.0f;
  float reach = 0.0f;
};

Plate PlateOf(const Mesh& mesh);
Matrix OnBack(const Plate& plate, const Rear& rear);

/// What lies over the cloth of a cloak, from end to end, in the world.
struct Slung {
  Vector3 from;
  Vector3 to;
  float wide;
  float thick;
};

/// What a hand takes to the back, from its own space to the model's.
struct Load {
  Matrix held;
  Matrix hung;
  /// In its own space, where the hand has it now and where it takes it there.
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

Way WayOf(const Load& load, const Matrix& chest, float side, bool upright);
Way FlatWayOf(const Load& load, const Matrix& chest, float side);

/// Where the hand is, `climb` of the way.
Vector3 HandAt(const Load& load, const Way& way, float climb);

/// What it takes there goes along, as it was in the hand at 0.
Matrix CarriedAt(const Load& load, const Way& way, float climb);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_SLINGS_H_
