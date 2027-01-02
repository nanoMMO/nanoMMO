#include "client/scenery/waymarks.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include <raymath.h>

#include "client/scenery/rocks.h"
#include "client/scenery/shapes.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTall = 2.1f;
constexpr float kLean = 7.0f * DEG2RAD;

/// Two rings and one on top, each stone sunk into the gaps of the ones below.
void PileStones(std::vector<Face>& faces, const Terrain& terrain, Vector3 foot,
                const Stones& stones, uint32_t seed) {
  struct Ring {
    int stones;
    float out;
    float up;
    float size;
  };
  constexpr std::array<Ring, 3> kRings = {{{8, 0.4f, -0.08f, 0.56f},
                                           {5, 0.2f, 0.06f, 0.5f},
                                           {3, 0.09f, 0.2f, 0.36f}}};
  int k = 0;
  for (const Ring& ring : kRings) {
    for (int i = 0; i < ring.stones; ++i, ++k) {
      const float turn = 2.0f * PI *
                         (static_cast<float>(i) + 0.5f * Roll(seed, k, 1)) /
                         static_cast<float>(ring.stones);
      const float size = ring.size * (0.8f + 0.4f * Roll(seed, k, 2));
      const float x = foot.x + ring.out * std::cos(turn);
      const float z = foot.z + ring.out * std::sin(turn);
      const Matrix place =
          MatrixMultiply(MatrixRotateY(2.0f * PI * Roll(seed, k, 3)),
                         MatrixTranslate(x, terrain.Height(x, z) + ring.up, z));
      for (Face face : GrowRock(Hash(seed, k, 4), size, stones)) {
        face.color = FromAfar(face, stones);
        for (Vector3* corner : {&face.a, &face.b, &face.c}) {
          *corner = Vector3Transform(*corner, place);
        }
        faces.push_back(face);
      }
    }
  }
}

/// Hangs from the origin of the frame in folds, seen from both sides.
void HangTail(std::vector<Face>& faces, const Frame& knot, float side,
              float length, Color color) {
  constexpr int kFolds = 4;
  constexpr float kHalf = 0.075f;
  const auto across = [&](int fold, float edge) {
    const float t = static_cast<float>(fold) / kFolds;
    const float sway = 0.05f * std::sin(4.5f * t + side);
    return knot.At(side * (0.03f + 0.14f * t) + edge * kHalf,
                   -length * t - 0.03f * edge * t, 0.06f + sway);
  };
  for (int fold = 0; fold < kFolds; ++fold) {
    const Color shade = Shade(color, fold % 2 == 0 ? 1.0f : 0.86f);
    for (const float out : {-1.0f, 1.0f}) {
      AddPanel(faces, across(fold, -1.0f), across(fold, 1.0f),
               across(fold + 1, 1.0f), across(fold + 1, -1.0f),
               Vector3Scale(knot.ahead, out),
               out < 0.0f ? Shade(shade, 0.8f) : shade);
    }
  }
}

}  // namespace

std::vector<Face> BuildWaymark(const Terrain& terrain,
                               const world::Stones& stones,
                               const world::Waymark& waymark) {
  std::vector<Face> faces;
  const Vector3 foot{waymark.x(), terrain.Height(waymark.x(), waymark.z()),
                     waymark.z()};
  const uint32_t seed = Hash(7331, static_cast<int32_t>(waymark.facing()),
                             static_cast<int32_t>(waymark.cloth() >> 8));
  PileStones(faces, terrain, foot, StonesOf(stones), seed);

  const Frame frame = FrameAt(foot, waymark.facing() * DEG2RAD);
  const Color wood = ColorOf(waymark.wood(), 254);
  const Color cloth = ColorOf(waymark.cloth());
  // Bent where a branch came off.
  const auto along = [&](float up) {
    const float bend = up > 1.2f ? 0.1f * (up - 1.2f) : 0.0f;
    return frame.At(up * std::tan(kLean) - bend, up, 0.0f);
  };
  AddBar(faces, along(-0.2f), along(1.2f), 0.042f, wood);
  AddBar(faces, along(1.18f), along(kTall), 0.034f, Shade(wood, 1.1f));
  AddBar(faces, along(1.16f),
         Vector3Add(along(1.34f), Vector3Scale(frame.right, 0.14f)), 0.022f,
         Shade(wood, 0.9f));
  Frame knot = frame;
  knot.origin = along(1.78f);
  AddBar(faces, along(1.7f), along(1.86f), 0.056f, cloth);
  AddKnob(faces, knot.At(0.0f, 0.0f, 0.06f), 0.05f, Shade(cloth, 0.92f));
  HangTail(faces, knot, 1.0f, 0.62f, cloth);
  HangTail(faces, knot, -1.0f, 0.44f, Shade(cloth, 0.94f));
  return faces;
}

}  // namespace nanommo
