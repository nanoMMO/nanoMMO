#ifndef NANOMMO_CLIENT_FIGURES_HELD_PASS_H_
#define NANOMMO_CLIENT_FIGURES_HELD_PASS_H_

#include <raylib.h>

#include "client/render/mesh_pass.h"
#include "client/render/uniforms.h"

namespace nanommo {

/// Draws meshes with world.vert and world.frag, shaded as held items are, which
/// keeps more of their color in a print.
class HeldPass {
 public:
  using Work = MeshPass::Work;

  /// The shader, for all passes with it.
  struct Program {
    explicit Program(Shader shader) : shader(shader), uniforms(shader) {}

    Shader shader;
    Uniforms uniforms;
  };

  explicit HeldPass(const Program& program);
  ~HeldPass();

  HeldPass(const HeldPass&) = delete;
  HeldPass& operator=(const HeldPass&) = delete;

  /// Of the meshes after it.
  void Place(const Matrix& at) { meshes_.Place(at); }
  void Light(float emission) const;

  void Draw(const Mesh& mesh) { meshes_.Draw(mesh, program_.shader); }

  const Work& work() const { return meshes_.work(); }

 private:
  const Program& program_;
  MeshPass meshes_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_HELD_PASS_H_
