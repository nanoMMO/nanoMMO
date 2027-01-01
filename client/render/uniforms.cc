#include "client/render/uniforms.h"

#include <algorithm>

namespace nanommo {

namespace {

template <typename T>
std::span<const std::byte> BytesOf(const T& value) {
  return std::as_bytes(std::span(&value, 1));
}

// In bytes, of one value of a ShaderUniformDataType.
std::size_t SizeOf(int type) {
  switch (type) {
    case SHADER_UNIFORM_VEC2:
      return sizeof(Vector2);
    case SHADER_UNIFORM_VEC3:
      return sizeof(Vector3);
    case SHADER_UNIFORM_VEC4:
      return sizeof(Vector4);
    default:
      return sizeof(float);
  }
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
  if (const auto at = Renew(name, BytesOf(value), kMatrix)) {
    SetShaderValueMatrix(shader(), *at, value);
  }
}

void Uniforms::Set(const char* name, Color value) const {
  Set(name, ColorNormalize(value));
}

void Uniforms::Set(const char* name, const Texture2D& value) const {
  SetShaderValueTexture(shader(), PlaceOf(name).at, value);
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

void Uniforms::Clear() {
  for (auto& [name, place] : places_) {
    if (place.has.empty()) {
      continue;
    }
    std::ranges::fill(place.has, std::byte{0});
    if (place.type == kMatrix) {
      SetShaderValueMatrix(shader(), place.at, Matrix{});
    } else {
      SetShaderValueV(shader(), place.at, place.has.data(), place.type,
                      static_cast<int>(place.has.size() / SizeOf(place.type)));
    }
  }
}

Uniforms::Place& Uniforms::PlaceOf(const char* name) const {
  const auto [entry, added] = places_.try_emplace(name);
  Place& place = entry->second;
  if (added) {
    place.at = GetShaderLocation(shader(), name);
  }
  return place;
}

std::optional<int> Uniforms::Renew(const char* name,
                                   std::span<const std::byte> value,
                                   int type) const {
  Place& place = PlaceOf(name);
  const bool known =
      value.size() <= place.has.size() &&
      std::ranges::equal(value, std::span(place.has).first(value.size()));
  if (place.at < 0 || known) {
    return std::nullopt;
  }
  // A shorter array leaves the rest of a longer one in the shader.
  place.has.resize(std::max(place.has.size(), value.size()));
  std::ranges::copy(value, place.has.begin());
  place.type = type;
  return place.at;
}

void Uniforms::Send(const char* name, std::span<const std::byte> value,
                    int type, std::size_t count) const {
  if (const auto at = Renew(name, value, type)) {
    SetShaderValueV(shader(), *at, value.data(), type, static_cast<int>(count));
  }
}

}  // namespace nanommo
