#ifndef NANOMMO_CLIENT_RENDER_UNIFORMS_H_
#define NANOMMO_CLIENT_RENDER_UNIFORMS_H_

#include <array>
#include <cstddef>
#include <map>
#include <span>
#include <string_view>

#include <raylib.h>

namespace nanommo {

/// Sets the uniforms of a shader by their names, with the type of the value.
///
/// Looks each name up once, since a browser goes through a table of strings
/// for it. The names have to outlive the object, as literals do. A name that
/// the shader lacks is left out, as GLSL drops uniforms without a use.
class Uniforms {
 public:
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

  const Shader& shader() const { return shader_; }

 private:
  int PlaceOf(const char* name) const;
  void Send(const char* name, const void* values, int type,
            std::size_t count) const;

  Shader shader_;
  mutable std::map<std::string_view, int> places_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_UNIFORMS_H_
