#ifndef NANOMMO_CLIENT_SCENERY_GRASS_H_
#define NANOMMO_CLIENT_SCENERY_GRASS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/render/graphics.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/ground_paint.h"
#include "client/scenery/meadow.h"
#include "client/scenery/tread.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The share of a tile's blades that are drawn that far away, from 0 to 1.
float GrassLeft(float metres, GrassDetail detail);

/// What the clouds' balls leave of the sun at a place, from 0 to 1.
float CloudShade(std::span<const Vector4> clouds, Vector3 at,
                 const std::array<float, 3>& sun);

/// The grass of a land, whose blades the vertex shader places and bends.
class Grass {
 public:
  /// The land is a place in Lands(), and own its entry in the world file.
  Grass(const Terrain& terrain, const GroundPaint& paint,
        const world::Turf& turf, const world::Land& own, int land);
  ~Grass();

  Grass(const Grass&) = delete;
  Grass& operator=(const Grass&) = delete;

  /// For the light, the shadow map and the fog, by the names that world.frag
  /// gives them.
  Shader shader() const { return shader_; }

  /// The wind is in m/s, east and south, and the feet press the grass within
  /// 16 m of the middle.
  void Update(float seconds, Vector2 wind, Vector2 middle,
              std::span<const Foot> feet);

  /// Inside BeginMode3D, with the balls that Sky::Shadows gives.
  void Draw(const Camera3D& camera, const Matrix& view_projection,
            const Atmosphere& atmosphere, std::span<const Vector4> clouds,
            std::span<const PointLight> lights, GrassDetail detail);

  const Meadow& meadow() const { return meadow_; }
  const Tread& tread() const { return trodden_; }

  /// Of the last Draw.
  int draws() const { return draws_; }
  int triangles() const { return triangles_; }

 private:
  /// The tiles that one draw call takes, as many blades in each.
  struct Batch {
    std::vector<Vector4> places;
    std::vector<Vector4> shades;
  };

  void Gather(const Camera3D& camera, const Matrix& view_projection,
              const Atmosphere& atmosphere, std::span<const Vector4> clouds,
              std::span<const PointLight> lights, GrassDetail detail);
  void Flush(int shape, int blades, const Batch& batch);
  void Set(const char* name, const void* value, int type, int count = 1);

  Meadow meadow_;
  uint32_t seed_ = 0;
  float half_size_ = 0.0f;
  float tallest_ = 0.0f;
  /// The ground's heights at the tiles' corners.
  std::vector<float> corners_;
  Tread trodden_;
  Shader shader_{};
  std::map<std::string, int> places_;
  unsigned int vertices_ = 0;
  unsigned int corners_buffer_ = 0;
  unsigned int indices_ = 0;
  /// The blades of a tile, the land's ground, its meadow, noise and the tread.
  std::array<unsigned int, 5> textures_{};
  /// The tread is written to these in turn. A texture that the last frames
  /// drew with would hold the write until the GPU had finished those frames.
  std::array<unsigned int, 4> treads_{};
  std::size_t tread_ = 0;
  Vector2 middle_{};
  Vector2 way_{0.8f, 0.6f};
  float force_ = 0.0f;
  Vector2 drift_{};
  float clock_ = 0.0f;
  /// By the blades' shape, and then by how many a tile has.
  std::map<std::pair<int, int>, Batch> batches_;
  std::vector<float> shade_;
  int draws_ = 0;
  int triangles_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_GRASS_H_
