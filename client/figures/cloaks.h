#ifndef NANOMMO_CLIENT_FIGURES_CLOAKS_H_
#define NANOMMO_CLIENT_FIGURES_CLOAKS_H_

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <vector>

#include <raylib.h>

#include "client/figures/characters.h"
#include "client/render/instances.h"
#include "common/content/items.h"

namespace nanommo {

/// Shape of a cloak in closed form. The shoulders carry the top rows, and the
/// rest hangs along a curve that three damped springs bend.
///
/// ```
///   air, turn -> lift   angle at the shoulders      |
///                trail  angle at the hem, behind it |-> points -> mesh
///                sway   angle to the side           |
/// ```
class Cloth {
 public:
  static constexpr int kAcross = 9;
  static constexpr int kDown = 11;
  /// Rows from the collar to the shoulders, fixed to the torso.
  static constexpr int kMantle = 3;
  static constexpr int kPoints = kAcross * kDown;

  explicit Cloth(const items::Cloak& cloak);

  /// `air` is the wind less the wearer's velocity in m/s, `turn` the wearer's
  /// yaw rate in rad/s.
  void Update(const Torso& torso, Vector3 air, float turn, float seconds);

  /// Resets the springs, such as after a teleport.
  void Drop();

  /// By rows, kAcross to a row. Empty before the first update.
  const std::vector<Vector3>& points() const { return points_; }

 private:
  struct Spring {
    float at = 0.0f;
    float speed = 0.0f;
    /// rate in rad/s. A damping of 1 is critical.
    void Follow(float to, float rate, float damping, float seconds);
  };

  float length_;
  float width_;
  float stiffness_;
  Spring lift_;
  Spring trail_;
  Spring sway_;
  float phase_ = 0.0f;
  /// Meters that each point keeps from the limbs. Drops slowly, which holds the
  /// cloth at the end of an arm's swing.
  std::array<float, kPoints> room_{};
  std::vector<Vector3> points_;
};

/// A corner of an emblem's quads, four after another, on the cloth that is
/// drawn. It lies between `corner` and the next column and row.
struct Stitch {
  int corner = 0;
  float right = 0.0f;
  float below = 0.0f;
};

/// Shares of the cloth, from 0 to 1 across and down.
Vector2 PlaceOf(const Stitch& stitch, const items::Cloak& cloak);

/// The emblem on the back of a cloak, in pieces that follow the folds.
std::vector<Stitch> SewnOn(const items::Cloak& cloak);

class Cloaks {
 public:
  explicit Cloaks(const ItemTable& items);

  /// The backs of the mounts are by their riders.
  void Update(const std::vector<Figure>& figures, const Characters& characters,
              const std::map<uint64_t, Limb>& mounts, const Camera3D& camera,
              Vector3 wind, float seconds);

  void Draw(const Figure& figure, Color color, Instances& into) const;

 private:
  struct Worn {
    uint32_t item;
    Cloth cloth;
    std::shared_ptr<Mesh> mesh;
    Vector3 position;
    float yaw;
    float waited = 0.0f;
    float left = 0.0f;
  };

  std::map<uint32_t, items::Look> looks_;
  std::map<uint32_t, std::vector<Stitch>> emblems_;
  std::map<uint64_t, Worn> worn_;
  std::map<uint32_t, std::shared_ptr<Mesh>> pictures_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_CLOAKS_H_
