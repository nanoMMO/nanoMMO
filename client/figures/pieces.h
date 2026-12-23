#ifndef NANOMMO_CLIENT_FIGURES_PIECES_H_
#define NANOMMO_CLIENT_FIGURES_PIECES_H_

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/figures/vertex_stream.h"
#include "client/render/triangles.h"

namespace nanommo {

/// How a piece takes the light.
struct Finish {
  /// From 0 to 1, how much of its color is light it gives off.
  float glow = 0.0f;
  /// From 0 to 1, how much its edges and faces shine, as ice does.
  float gloss = 0.0f;
  /// From 1 to 0 as it crumbles away.
  float left = 1.0f;
};

/// Low-poly bits of the skills, gathered through a frame and drawn in one call.
class Pieces {
 public:
  enum class Shape : uint8_t {
    kGem,
    /// A blade of ice from y = 0 to 1, a unit across.
    kCrystal,
    /// These lie in the plane of x and z, along z, folded down the middle.
    kPetal,
    kLeaf,
    kFeather,
    kFlake,
    kFoil,
    kSplinter,
    kStone,
    kPuff,
  };

  using How = Finish;

  Pieces();
  ~Pieces();

  Pieces(const Pieces&) = delete;
  Pieces& operator=(const Pieces&) = delete;

  /// By the names that world.frag gives the light and the fog.
  Shader shader() const { return shader_; }

  void Clear() { corners_.clear(); }

  /// The first color is at y = 0 or at the root, and the second at the tip.
  void Add(Shape shape, const Matrix& place, Color root, Color tip,
           const How& how = {});
  void Add(Vector3 a, Vector3 b, Vector3 c, Color color, const How& how = {});
  void Add(const std::array<Vector3, 3>& corners,
           const std::array<Color, 3>& colors, const How& how = {});

  int triangles() const { return static_cast<int>(corners_.size()) / 3; }

  /// Once a frame, before the first Draw.
  void Send();
  /// As often as there are passes.
  void Draw() const;

 private:
  struct Vertex {
    Vector3 at;
    Vector3 normal;
    Color color;
    std::array<uint8_t, 4> how;
  };

  struct Corner {
    Vector3 at;
    Vector3 normal;
    /// From 0 at the root to 1 at the tip.
    float along = 0.0f;
  };

  static std::vector<Corner> Corners(std::span<const Face> faces, bool upright);
  static std::array<uint8_t, 4> Bytes(const How& how);

  Shader shader_;
  int mvp_ = -1;
  std::vector<std::vector<Corner>> shapes_;
  std::vector<Vertex> corners_;
  VertexStream stream_;
};

/// `along` is where the piece's z goes and `up` about where its y goes.
Matrix Laid(Vector3 at, Vector3 along, Vector3 up, Vector3 size);

/// Turned any way, by three numbers from 0 to 1.
Matrix Tumbled(Vector3 at, Vector3 dice, float turned, Vector3 size);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_PIECES_H_
