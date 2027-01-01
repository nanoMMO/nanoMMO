#ifndef NANOMMO_CLIENT_SCENERY_FOLIAGE_H_
#define NANOMMO_CLIENT_SCENERY_FOLIAGE_H_

#include <array>
#include <cstddef>
#include <functional>
#include <span>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/render/graphics.h"
#include "client/render/parting.h"
#include "client/render/program.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/breeze.h"
#include "client/scenery/leafage.h"

namespace nanommo {

/// The share of a clump's leaves that are drawn that far away, from 0 to 1.
float LeavesLeft(float metres, LeafDetail detail);

/// How far away the last leaves are drawn, in meters.
float LeavesReach(LeafDetail detail);

/// The leaves of a land's trees, which the vertex shader places over the clumps
/// of their crowns.
///
/// ```
///   LeafClump           64 bytes, an instance
///      |
///   Gather()            clumps in view, sorted by how many leaves they show
///      |
///   foliage.vert        leaf k of a clump, from a pattern that all share
///
///      .  ' .           The first leaves of the pattern are spread as evenly
///    '  .  '  .         as all of them. A clump far away shows fewer, which
///     . '  .  '         are larger and cover as much of it.
/// ```
///
/// The faces of the crown stay under the leaves. They carry the look where the
/// leaves end, and hide the leaves on the far side.
class Foliage {
 public:
  /// Leaves of a clump at the most.
  static constexpr int kLeaves = 1024;

  Foliage(ProgramPool& programs, std::span<const Leafage> trees);
  ~Foliage();

  Foliage(const Foliage&) = delete;
  Foliage& operator=(const Foliage&) = delete;

  /// For the light and the fog, as Grass::shader(), and for Parting.
  const Program& program() const { return program_; }

  void set_breeze(const Breeze& breeze) { breeze_ = breeze; }

  /// As Grass::set_lift().
  void set_lift(std::function<float(float, float)> lift) {
    lift_ = std::move(lift);
  }

  /// Inside BeginMode3D. Leaves give way to the camera as `parting` has it, and
  /// close to the lens alone without one.
  void Draw(const Camera3D& camera, const Matrix& view_projection,
            const Atmosphere& atmosphere, const Parting* parting,
            LeafDetail detail);

  /// Of the last Draw.
  int draws() const { return draws_; }
  int triangles() const { return triangles_; }

 private:
  static constexpr int kBuffers = 3;
  /// By how many leaves a clump shows, each step 1 / sqrt(2) of the one before.
  static constexpr std::size_t kSteps = 12;

  /// Attributes of foliage.vert.
  struct Instance {
    /// And the turn.
    Vector4 middle;
    /// Half axes along x, up, along z and down. Of a fir's tier, its radius,
    /// its height, its boughs and -1.
    Vector4 reach;
    /// The crown's middle, and the clump's color in one number.
    Vector4 crown;
    /// Length of a leaf, dice, how many leaves, and the length up close.
    Vector4 leaf;
  };

  /// Where foliage.vert has a member of Instance, as its layout says. Asking
  /// the driver would wait for all shaders that it compiles.
  struct Attribute {
    int at = 0;
    std::size_t offset = 0;
  };
  static constexpr std::array<Attribute, 4> kAttributes = {
      {{.at = 10, .offset = offsetof(Instance, middle)},
       {.at = 11, .offset = offsetof(Instance, reach)},
       {.at = 12, .offset = offsetof(Instance, crown)},
       {.at = 13, .offset = offsetof(Instance, leaf)}}};

  using Pile = std::vector<Instance>;

  struct Tree {
    BoundingBox box{};
    int first = 0;
    int count = 0;
  };

  void Gather(const Camera3D& camera, const Matrix& view_projection,
              const Atmosphere& atmosphere, LeafDetail detail);

  std::vector<Tree> trees_;
  /// Of the trees in their order, with all of their leaves.
  std::vector<Instance> clumps_;
  std::function<float(float, float)> lift_;
  Program program_;
  unsigned int vertices_ = 0;
  unsigned int pattern_ = 0;
  unsigned int indices_ = 0;
  /// In turns, since the GPU may still draw from the last frame's.
  std::array<unsigned int, kBuffers> buffers_{};
  std::size_t turn_ = 0;
  /// The steps from afar, and then those up close.
  std::array<Pile, 2 * kSteps> shown_;
  std::vector<Instance> upload_;
  Breeze breeze_;
  int draws_ = 0;
  int triangles_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FOLIAGE_H_
