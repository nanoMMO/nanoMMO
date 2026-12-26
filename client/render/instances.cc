#include "client/render/instances.h"

#include <algorithm>
#include <functional>
#include <span>
#include <tuple>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

namespace nanommo {

Instances::~Instances() {
  for (const Texture& texture : textures_) {
    if (texture.id != 0) {
      rlUnloadTexture(texture.id);
    }
  }
}

void Instances::Clear() {
  records_.clear();
  texels_.clear();
  group_ = -1;
}

void Instances::Append(const Mesh& mesh, bool skinned, const Look& look) {
  records_.push_back(
      {.shape = {.array = mesh.vaoId,
                 .corners = mesh.indices != nullptr ? 3 * mesh.triangleCount
                                                    : mesh.vertexCount,
                 .triangles = mesh.triangleCount,
                 .indexed = mesh.indices != nullptr,
                 .skinned = mesh.boneIndices != nullptr,
                 .colored = mesh.colors != nullptr,
                 .tangents = mesh.tangents != nullptr,
                 .rounded = mesh.texcoords2 != nullptr},
       .group = std::max(group_, 0),
       .blended = look.dissolve > 0.0f,
       .first = static_cast<int>(texels_.size())});
  texels_.push_back(ColorNormalize(look.color));
  // Below 0 for a figure, whose places on the mesh the art styles don't use.
  texels_.push_back({look.emission, look.dissolve, look.rimmed,
                     skinned ? -1.0f : look.stone});
  texels_.push_back({look.wet, look.waterline, look.charred, look.matte});
  texels_.push_back({look.water.x, look.water.y, look.water.z, 0.0f});
}

void Instances::Append(const Matrix& matrix) {
  texels_.push_back({matrix.m0, matrix.m4, matrix.m8, matrix.m12});
  texels_.push_back({matrix.m1, matrix.m5, matrix.m9, matrix.m13 - lowered_});
  texels_.push_back({matrix.m2, matrix.m6, matrix.m10, matrix.m14});
}

void Instances::Add(const Mesh& mesh, std::span<const Matrix> bones,
                    const Matrix& place, const Look& look) {
  Append(mesh, true, look);
  for (const Matrix& bone : bones) {
    Append(MatrixMultiply(bone, place));
  }
  records_.back().size =
      static_cast<int>(texels_.size()) - records_.back().first;
}

void Instances::Add(const Mesh& mesh, const Matrix& place, const Look& look) {
  Append(mesh, false, look);
  Append(place);
  records_.back().size =
      static_cast<int>(texels_.size()) - records_.back().first;
}

void Instances::Send(Order order) {
  order_ = order;
  if (records_.empty()) {
    return;
  }
  if (order == Order::kByMesh) {
    std::ranges::stable_sort(records_, {}, [](const Record& record) {
      return std::tuple(record.blended, record.shape.array, record.size);
    });
  }
  const int rows = (static_cast<int>(texels_.size()) + kWide - 1) / kWide;
  sorted_.resize(static_cast<std::size_t>(rows) * kWide);
  auto to = sorted_.begin();
  for (Record& record : records_) {
    const auto from = std::span(texels_).subspan(record.first, record.size);
    record.first = static_cast<int>(to - sorted_.begin());
    to = std::ranges::copy(from, to).out;
  }
  sent_ = (sent_ + 1) % kTextures;
  Texture& texture = textures_[sent_];
  constexpr int kFormat = RL_PIXELFORMAT_UNCOMPRESSED_R32G32B32A32;
  if (texture.rows < rows) {
    if (texture.id != 0) {
      rlUnloadTexture(texture.id);
    }
    texture.rows = rows + rows / 2;
    texture.id = rlLoadTexture(nullptr, kWide, texture.rows, kFormat, 1);
  }
  rlUpdateTexture(texture.id, 0, 0, kWide, rows, kFormat, sorted_.data());
  rlDisableTexture();
}

// Constant values for the attributes that a mesh lacks. They're undefined after
// a draw with the array enabled.
void Instances::SetDefaults(const Shape& shape) {
  const auto set = [](int location, const Vector4& value) {
    rlSetVertexAttributeDefault(location, &value, RL_SHADER_ATTRIB_VEC4, 4);
  };
  if (!shape.skinned) {
    set(RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEINDICES, {});
    set(RL_DEFAULT_SHADER_ATTRIB_LOCATION_BONEWEIGHTS, {.x = 1.0f});
  }
  if (!shape.colored) {
    set(RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR, Vector4One());
  }
  if (!shape.tangents) {
    set(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TANGENT, {});
  }
  if (!shape.rounded) {
    set(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD2, {});
  }
}

Instances::Drawn Instances::Draw(Shader shader,
                                 const std::function<bool(int group)>& shown,
                                 Blending mode) const {
  Drawn drawn;
  if (records_.empty()) {
    return drawn;
  }
  std::vector<char> seen(static_cast<std::size_t>(std::max(group_, 0)) + 1, 1);
  if (shown) {
    for (int group = 0; group <= group_; ++group) {
      seen[group] = shown(group) ? 1 : 0;
    }
  }
  rlDrawRenderBatchActive();
  // Writes the alpha of what has dissolved, which takes no line in finish.glsl.
  // Setting the mode unbinds the shader.
  const bool marks = order_ == Order::kByMesh && mode == Blending::kOwn;
  if (marks) {
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE,
                              RL_ZERO, RL_FUNC_ADD, RL_FUNC_ADD);
    rlSetBlendMode(RL_BLEND_CUSTOM_SEPARATE);
  }
  rlEnableShader(shader.id);
  rlSetUniformMatrix(rlGetLocationUniform(shader.id, "mvp"),
                     MatrixMultiply(MatrixMultiply(rlGetMatrixTransform(),
                                                   rlGetMatrixModelview()),
                                    rlGetMatrixProjection()));
  constexpr int kUnit = kSlot;
  rlSetUniform(rlGetLocationUniform(shader.id, "instanceMap"), &kUnit,
               RL_SHADER_UNIFORM_INT, 1);
  const int instances = rlGetLocationUniform(shader.id, "instances");
  rlActiveTextureSlot(0);
  rlEnableTexture(rlGetTextureIdDefault());
  rlActiveTextureSlot(kSlot);
  rlEnableTexture(textures_[sent_].id);
  unsigned int bound = 0;
  bool blending = true;
  for (std::size_t from = 0; from < records_.size();) {
    const Record& first = records_[from];
    if (seen[first.group] == 0) {
      ++from;
      continue;
    }
    std::size_t to = from + 1;
    while (to < records_.size() && seen[records_[to].group] != 0 &&
           records_[to].shape.array == first.shape.array &&
           records_[to].size == first.size &&
           records_[to].blended == first.blended) {
      ++to;
    }
    if (blending && !first.blended && marks) {
      rlDisableColorBlend();
      blending = false;
    } else if (!blending && first.blended) {
      rlEnableColorBlend();
      blending = true;
    }
    if (first.shape.array != bound) {
      bound = first.shape.array;
      rlEnableVertexArray(bound);
      SetDefaults(first.shape);
    }
    const std::array<int, 2> range = {first.first, first.size};
    rlSetUniform(instances, range.data(), RL_SHADER_UNIFORM_IVEC2, 1);
    const int count = static_cast<int>(to - from);
    if (first.shape.indexed) {
      rlDrawVertexArrayElementsInstanced(0, first.shape.corners, nullptr,
                                         count);
    } else {
      rlDrawVertexArrayInstanced(0, first.shape.corners, count);
    }
    ++drawn.calls;
    drawn.triangles += count * first.shape.triangles;
    from = to;
  }
  if (!blending) {
    rlEnableColorBlend();
  }
  rlDisableVertexArray();
  rlDisableTexture();
  rlActiveTextureSlot(0);
  rlDisableTexture();
  rlDisableShader();
  if (marks) {
    rlSetBlendMode(RL_BLEND_ALPHA);
  }
  return drawn;
}

}  // namespace nanommo
