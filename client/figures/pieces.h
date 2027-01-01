#ifndef NANOMMO_CLIENT_FIGURES_PIECES_H_
#define NANOMMO_CLIENT_FIGURES_PIECES_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/figures/vertex_stream.h"
#include "client/render/program.h"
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
  /// From 0 to 1, how much of what's behind it shows through.
  float clear = 0.0f;
};

/// Low-poly bits of the skills, gathered through a frame and drawn in one call.
class Pieces {
 public:
  enum class Shape : uint8_t {
    kGem,
    /// A broken spike of ice from y = 0 to 1, a unit across, with splinters
    /// off its foot, and a thin one without them.
    kCrystal,
    kIcicle,
    /// A sliver of ice from y = 0 to 1, pointed at both ends.
    kShard,
    /// These lie in the plane of x and z, along z, folded down the middle.
    kPetal,
    kLeaf,
    kFeather,
    /// A star with six points, and a snowflake with branches on its arms.
    kStar,
    kFlake,
    kFoil,
    kSplinter,
    kStone,
    kPuff,
  };

  using How = Finish;

  Pieces();

  /// By the names that world.frag gives the light and the fog.
  const Program& program() const { return program_; }

  void Clear() {
    corners_.clear();
    clear_.clear();
    panes_.clear();
  }

  /// The first color is at y = 0 or at the root, and the second at the tip.
  void Add(Shape shape, const Matrix& place, Color root, Color tip,
           const How& how = {});
  void Add(Vector3 a, Vector3 b, Vector3 c, Color color, const How& how = {});
  void Add(const std::array<Vector3, 3>& corners,
           const std::array<Color, 3>& colors, const How& how = {});
  /// With a finish at each corner, for a face that crumbles from one side. A
  /// clear one has a ridge between the corners whose colors have no alpha.
  void Add(const std::array<Vector3, 3>& corners,
           const std::array<Color, 3>& colors, const std::array<How, 3>& hows);

  int triangles() const {
    return static_cast<int>(corners_.size() + clear_.size()) / 3;
  }

  /// Once a frame, before the first Draw. Sorts the clear ones from the eye.
  void Send(Vector3 eye);
  /// As often as there are passes. `blended` shows what's behind the clear
  /// ones, and is for the frame alone.
  void Draw(bool blended) const;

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
    /// From 0 on a sharp ridge to 1 at the corner across from it. Clear pieces
    /// draw a bright line along their ridges.
    float off_ridge = 1.0f;
  };

  /// Corners of a clear piece in `clear_`.
  struct Pane {
    Vector3 at;
    std::size_t first = 0;
    std::size_t count = 0;
  };

  void DrawStream(const VertexStream& stream) const;

  static std::vector<Corner> Corners(std::span<const Face> faces, bool upright);
  /// Spikes of ice, each of which is a stack of rings that ends in a point.
  struct Ring;
  struct Spike;
  static std::vector<Corner> Ice(std::span<const Spike> spikes);
  static std::vector<VertexStream::Attribute> Attributes();
  static std::array<uint8_t, 4> Bytes(const How& how);

  Program program_;
  std::vector<std::vector<Corner>> shapes_;
  std::vector<Vertex> corners_;
  std::vector<Vertex> clear_;
  std::vector<Pane> panes_;
  VertexStream stream_;
  VertexStream clear_stream_;
};

/// `along` is where the piece's z goes and `up` about where its y goes.
Matrix Laid(Vector3 at, Vector3 along, Vector3 up, Vector3 size);

/// Turned any way, by three numbers from 0 to 1.
Matrix Tumbled(Vector3 at, Vector3 dice, float turned, Vector3 size);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_PIECES_H_
