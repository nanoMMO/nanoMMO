#include "client/render/mesh_pass.h"

#include <raymath.h>
#include <rlgl.h>

#include "client/render/render_frame.h"

namespace nanommo {

MeshPass::MeshPass() : at_(MatrixIdentity()) { rlDrawRenderBatchActive(); }

MeshPass::~MeshPass() {
  Unbind();
  rlDisableVertexArray();
  rlDisableShader();
  ResetExtras();
}

void MeshPass::Place(const Matrix& at) {
  at_ = at;
  if (bound_.shader.id != 0) {
    rlEnableShader(bound_.shader.id);
    SendPlace();
  }
}

void MeshPass::Draw(const Mesh& mesh, const Material& material) {
  const Run whole = {0, mesh.triangleCount};
  Draw(mesh, material, {&whole, 1});
}

void MeshPass::Draw(const Mesh& mesh, const Material& material,
                    std::span<const Run> runs) {
  DrawRuns(mesh, SurfaceOf(material), runs);
}

void MeshPass::Draw(const Mesh& mesh, const Shader& shader) {
  const Run whole = {0, mesh.triangleCount};
  Draw(mesh, shader, {.id = rlGetTextureIdDefault()}, {&whole, 1});
}

void MeshPass::Draw(const Mesh& mesh, const Shader& shader,
                    const Texture2D& texture, std::span<const Run> runs) {
  DrawRuns(mesh, {.shader = shader, .textures = {texture.id}}, runs);
}

MeshPass::Surface MeshPass::SurfaceOf(const Material& material) {
  Surface surface{.shader = material.shader,
                  .tint = material.maps[MATERIAL_MAP_DIFFUSE].color};
  for (std::size_t k = 0; k < surface.textures.size(); ++k) {
    surface.textures[k] = material.maps[k].texture.id;
  }
  return surface;
}

void MeshPass::Use(const Surface& surface) {
  const bool same_shader = surface.shader.id == bound_.shader.id;
  if (same_shader && ColorIsEqual(surface.tint, bound_.tint) &&
      surface.textures == bound_.textures) {
    return;
  }
  Unbind();
  bound_ = surface;
  rlEnableShader(surface.shader.id);
  const Vector4 tint = ColorNormalize(surface.tint);
  rlSetUniform(surface.shader.locs[SHADER_LOC_COLOR_DIFFUSE], &tint,
               SHADER_UNIFORM_VEC4, 1);
  for (std::size_t k = 0; k < surface.textures.size(); ++k) {
    if (surface.textures[k] != 0) {
      const int slot = static_cast<int>(k);
      rlActiveTextureSlot(slot);
      rlEnableTexture(surface.textures[k]);
      rlSetUniform(surface.shader.locs[SHADER_LOC_MAP_DIFFUSE + slot], &slot,
                   SHADER_UNIFORM_INT, 1);
    }
  }
  if (!same_shader) {
    SendPlace();
  }
}

void MeshPass::SendPlace() const {
  const auto send = [this](int location, const Matrix& matrix) {
    const int place = bound_.shader.locs[location];
    if (place >= 0) {
      rlSetUniformMatrix(place, matrix);
    }
  };
  const Matrix model = MatrixMultiply(at_, rlGetMatrixTransform());
  const Matrix view = rlGetMatrixModelview();
  const Matrix projection = rlGetMatrixProjection();
  send(SHADER_LOC_MATRIX_VIEW, view);
  send(SHADER_LOC_MATRIX_PROJECTION, projection);
  send(SHADER_LOC_MATRIX_MODEL, model);
  send(SHADER_LOC_MATRIX_NORMAL, MatrixTranspose(MatrixInvert(model)));
  send(SHADER_LOC_MATRIX_MVP,
       MatrixMultiply(MatrixMultiply(model, view), projection));
}

void MeshPass::Unbind() const {
  for (std::size_t k = 0; k < bound_.textures.size(); ++k) {
    if (bound_.textures[k] != 0) {
      rlActiveTextureSlot(static_cast<int>(k));
      rlDisableTexture();
    }
  }
  rlActiveTextureSlot(0);
}

void MeshPass::Take(const Mesh& mesh) {
  // SetShaderValue() binds the shader that it sets.
  rlEnableShader(bound_.shader.id);
  rlEnableVertexArray(mesh.vaoId);
  const bool has_extras =
      mesh.vboId[RL_DEFAULT_SHADER_ATTRIB_LOCATION_TANGENT] != 0;
  if (!has_extras && extras_stale_) {
    ResetExtras();
  }
  extras_stale_ = has_extras;
}

void MeshPass::DrawRuns(const Mesh& mesh, const Surface& surface,
                        std::span<const Run> runs) {
  if (runs.empty()) {
    return;
  }
  Use(surface);
  Take(mesh);
  for (const Run& run : runs) {
    DrawRun(mesh, run);
  }
}

void MeshPass::DrawRun(const Mesh& mesh, Run run) {
  const auto [first, count] = run;
  if (mesh.indices != nullptr) {
    rlDrawVertexArrayElements(3 * first, 3 * count, nullptr);
  } else {
    rlDrawVertexArray(3 * first, 3 * count);
  }
  ++work_.draws;
  work_.triangles += count;
}

}  // namespace nanommo
