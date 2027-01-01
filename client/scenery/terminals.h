#ifndef NANOMMO_CLIENT_SCENERY_TERMINALS_H_
#define NANOMMO_CLIENT_SCENERY_TERMINALS_H_

#include <functional>
#include <optional>
#include <vector>

#include <raylib.h>

#include "client/render/mesh_pass.h"
#include "client/render/triangles.h"
#include "client/render/uniforms.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Casing, cracked pane, cables and growth of a terminal, in world space.
std::vector<Face> BuildTerminal(const Terrain& terrain,
                                const world::Terminal& terminal);

/// The pane from its middle. `right` and `up` are unit vectors.
struct Pane {
  Vector3 middle{};
  Vector3 right{};
  Vector3 up{};
  Vector3 out{};
  float wide = 0.0f;
  float high = 0.0f;
};

Pane PaneOf(const Terrain& terrain, const world::Terminal& terminal);

/// Index of the terminal under the pointer, within kTalkReach of `you`.
std::optional<int> PickTerminal(const Terrain& terrain, const world::Land& land,
                                const Ray& ray, Vector3 you);

/// Index of a terminal within kTalkReach of `you`.
std::optional<int> TerminalNear(const world::Land& land, Vector3 you);

/// Which cell of a dark pane is lit at `clock` seconds, or nullopt. One cell
/// for 0.7 s, once in 170 s.
std::optional<int> LitCell(const world::Terminal& terminal, double clock);

/// Light in a land's panes. A draw call per pane with light in it.
class Panes {
 public:
  Panes() = default;
  Panes(const Terrain& terrain, const world::Land& land);
  ~Panes();
  Panes(const Panes&) = delete;
  Panes& operator=(const Panes&) = delete;

  /// Lights a share of the pane's cells, faintly. 0 turns them off.
  void Light(int terminal, float share);

  /// For cells.vert.
  MeshPass::Work Draw(
      const Uniforms& cells, double clock,
      const std::function<bool(const BoundingBox&)>& shown) const;

 private:
  std::vector<world::Terminal> terminals_;
  std::vector<Pane> panes_;
  /// All the cells of a pane, per terminal.
  std::vector<Mesh> cells_;
  Mesh cell_{};
  int lit_ = 0;
  float share_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_TERMINALS_H_
