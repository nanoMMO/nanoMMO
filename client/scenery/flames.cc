#include "client/scenery/flames.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/figures/strokes.h"

namespace nanommo {

void Fires::Start(const Camera3D& camera, float clock, bool over_outlines) {
  const Vector3 ahead = Vector3Subtract(camera.target, camera.position);
  strokes_.Clear();
  right_ = Vector3Normalize({-ahead.z, 0.0f, ahead.x});
  toward_ = Vector3Normalize(Vector3Negate(ahead));
  clock_ = clock;
  over_outlines_ = over_outlines;
}

void Fires::Add(const Flame& flame) {
  constexpr int kSteps = 12;
  // Of the noise in a second, up the flame. A small one has finer noise.
  constexpr float kRises = 2.2f;
  constexpr float kLeastTall = 0.8f;
  // The highest tongues of a wide fire end below the top of the strip.
  constexpr float kStrip = 1.4f;
  if (flame.left <= 0.0f || flame.tall <= 0.0f) {
    return;
  }
  const bool candle = flame.wide <= 0.0f;
  const float phase = 1.7f * flame.at.x + 2.3f * flame.at.z;
  const float seed = 0.618f * phase - std::floor(0.618f * phase);
  const float tall = flame.tall * (candle ? 1.0f : kStrip) *
                     (0.94f + 0.06f * std::sin(5.3f * clock_ + 2.0f * phase));
  const float wide = candle ? 0.22f * tall : 1.1f * flame.wide;
  const float top = candle ? 0.0f : 0.42f;
  const float bend = 0.1f * tall * std::sin(2.3f * clock_ + phase);
  const float noise = 1.05f * std::max(tall, kLeastTall);
  std::array<Strokes::Rib, kSteps + 1> ribs;
  for (int i = 0; i <= kSteps; ++i) {
    const float up = static_cast<float>(i) / kSteps;
    const float sway =
        bend * up * up +
        0.07f * tall * up * std::sin(6.0f * clock_ - 3.4f * up + 9.0f * seed);
    const float full = std::lerp(1.0f, top, std::pow(up, 1.3f)) *
                       std::min(0.62f + 1.9f * up, 1.0f);
    ribs[i] = {.at = Vector3Add(flame.at, Vector3Add(Vector3Scale(right_, sway),
                                                     {0.0f, tall * up, 0.0f})),
               .side = Vector3Scale(right_, wide * full),
               .along = noise * up - kRises * clock_,
               .color = Fade(flame.color,
                             flame.left * (1.0f - 0.9f * std::pow(up, 0.9f)))};
  }
  strokes_.Use({.style = Strokes::Style::kFlame,
                .bright = 1.25f,
                .cover = 1.0f,
                .seed = seed,
                .hides = over_outlines_});
  strokes_.Strip(ribs);
}

void Fires::AddHalo(const Halo& halo) {
  const Vector3 up = Vector3CrossProduct(toward_, right_);
  const float phase = 1.7f * halo.at.x + 2.3f * halo.at.z;
  // What it is around, as the picture has it.
  const Vector2 seen{Vector3DotProduct(halo.along, right_),
                     Vector3DotProduct(halo.along, up)};
  const float half = Vector2Length(seen);
  const Vector2 way =
      half > 0.01f ? Vector2Scale(seen, 1.0f / half) : Vector2{1.0f, 0.0f};
  const auto in_picture = [&](Vector2 at) {
    return Vector3Add(Vector3Scale(right_, at.x), Vector3Scale(up, at.y));
  };
  // Past the end that is turned away from the camera.
  const float behind = 0.1f + std::abs(Vector3DotProduct(halo.along, toward_));
  const Vector3 middle =
      Vector3Subtract(halo.at, Vector3Scale(toward_, behind));
  const float breath = 0.88f + 0.12f * std::sin(1.7f * clock_ + phase);
  struct Layer {
    /// Of the reach.
    float wide;
    float left;
    float cover;
  };
  constexpr std::array<Layer, 2> kLayers = {
      {{.wide = 1.0f, .left = 0.55f, .cover = 0.3f},
       {.wide = 0.55f, .left = 0.8f, .cover = 0.45f}}};
  for (const Layer& layer : kLayers) {
    const float reach = layer.wide * halo.reach;
    strokes_.Use(
        {.style = Strokes::Style::kSoft, .bright = 1.6f, .cover = layer.cover});
    strokes_.Sheet(middle, in_picture(Vector2Scale(way, half + reach)),
                   in_picture({-reach * way.y, reach * way.x}),
                   Fade(halo.color, layer.left * breath));
  }
  // Motes of light that rise out of it.
  constexpr int kMotes = 7;
  strokes_.Use({.style = Strokes::Style::kSoft, .bright = 2.2f, .cover = 0.2f});
  for (int k = 0; k < kMotes; ++k) {
    const float own = phase + 1.9f * static_cast<float>(k);
    const float lasts = 2.2f + 0.23f * static_cast<float>(k);
    const float age = clock_ / lasts + own;
    const float share = age - std::floor(age);
    // From another place each time.
    const float from = std::sin(2.4f * std::floor(age) + 5.0f * own);
    const Vector3 at =
        Vector3Add(Vector3Add(halo.at, Vector3Scale(halo.along, from)),
                   in_picture({0.05f * std::sin(3.0f * age + own),
                               halo.reach * (0.9f * share - 0.15f)}));
    const float size = 0.055f * halo.reach * std::sin(PI * share);
    strokes_.Sheet(at, Vector3Scale(right_, size), Vector3Scale(up, size),
                   {255, 240, 196, 255});
  }
}

void Fires::Draw(const Atmosphere& atmosphere) {
  if (strokes_.triangles() == 0) {
    return;
  }
  // Fires shine through the fog for longer than the land does.
  Atmosphere clear = atmosphere;
  clear.fog_near = std::midpoint(atmosphere.fog_near, atmosphere.fog_far);
  strokes_.Draw(clear, static_cast<float>(rlGetFramebufferHeight()));
}

std::vector<PointLight> FlameLights(const std::vector<Flame>& flames) {
  std::vector<PointLight> lights;
  for (const Flame& flame : flames) {
    const Vector4 color = ColorNormalize(flame.color);
    const float shine = 1.6f * flame.tall;
    lights.push_back(
        {.at = {flame.at.x, flame.at.y + 0.4f * flame.tall, flame.at.z},
         .color = {shine * color.x * color.x, shine * color.y * color.y,
                   shine * color.z * color.z},
         .reach = 5.0f + 7.0f * flame.tall});
  }
  return lights;
}

}  // namespace nanommo
