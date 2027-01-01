#ifndef NANOMMO_CLIENT_SCENERY_GRASS_H_
#define NANOMMO_CLIENT_SCENERY_GRASS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/render/graphics.h"
#include "client/render/program.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/borderland.h"
#include "client/scenery/breeze.h"
#include "client/scenery/brooks.h"
#include "client/scenery/ground_paint.h"
#include "client/scenery/meadow.h"
#include "client/scenery/tread.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The share of a tile's blades that are drawn that far away, from 0 to 1.
float GrassLeft(float metres, GrassDetail detail);

/// The grass of a land, whose blades the vertex shader places and bends.
class Grass {
 public:
  /// The land is a place in Lands(), and own its entry in the world file. On
  /// the way to a neighbor it turns into the grass of its grounds.
  Grass(ProgramPool& programs, const Terrain& terrain, const GroundPaint& paint,
        const world::Turf& turf, const world::Land& own, int land,
        std::span<const Brook> brooks = {}, const Borderland& borderland = {});
  ~Grass();

  Grass(const Grass&) = delete;
  Grass& operator=(const Grass&) = delete;

  /// For the light, the shadow map and the fog, by the names that world.frag
  /// gives them.
  const Program& program() const { return program_; }

  /// The feet press the grass within 16 m of the middle.
  void Update(float seconds, const Breeze& breeze, Vector2 middle,
              std::span<const Foot> feet);

  /// Vertical offset of the ground at x, z, for floating islands that move.
  void set_lift(std::function<float(float, float)> lift) {
    lift_ = std::move(lift);
  }

  /// Inside BeginMode3D.
  void Draw(const Camera3D& camera, const Matrix& view_projection,
            const Atmosphere& atmosphere, GrassDetail detail);

  const Meadow& meadow() const { return meadow_; }
  const Tread& tread() const { return trodden_; }

  /// Of the last Draw.
  int draws() const { return draws_; }
  int triangles() const { return triangles_; }

 private:
  /// The tiles that one draw call takes, as many blades in each.
  struct Batch {
    std::vector<Vector4> places;
    std::vector<float> lifts;
  };

  /// The two turfs that the blades of a draw are between.
  struct Turfs {
    std::array<Vector4, 2> sizes{};
    std::array<Vector3, 2> blades{};
    std::array<Vector3, 6> tips{};
    std::array<Vector3, 6> heads{};
    std::array<Vector3, 2> head{};
    /// As in grass.vert.
    Vector4 band{0.0f, 0.0f, 0.0f, 1.0f};
  };
  static Turfs Between(const world::Turf& north, const world::Turf& south);

  /// Sets turfs_ and between_.
  void Join(const world::Turf& turf, const Borderland& borderland);
  void Gather(const Camera3D& camera, const Matrix& view_projection,
              const Atmosphere& atmosphere, GrassDetail detail);
  void Flush(int shape, int blades, const Batch& batch);

  Meadow meadow_;
  std::function<float(float, float)> lift_;
  uint32_t seed_ = 0;
  /// The northwest one of the land.
  Vector2 corner_{};
  float tallest_ = 0.0f;
  /// Those of a joined tile, with those of its land first, and which of them
  /// each row of the meadow's tiles has.
  std::vector<Turfs> turfs_;
  std::vector<int> between_;
  Tread trodden_;
  Program program_;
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
  Breeze breeze_;
  /// By the index in turfs_, the blades' shape, and how many a tile has.
  std::map<std::tuple<int, int, int>, Batch> batches_;
  int draws_ = 0;
  int triangles_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_GRASS_H_
