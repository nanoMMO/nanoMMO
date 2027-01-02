#ifndef NANOMMO_CLIENT_RENDER_CUBE_BATCH_H_
#define NANOMMO_CLIENT_RENDER_CUBE_BATCH_H_

#include <array>
#include <functional>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/render/cube.h"
#include "client/render/instances.h"
#include "client/render/uniforms.h"

namespace nanommo {

/// The meshes of the cubes, and those that stand in the lands.
///
/// ```
///   Gather()          once a frame, with the cubes of the gates and the lands
///     |
///     |  plain        a group of Instances each
///     |  textured     a call each, with world.frag
///     v
///   Draw()            in the shadow, reflection and main passes
/// ```
class CubeBatch {
 public:
  /// Needs a window.
  CubeBatch();
  ~CubeBatch();

  CubeBatch(const CubeBatch&) = delete;
  CubeBatch& operator=(const CubeBatch&) = delete;

  /// world.frag, for the textured ones. It stays the caller's.
  void set_surface(const Uniforms& surface);

  /// Adds one that belongs to a figure.
  void Add(const Cube& cube, const Matrix& place, float dissolve,
           Instances& into) const;

  /// `seconds` is for those that drift. The cubes have to stay where they are
  /// until the next call.
  void Gather(std::span<const std::vector<Cube>* const> cubes, float seconds);

  /// Returns the number of cubes that `shown` let through, by their middle and
  /// their size.
  int Draw(Shader shader,
           const std::function<bool(Vector3 at, float reach)>& shown) const;

  /// Without instances, by a shader with the uniforms of world.frag.
  void DrawAlone(const Uniforms& surface, const Cube& cube,
                 float seconds) const;

 private:
  const Model& ModelOf(const Cube& cube) const;

  /// By Shape.
  std::array<Model, 9> models_;
  const Uniforms* surface_ = nullptr;
  Instances plain_;
  /// By the groups of plain_.
  std::vector<const Cube*> added_;
  std::vector<const Cube*> textured_;
  float seconds_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_CUBE_BATCH_H_
