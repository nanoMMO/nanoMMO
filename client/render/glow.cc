#include "client/render/glow.h"

#include <algorithm>
#include <cmath>
#include <span>
#include <tuple>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/glsl.h"

namespace nanommo {

namespace {

constexpr int kPixels = 256;
// Lights per instanced draw. Same as in glow.vert.
constexpr int kADraw = 64;
// Meters from the camera's target to the center of the map, along the view.
constexpr float kAhead = 24.0f;

}  // namespace

GlowMap::GlowMap()
    : shader_(LoadGlslFiles("glow.vert", "glow.frag")),
      plan_(kPixels, kAcross, 2, RL_PIXELFORMAT_UNCOMPRESSED_R16G16B16A16) {
  set_sights({});
}

GlowMap::~GlowMap() {
  UnloadShader(shader_);
  rlUnloadTexture(sights_);
}

void GlowMap::set_sights(const std::vector<Sight>& sights) {
  if (sights_ != 0) {
    rlUnloadTexture(sights_);
  }
  constexpr int kWays = static_cast<int>(std::tuple_size_v<Sight>);
  std::vector<unsigned char> shares(kWays, 255);
  for (const Sight& sight : sights) {
    for (const float share : sight) {
      shares.push_back(static_cast<unsigned char>(std::lround(255.0f * share)));
    }
  }
  sight_rows_ = static_cast<int>(sights.size()) + 1;
  sights_ = rlLoadTexture(shares.data(), kWays, sight_rows_,
                          RL_PIXELFORMAT_UNCOMPRESSED_GRAYSCALE, 1);
  for (const int filter : {RL_TEXTURE_MIN_FILTER, RL_TEXTURE_MAG_FILTER}) {
    rlTextureParameters(sights_, filter, RL_TEXTURE_FILTER_LINEAR);
  }
  rlTextureParameters(sights_, RL_TEXTURE_WRAP_S, RL_TEXTURE_WRAP_REPEAT);
  rlTextureParameters(sights_, RL_TEXTURE_WRAP_T, RL_TEXTURE_WRAP_CLAMP);
}

void GlowMap::Reshade() {
  UnloadShader(shader_);
  shader_ = LoadGlslFiles("glow.vert", "glow.frag");
}

void GlowMap::Cast(const Camera3D& camera, std::span<const PointLight> lights) {
  places_.clear();
  colors_.clear();
  if (!plan_.ready()) {
    return;
  }
  Vector2 ahead = {camera.target.x - camera.position.x,
                   camera.target.z - camera.position.z};
  ahead = Vector2Scale(Vector2Normalize(ahead), kAhead);
  const Vector2 middle = {camera.target.x + ahead.x, camera.target.z + ahead.y};
  for (const PointLight& light : lights) {
    const float reach = 0.5f * kAcross + light.reach;
    if (std::abs(light.at.x - middle.x) < reach &&
        std::abs(light.at.z - middle.y) < reach) {
      places_.push_back({light.at.x, light.at.y, light.at.z, light.reach});
      const float row = (static_cast<float>(light.sight) + 0.5f) /
                        static_cast<float>(sight_rows_);
      const float encoded = light.figures_alone ? -1.0f - row
                            : light.painted     ? -row
                                                : row;
      colors_.push_back(
          {light.color[0], light.color[1], light.color[2], encoded});
    }
  }
  if (places_.empty()) {
    return;
  }
  plan_.Begin(middle);
  rlClearColor(0, 0, 0, 0);
  rlClearScreenBuffers();
  const Vector3 place = plan_.place();
  SetShaderValue(shader_, GetShaderLocation(shader_, "place"), &place,
                 SHADER_UNIFORM_VEC3);
  rlActiveTextureSlot(0);
  rlEnableTexture(sights_);
  rlSetBlendMode(RL_BLEND_ADD_COLORS);
  for (std::size_t first = 0; first < places_.size(); first += kADraw) {
    const int count =
        static_cast<int>(std::min<std::size_t>(places_.size() - first, kADraw));
    SetShaderValueV(shader_, GetShaderLocation(shader_, "lights"),
                    &places_[first], SHADER_UNIFORM_VEC4, count);
    SetShaderValueV(shader_, GetShaderLocation(shader_, "colors"),
                    &colors_[first], SHADER_UNIFORM_VEC4, count);
    plan_.DrawSquares(shader_, count);
  }
  rlSetBlendMode(RL_BLEND_ALPHA);
  rlDisableTexture();
  plan_.End();
  plan_.Bind(0, kColorSlot);
  plan_.Bind(1, kFromSlot);
}

void GlowMap::Shade(Shader shader) const {
  Vector3 place = plan_.place();
  if (places_.empty()) {
    place.z = 0.0f;
  }
  SetShaderValue(shader, GetShaderLocation(shader, "glowPlace"), &place,
                 SHADER_UNIFORM_VEC3);
  SetShaderValue(shader, GetShaderLocation(shader, "glowColor"), &kColorSlot,
                 SHADER_UNIFORM_INT);
  SetShaderValue(shader, GetShaderLocation(shader, "glowFrom"), &kFromSlot,
                 SHADER_UNIFORM_INT);
}

}  // namespace nanommo
