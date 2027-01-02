#ifndef NANOMMO_CLIENT_SCENERY_KNOTS_H_
#define NANOMMO_CLIENT_SCENERY_KNOTS_H_

#include <functional>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/render/program.h"
#include "client/scenery/atmosphere.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Knot of strands above a gate, in the color of the land it leads to. Towers
/// have smaller ones, see TowerMagic.
struct Knot {
  /// Index of the land into Lands().
  int to = 0;
  Vector3 at{};
  float size = 1.0f;
  /// From 0 for a dark core with cracks of light to 1 for a bright one.
  float hot = 0.0f;
  /// Radians. Turns with the pillars.
  float yaw = 0.0f;
  /// Meters from `at` to where the bolts end, on each side, at a size of 1. A
  /// crystal over a pillar, or the paving of a crossing.
  Vector3 struck{};
  Color color = WHITE;
  Color shade = BLACK;
  Color sparks = WHITE;
  /// [0, 1], from the distance of the player.
  float anger = 0.0f;
  /// Seconds, faster with anger. `shown` follows it at the set rate.
  float phase = 0.0f;
  float shown = 0.0f;
  /// Asleep if not, small and calm.
  bool opens = true;
  /// Whether it shrinks between the camera and the player.
  bool gives_way = true;
  /// Seconds since it took a player in, and where from.
  std::optional<float> swallowed;
  Vector3 from{};
};

/// The knots of a land's gates. One mesh, moved in the vertex shader, and one
/// draw call for each knot in view.
class Knots {
 public:
  /// Meters. Radius for picking and culling. Whips and bolts reach past it.
  static constexpr float kRadius = 1.5f;
  static constexpr float kReach = 4.6f;

  /// Meters from the player at which a knot can be picked.
  static constexpr float kPicked = 14.0f;

  /// Seconds that a knot takes to swallow a figure.
  static constexpr float kSwallow = 0.6f;

  Knots();
  ~Knots();

  Knots(const Knots&) = delete;
  Knots& operator=(const Knots&) = delete;

  /// Adds the knots of a land's gates.
  void Hang(const Terrain& terrain, int land);
  void Clear() { knots_.clear(); }

  /// Puts the knots of the gates to sleep that these flags don't open.
  void Open(int land, const std::set<std::string>& flags);

  void Update(float seconds, Vector3 player);

  /// Starts the closest knot within `near` meters on a figure at `from`.
  /// Returns it, or nullptr.
  const Knot* Swallow(Vector3 from, float near);

  /// How far a figure is in the knot, [0, 1], `seconds` after Swallow().
  static float Drawn(float seconds);
  /// Position of a swallowed figure.
  static Vector3 Path(Vector3 knot, Vector3 from, float drawn);

  /// Share of full size, [0, 1], at which a knot leaves the lens free, and the
  /// player at the camera's target as far as it `yields`, [0, 1].
  static float Fits(const Knot& knot, const Camera3D& camera, float yields);

  /// Opaque, inside BeginMode3D. Returns the number of draw calls. If it
  /// `follows` the player at the camera's target, knots shrink in front of
  /// them.
  int Draw(const Camera3D& camera, const Atmosphere& atmosphere, bool follows,
           const std::function<bool(const BoundingBox&)>& in_view) const;

  /// As above, for knots that aren't a gate's.
  int Draw(std::span<const Knot> knots, const Camera3D& camera,
           const Atmosphere& atmosphere, bool follows,
           const std::function<bool(const BoundingBox&)>& in_view) const;

  /// Flickering, brighter at night.
  std::vector<PointLight> Lights(float lamplight) const;
  static PointLight LightOf(const Knot& knot, float lamplight);

  const std::vector<Knot>& all() const { return knots_; }

  const Program& program() const { return program_; }
  int triangles() const { return mesh_.triangleCount; }

 private:
  Program program_;
  Mesh mesh_{};
  Material material_{};
  std::vector<Knot> knots_;
  float held_ = 0.0f;
};

/// The closest knot under the pointer and within kPicked of `you`, or nullptr.
/// Leaves out those between the camera and `you`.
const Knot* PickKnot(const std::vector<Knot>& knots, const Ray& ray,
                     Vector3 you);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_KNOTS_H_
