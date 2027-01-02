#ifndef NANOMMO_CLIENT_RENDER_UNIFORMS_H_
#define NANOMMO_CLIENT_RENDER_UNIFORMS_H_

#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/render/pending_shader.h"

namespace nanommo {

/// Sets the uniforms of a shader by their names, with the type of the value.
///
/// Looks each name up once, since a browser goes through a table of strings
/// for it. The names have to outlive the object, as literals do. A name that
/// the shader lacks is left out, as GLSL drops uniforms without a use.
///
/// Also leaves out a value that the shader has, which is most of those of a
/// frame. Because of that, a shader has one object that sets the uniforms.
class Uniforms {
 public:
  explicit Uniforms(PendingShader shader) : shader_(std::move(shader)) {}
  explicit Uniforms(Shader shader) : shader_(shader) {}

  void Set(const char* name, int value) const;
  void Set(const char* name, float value) const;
  void Set(const char* name, Vector2 value) const;
  void Set(const char* name, Vector3 value) const;
  void Set(const char* name, Vector4 value) const;
  void Set(const char* name, const std::array<float, 3>& value) const;
  void Set(const char* name, const std::array<float, 4>& value) const;
  void Set(const char* name, const Matrix& value) const;

  /// A vec4 from 0 to 1.
  void Set(const char* name, Color value) const;
  /// Binds it with raylib's next batch, as SetShaderValueTexture() does.
  void Set(const char* name, const Texture2D& value) const;

  /// The first elements of an array.
  void SetAll(const char* name, std::span<const float> values) const;
  void SetAll(const char* name, std::span<const Vector3> values) const;
  void SetAll(const char* name,
              std::span<const std::array<float, 3>> values) const;
  void SetAll(const char* name, std::span<const Vector4> values) const;

  /// Sets all of them to 0, as they are in a new shader.
  void Clear();

  /// Waits for the compiler at the first call, as setting a uniform does.
  const Shader& shader() const { return shader_.Wait(); }

 private:
  /// What raylib has no type for.
  static constexpr int kMatrix = -1;

  struct Place {
    /// -1 for a name that the shader lacks.
    int at = -1;
    /// A ShaderUniformDataType or kMatrix.
    int type = 0;
    /// The value that the shader has, or nothing for one that was never set.
    std::vector<std::byte> has;
  };

  Place& PlaceOf(const char* name) const;
  /// The place of a name whose value is new, which it takes note of.
  std::optional<int> Renew(const char* name, std::span<const std::byte> value,
                           int type) const;
  void Send(const char* name, std::span<const std::byte> value, int type,
            std::size_t count) const;

  mutable PendingShader shader_;
  mutable std::map<std::string_view, Place> places_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_UNIFORMS_H_
