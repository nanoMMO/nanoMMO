#ifndef NANOMMO_CLIENT_FIGURES_FORCE_FIELDS_H_
#define NANOMMO_CLIENT_FIGURES_FORCE_FIELDS_H_

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/uniforms.h"
#include "client/scenery/atmosphere.h"

namespace nanommo {

/// Draws the barriers of Campus Martius (server/world/barriers.h) as walls of
/// light on a hexagon, open at the top. A wall is a mesh of tiles, moved in its
/// vertex shader, and one draw call.
///
/// ```
///   \__/  \__/      health   the share of tiles that are lit
///   /  \__/  \      hit      a ring of light from where it landed, kRings s
///   \__/  \__/      broken   the tiles fly outward and go out, kBursts s
///   /  \__/  \      raised   from the foot up, kRises s
/// ```
class ForceFields {
 public:
  /// Along one of the six sides.
  static constexpr int kTiles = 7;
  /// Seconds.
  static constexpr float kRises = 1.2f;
  static constexpr float kBursts = 1.6f;
  static constexpr float kRings = 0.9f;

  /// Corners of the tiles of a hexagon that is `side` meters from its middle to
  /// its sides, around the middle of its foot. Tiles at a corner of the hexagon
  /// are folded round it.
  struct Wall {
    std::vector<Vector3> at;
    std::vector<Vector3> normals;
    /// Within the tile. Its edge is at Hexagon::Out(y, x) = 1.
    std::vector<Vector2> within;
    /// The middle of the tile, with a number from 0 to 1 that it goes dark at.
    std::vector<Vector4> tiles;
    std::vector<uint16_t> indices;
  };
  static Wall Lay(float side, float height);

  ForceFields();
  ~ForceFields();

  ForceFields(const ForceFields&) = delete;
  ForceFields& operator=(const ForceFields&) = delete;

  void Update(const std::vector<Figure>& figures, float seconds);

  /// Sends a ring over the barrier with this id from the place on it that is
  /// the closest to `from`.
  void Strike(uint32_t id, Vector3 from);

  /// Blended, inside BeginMode3D. Returns the draw calls and the triangles.
  std::pair<int, int> Draw(
      const Camera3D& camera, const Atmosphere& atmosphere,
      const std::function<bool(const BoundingBox&)>& in_view) const;

  void Lights(std::vector<PointLight>& lights) const;

  Shader shader() const { return shader_; }

 private:
  struct Ring {
    Vector3 at{};
    float age = 60.0f;
  };

  struct Field {
    Vector3 middle{};
    float side = 0.0f;
    float height = 0.0f;
    Color color = WHITE;
    /// Of its health, which `lit` follows.
    float share = 0.0f;
    float lit = 0.0f;
    bool stands = false;
    /// Seconds since it rose or broke.
    float since = 60.0f;
    std::array<Ring, 4> rings;
    int next_ring = 0;
    bool seen = false;

    bool Shown() const { return stands || since < kBursts; }
  };

  const Mesh& MeshOf(const Field& field) const;

  Shader shader_;
  Uniforms uniforms_{shader_};
  Material material_{};
  /// By monster id.
  std::map<uint32_t, Field> fields_;
  /// By side and height. Made on first sight.
  mutable std::map<std::pair<float, float>, Mesh> meshes_;
  float clock_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_FORCE_FIELDS_H_
