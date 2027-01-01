#include "client/render/uniforms.h"

#include <algorithm>

namespace nanommo {

namespace {

template <typename T>
std::span<const std::byte> BytesOf(const T& value) {
  return std::as_bytes(std::span(&value, 1));
}

}  // namespace

void Uniforms::Set(const char* name, int value) const {
  Send(name, BytesOf(value), SHADER_UNIFORM_INT, 1);
}

void Uniforms::Set(const char* name, float value) const {
  Send(name, BytesOf(value), SHADER_UNIFORM_FLOAT, 1);
}

void Uniforms::Set(const char* name, Vector2 value) const {
  Send(name, BytesOf(value), SHADER_UNIFORM_VEC2, 1);
}

void Uniforms::Set(const char* name, Vector3 value) const {
  Send(name, BytesOf(value), SHADER_UNIFORM_VEC3, 1);
}

void Uniforms::Set(const char* name, Vector4 value) const {
  Send(name, BytesOf(value), SHADER_UNIFORM_VEC4, 1);
}

void Uniforms::Set(const char* name, const std::array<float, 3>& value) const {
  Send(name, BytesOf(value), SHADER_UNIFORM_VEC3, 1);
}

void Uniforms::Set(const char* name, const std::array<float, 4>& value) const {
  Send(name, BytesOf(value), SHADER_UNIFORM_VEC4, 1);
}

void Uniforms::Set(const char* name, const Matrix& value) const {
  if (const auto at = Renew(name, BytesOf(value))) {
    SetShaderValueMatrix(shader_, *at, value);
  }
}

void Uniforms::Set(const char* name, Color value) const {
  Set(name, ColorNormalize(value));
}

void Uniforms::Set(const char* name, const Texture2D& value) const {
  SetShaderValueTexture(shader_, PlaceOf(name).at, value);
}

void Uniforms::SetAll(const char* name, std::span<const float> values) const {
  Send(name, std::as_bytes(values), SHADER_UNIFORM_FLOAT, values.size());
}

void Uniforms::SetAll(const char* name, std::span<const Vector3> values) const {
  Send(name, std::as_bytes(values), SHADER_UNIFORM_VEC3, values.size());
}

void Uniforms::SetAll(const char* name,
                      std::span<const std::array<float, 3>> values) const {
  Send(name, std::as_bytes(values), SHADER_UNIFORM_VEC3, values.size());
}

void Uniforms::SetAll(const char* name, std::span<const Vector4> values) const {
  Send(name, std::as_bytes(values), SHADER_UNIFORM_VEC4, values.size());
}

Uniforms::Place& Uniforms::PlaceOf(const char* name) const {
  const auto [entry, added] = places_.try_emplace(name);
  Place& place = entry->second;
  if (added) {
    place.at = GetShaderLocation(shader_, name);
  }
  return place;
}

std::optional<int> Uniforms::Renew(const char* name,
                                   std::span<const std::byte> value) const {
  Place& place = PlaceOf(name);
  if (place.at < 0 || value.empty() || std::ranges::equal(value, place.has)) {
    return std::nullopt;
  }
  place.has.assign(value.begin(), value.end());
  return place.at;
}

void Uniforms::Send(const char* name, std::span<const std::byte> value,
                    int type, std::size_t count) const {
  if (const auto at = Renew(name, value)) {
    SetShaderValueV(shader_, *at, value.data(), type, static_cast<int>(count));
  }
}

}  // namespace nanommo
