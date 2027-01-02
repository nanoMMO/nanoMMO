#include "client/scenery/weaving.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include <raymath.h>

#include "client/scenery/shapes.h"

namespace nanommo {

namespace {

constexpr Color kYarn = {222, 210, 184, 255};
constexpr Color kBrass = {188, 146, 72, 255};

// Along the wall between two places at the same height.
void AddRoller(const WallSpot& spot, std::vector<Face>& faces, float half,
               float y, float z, float radius, Color color) {
  const std::array<float, 2> radii = {radius, radius};
  AddTurned(faces, spot.At(-half, y, z), spot.At(half, y, z), radii, 8,
            {0.0f, 1.0f, 0.0f}, 1.0f, color);
}

}  // namespace

void AddClothRoll(const WallSpot& spot, std::vector<Face>& faces, float half,
                  float radius, Color cloth) {
  AddRoller(spot, faces, half, radius, 0.0f, radius, cloth);
  AddRoller(spot, faces, half + 0.012f, radius, 0.0f, 0.3f * radius, kYarn);
}

void AddLoom(const WallSpot& spot, std::vector<Face>& faces,
             const PieceSize& size, Color wood, Color cloth) {
  constexpr float kPost = 0.04f;
  constexpr float kSeat = 0.26f;
  const float half = size.half - kPost;
  const float front = size.deep - kSeat - 0.04f;
  const float high = size.high;
  const float breast = std::min(0.82f, 0.8f * high);
  const float inner = half - 2.0f * kPost;
  for (const float hand : {-1.0f, 1.0f}) {
    const float x = hand * half;
    const auto post = [&](float z, float top) {
      spot.Box(faces, {x - kPost, 0.0f, z - kPost}, {x + kPost, top, z + kPost},
               wood);
    };
    post(0.06f, breast + 0.1f);
    post(0.55f * front, high);
    post(front, breast + 0.03f);
    for (const float y : {0.2f, breast - 0.1f}) {
      spot.Box(faces, {x - 0.02f, y, 0.06f}, {x + 0.02f, y + 0.07f, front},
               Shade(wood, 0.85f));
    }
  }
  spot.Box(faces, {-size.half, high - 0.1f, 0.55f * front - 0.05f},
           {size.half, high, 0.55f * front + 0.05f}, Shade(wood, 1.1f));
  AddRoller(spot, faces, half, breast + 0.05f, 0.08f, 0.06f, kYarn);
  AddRoller(spot, faces, half, breast, front, 0.05f, Shade(wood, 1.1f));
  AddRoller(spot, faces, inner, 0.36f, front - 0.02f, 0.09f, cloth);
  // The warp, thread by thread, and the cloth from the reed to the breast.
  const float reed = 0.72f * front;
  const auto sheet = [&](float x) {
    return std::array<Vector3, 2>{spot.At(x, breast + 0.1f, 0.08f),
                                  spot.At(x, breast + 0.055f, reed)};
  };
  constexpr int kThreads = 16;
  for (int k = 0; k < kThreads; ++k) {
    const float x =
        inner * (2.0f * (static_cast<float>(k) + 0.5f) / kThreads - 1.0f);
    const auto [from, to] = sheet(x);
    AddBar(faces, from, to, 0.008f, Shade(kYarn, k % 2 == 0 ? 1.0f : 0.88f));
  }
  constexpr int kStripes = 6;
  const std::array<Color, 3> weave = {cloth, ColorLerp(cloth, kYarn, 0.6f),
                                      kBrass};
  for (int k = 0; k < kStripes; ++k) {
    const float share = static_cast<float>(k) / kStripes;
    const float next = static_cast<float>(k + 1) / kStripes;
    const Color color =
        k == 3 ? weave[2] : weave.at(static_cast<std::size_t>(k % 2));
    spot.Box(faces, {-inner, breast + 0.045f, std::lerp(reed, front, share)},
             {inner, breast + 0.062f, std::lerp(reed, front, next)}, color);
  }
  // What hangs over the warp from the top beam.
  for (const float z : {0.5f * front, 0.62f * front}) {
    const float lift = z > 0.55f * front ? 0.05f : 0.0f;
    spot.Box(faces, {-inner, breast + 0.2f + lift, z - 0.012f},
             {inner, breast + 0.24f + lift, z + 0.012f}, Shade(wood, 1.2f));
    for (const float x : {-0.6f * inner, 0.6f * inner}) {
      AddBar(faces, spot.At(x, breast + 0.24f + lift, z),
             spot.At(x, high - 0.05f, 0.55f * front), 0.007f, kYarn);
    }
  }
  spot.Box(faces, {-0.75f * half, 0.42f, size.deep - kSeat},
           {0.75f * half, 0.47f, size.deep}, Shade(wood, 1.12f));
  for (const float x : {-0.65f * half, 0.65f * half}) {
    spot.Box(faces, {x - 0.025f, 0.0f, size.deep - kSeat + 0.03f},
             {x + 0.025f, 0.42f, size.deep - 0.03f}, Shade(wood, 0.85f));
  }
}

void AddSpinningWheel(const WallSpot& spot, std::vector<Face>& faces,
                      const PieceSize& size, Color wood, Color wool) {
  const float z = size.deep / 2.0f;
  const float radius = 0.31f;
  const float hub_x = 0.3f * size.half;
  const float hub_y = radius + 0.2f;
  const auto rim = [&](float turn, float out, float aside) {
    return spot.At(hub_x + out * std::cos(turn), hub_y + out * std::sin(turn),
                   z + aside);
  };
  constexpr int kSegments = 12;
  for (int k = 0; k < kSegments; ++k) {
    const float from = 2.0f * PI * static_cast<float>(k) / kSegments;
    const float to = 2.0f * PI * static_cast<float>(k + 1) / kSegments;
    AddBar(faces, rim(from, radius, 0.0f), rim(to, radius, 0.0f), 0.024f,
           Shade(wood, 1.15f));
    if (k % 2 == 0) {
      AddBar(faces, rim(from, 0.04f, 0.0f), rim(from, radius, 0.0f), 0.011f,
             wood);
    }
  }
  const std::array<float, 3> hub = {0.03f, 0.05f, 0.03f};
  AddTurned(faces, rim(0.0f, 0.0f, -0.07f), rim(0.0f, 0.0f, 0.07f), hub, 7,
            {0.0f, 1.0f, 0.0f}, 1.0f, Shade(wood, 0.9f));
  for (const float side : {-1.0f, 1.0f}) {
    AddBar(faces, spot.At(hub_x, 0.0f, z + 0.13f * side),
           spot.At(hub_x, hub_y, z + 0.06f * side), 0.02f, wood);
  }
  // The table with the legs, the spindle and the distaff with the wool.
  const float left = -0.95f * size.half;
  AddBar(faces, spot.At(hub_x, 0.22f, z), spot.At(left + 0.05f, 0.42f, z),
         0.035f, Shade(wood, 1.05f));
  for (const float side : {-1.0f, 1.0f}) {
    AddBar(faces, spot.At(left + 0.12f, 0.39f, z),
           spot.At(left + 0.03f, 0.0f, z + 0.12f * side), 0.017f,
           Shade(wood, 0.9f));
  }
  const float x = left + 0.1f;
  AddBar(faces, spot.At(x, 0.4f, z), spot.At(x, size.high, z), 0.014f, wood);
  const std::array<float, 5> tuft = {0.02f, 0.07f, 0.085f, 0.06f, 0.015f};
  AddTurned(faces, spot.At(x, 0.63f * size.high, z),
            spot.At(x, 1.0f * size.high, z), tuft, 8, {1.0f, 0.0f, 0.0f}, 1.0f,
            wool);
  AddBar(faces, spot.At(x + 0.1f, 0.5f, z - 0.07f),
         spot.At(x + 0.1f, 0.5f, z + 0.07f), 0.025f,
         ColorLerp(wool, wood, 0.3f));
  AddBar(faces, spot.At(x + 0.1f, 0.52f, z), rim(0.6f * PI, radius, 0.0f),
         0.004f, kYarn);
}

}  // namespace nanommo
