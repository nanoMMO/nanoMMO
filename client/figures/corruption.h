#ifndef NANOMMO_CLIENT_FIGURES_CORRUPTION_H_
#define NANOMMO_CLIENT_FIGURES_CORRUPTION_H_

#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/render/cells.h"

namespace nanommo {

/// Grid pitch for a body of that height or length, in meters.
float PitchFor(float reach);

/// Offset of a figure's cells in time, for cells.glsl.
inline float CellPhase(uint32_t figure) {
  return static_cast<float>(figure % 97) / 97.0f;
}

/// Cells over a part of a body in the bind pose, from one place on one side.
/// The seed picks the head, a shoulder or a leg. The grid is the same in all
/// directions, and a cell belongs to one bone. Reads the mesh on the CPU, with
/// `pitch` in its units.
///
/// ```
///   samples of --> region round one --> cells of 4, 2 and 1 pitches, the
///   the surface    point                largest first, or bands on a limb
///                  (strength 1 to 0)    strength near 0: few, cut or bare
/// ```
std::vector<Cuboid> Infest(const Mesh& mesh, float pitch, uint32_t seed);

/// A mesh on the CPU, placed. Its scale can differ per axis.
struct RigidPart {
  const Mesh* mesh = nullptr;
  Matrix transform{};
  Color color = WHITE;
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
  void Draw(Shader shader, std::span<const RigidPart> parts, float dissolve,
            float phase, Color color);

 private:
  Mesh mesh_{};
  std::vector<Matrix> inverse_;
  std::vector<Matrix> moved_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_CORRUPTION_H_
