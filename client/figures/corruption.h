#ifndef NANOMMO_CLIENT_FIGURES_CORRUPTION_H_
#define NANOMMO_CLIENT_FIGURES_CORRUPTION_H_

#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/render/cells.h"
#include "client/render/instances.h"

namespace nanommo {

/// Side of a cell for a body of that height or length, in meters.
float PitchFor(float reach);

/// The look that cells_instanced.vert reads, with an offset in time as the
/// emission and the dissolve as `rimmed`, which keeps blending off.
Instances::Look CellLook(uint32_t figure, float dissolve);

/// What covers a part of a body, for MeshOf().
struct Infested {
  /// Blocks that stand out of the skin.
  std::vector<Cuboid> cells;
  /// Three corners per triangle.
  std::vector<CellCorner> skin;
};

/// Covers a part of a body in the bind pose, from one place on one side. The
/// seed picks the head, a shoulder or a leg. The grid is the same in all
/// directions. Reads the mesh on the CPU, with `pitch` in mesh units.
///
/// ```
///   samples of --> region round one --> triangles cut along the grid, those in
///   the surface    point                the cells just over the surface,
///                                       with blocks on some of the squares
/// ```
Infested Infest(const Mesh& mesh, float pitch, uint32_t seed);

/// A mesh on the CPU, placed. The scale can differ per axis.
struct RigidPart {
  const Mesh* mesh = nullptr;
  Matrix transform{};
};

/// Cells on a body of rigid parts, such as a spider. They keep to the parts as
/// these were when the cells were built.
class PartCells {
 public:
  PartCells(std::span<const RigidPart> parts, Vector3 at, float reach,
            uint32_t seed);
  ~PartCells();

  PartCells(const PartCells&) = delete;
  PartCells& operator=(const PartCells&) = delete;

  /// As many parts as before, in the same order.
  void Add(std::span<const RigidPart> parts, const Instances::Look& look,
           Instances& into);

 private:
  Mesh mesh_{};
  std::vector<Matrix> inverse_;
  std::vector<Matrix> moved_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_CORRUPTION_H_
