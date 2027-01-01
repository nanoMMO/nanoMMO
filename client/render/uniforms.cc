#include "client/render/uniforms.h"

namespace nanommo {

void Uniforms::Set(const char* name, int value) const {
  Send(name, &value, SHADER_UNIFORM_INT, 1);
}

void Uniforms::Set(const char* name, float value) const {
  Send(name, &value, SHADER_UNIFORM_FLOAT, 1);
}

void Uniforms::Set(const char* name, Vector2 value) const {
  Send(name, &value, SHADER_UNIFORM_VEC2, 1);
}

void Uniforms::Set(const char* name, Vector3 value) const {
  Send(name, &value, SHADER_UNIFORM_VEC3, 1);
}

void Uniforms::Set(const char* name, Vector4 value) const {
  Send(name, &value, SHADER_UNIFORM_VEC4, 1);
}

void Uniforms::Set(const char* name, const std::array<float, 3>& value) const {
  Send(name, value.data(), SHADER_UNIFORM_VEC3, 1);
}

void Uniforms::Set(const char* name, const std::array<float, 4>& value) const {
  Send(name, value.data(), SHADER_UNIFORM_VEC4, 1);
}

void Uniforms::Set(const char* name, const Matrix& value) const {
  SetShaderValueMatrix(shader_, PlaceOf(name), value);
}

void Uniforms::Set(const char* name, Color value) const {
  Set(name, ColorNormalize(value));
}

void Uniforms::Set(const char* name, const Texture2D& value) const {
  SetShaderValueTexture(shader_, PlaceOf(name), value);
}

void Uniforms::SetAll(const char* name, std::span<const float> values) const {
  Send(name, values.data(), SHADER_UNIFORM_FLOAT, values.size());
}

void Uniforms::SetAll(const char* name, std::span<const Vector3> values) const {
  Send(name, values.data(), SHADER_UNIFORM_VEC3, values.size());
}

void Uniforms::SetAll(const char* name,
                      std::span<const std::array<float, 3>> values) const {
  Send(name, values.data(), SHADER_UNIFORM_VEC3, values.size());
}

void Uniforms::SetAll(const char* name, std::span<const Vector4> values) const {
  Send(name, values.data(), SHADER_UNIFORM_VEC4, values.size());
}

int Uniforms::PlaceOf(const char* name) const {
  const auto [place, added] = places_.try_emplace(name, -1);
  if (added) {
    place->second = GetShaderLocation(shader_, name);
  }
  return place->second;
}

void Uniforms::Send(const char* name, const void* values, int type,
                    std::size_t count) const {
  if (count > 0) {
    SetShaderValueV(shader_, PlaceOf(name), values, type,
                    static_cast<int>(count));
  }
}

}  // namespace nanommo
