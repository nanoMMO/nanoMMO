#ifndef NANOMMO_CLIENT_RENDER_PARTING_H_
#define NANOMMO_CLIENT_RENDER_PARTING_H_

#include <map>
#include <optional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/render/uniforms.h"

namespace nanommo {

/// Dissolves trees and buildings close to the lens, and thins leaves, street
/// furniture and shop signs in a cone from the camera to the player. Same math
/// as parting.glsl.
class Parting {
 public:
  /// Street furniture is what the camera doesn't move in front of, such as a
  /// stall, a well or a lamp post. Signs hang at the height of the camera and
  /// give way altogether.
  enum class Of { kLeaves, kWood, kBuilt, kFurniture, kSigns };

  explicit Parting(const Camera3D& camera);

  /// Opacity at a point, [0, 1].
  float Left(Vector3 at, Of what) const;

  /// Conservative test. False if the whole box stays opaque. kLeaves includes
  /// the wood of the tree.
  bool Reaches(const BoundingBox& box, Of what) const;

  /// Sets the parameters of leaves and wood for kLeaves and kWood, which the
  /// shader tells apart by their color.
  void Shade(const Uniforms& shader, Of what) const;

 private:
  /// Meters. Distances from the camera where it's gone and where it's opaque,
  /// and the half size of the thinned part at the player, 0 for none. `thins`
  /// is the share of the opacity that's lost there.
  struct Give {
    float gone = 0.0f;
    float whole = 0.0f;
    float wide = 0.0f;
    float tall = 0.0f;
    float thins = 0.0f;
  };

  static Give Mixed(const Give& a, const Give& b, float share);
  /// The larger one of a tree, which is that of the leaves.
  const Give& GiveOf(Of what) const;

  /// Bounds of the affected volume.
  BoundingBox zone_{};
  Vector3 lens_{};
  Vector3 way_{};
  Vector3 up_{};
  float far_ = 0.0f;
  Give leaves_;
  Give wood_;
  Give built_;
  Give furniture_;
  Give signs_;
};

/// A cylinder around the trunk of a tree. Meters.
struct Trunk {
  Vector3 foot{};
  float radius = 0.0f;
  float height = 0.0f;
};

/// Opacity of the trunks that cover the player.
///
/// ```
///   solid --- covers for kWaits ---> fades to kLeft in kFades
///     ^                                      |
///     +------- back in kFades <--- clear ----+
/// ```
class TrunkFades {
 public:
  /// Trunks that fade at the same time.
  static constexpr int kMost = 2;
  /// Seconds. A player who runs or turns the view is past most trunks within
  /// the longer wait. One who stands, as in a fight, gets the shorter one.
  static constexpr float kWaits = 0.5f;
  static constexpr float kWaitsAtRest = 0.1f;
  static constexpr float kFades = 0.25f;
  static constexpr float kLeft = 0.33f;

  /// The camera looks at the chest of the player. The indices of `trunks` stay
  /// the same from call to call.
  void Update(const Camera3D& camera, std::span<const Trunk> trunks,
              float seconds);
  void Clear() {
    covering_.clear();
    last_.reset();
  }

  /// Opacity of a trunk by its index, 1 for index -1.
  float Left(int trunk) const;

  /// Indices of the trunks that aren't opaque.
  std::vector<int> fading() const;

 private:
  struct Covering {
    float seconds = 0.0f;
    /// From opaque to kLeft, [0, 1].
    float faded = 0.0f;
  };
  /// Whether neither the camera nor the player has moved much since the last
  /// call.
  bool AtRest(const Camera3D& camera, float seconds) const;

  std::map<int, Covering> covering_;
  std::optional<Camera3D> last_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_PARTING_H_
