#include "client/scenery/landmarks.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/scenery/basalt.h"
#include "client/scenery/rocks.h"
#include "client/scenery/shapes.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// As shares of a lighthouse's height.
constexpr float kGallery = 0.7f;
constexpr float kLamp = 0.79f;
constexpr float kEaves = 0.87f;

Color Opaque(uint32_t rgba) { return ColorOf(rgba, 255); }

float Foot(const Terrain& terrain, float x, float z) {
  return std::max(terrain.Height(x, z), Terrain::kSeaLevel);
}

uint32_t SeedOf(const Terrain& terrain, const world::Landmark& landmark) {
  const auto [x, z] = terrain.Local(landmark.x(), landmark.z());
  return Hash(7331, static_cast<int32_t>(x), static_cast<int32_t>(z));
}

/// A round limb along a line, with as many radii as points.
void AddLimb(std::vector<Face>& faces, const std::vector<Vector3>& line,
             const std::vector<float>& radii, int sides, Color color,
             uint32_t seed) {
  std::vector<std::vector<Vector3>> rings;
  Vector3 right{0.0f, 1.0f, 0.0f};
  for (std::size_t k = 0; k < line.size(); ++k) {
    const Vector3 way = Vector3Normalize(Vector3Subtract(
        line[std::min(k + 1, line.size() - 1)], line[k == 0 ? 0 : k - 1]));
    if (k == 0) {
      right = Vector3Perpendicular(way);
    }
    right = Vector3Normalize(Vector3Subtract(
        right, Vector3Scale(way, Vector3DotProduct(right, way))));
    const Vector3 up = Vector3CrossProduct(way, right);
    std::vector<Vector3>& ring = rings.emplace_back();
    for (int side = 0; side < sides; ++side) {
      const float turn = kTurn * static_cast<float>(side) / sides;
      ring.push_back(Vector3Add(
          line[k], Vector3Add(Vector3Scale(right, radii[k] * std::cos(turn)),
                              Vector3Scale(up, radii[k] * std::sin(turn)))));
    }
  }
  for (std::size_t k = 0; k + 1 < rings.size(); ++k) {
    const Vector3 inside = Vector3Lerp(line[k], line[k + 1], 0.5f);
    const Color own =
        Shade(color, 0.9f + 0.16f * Roll(seed, static_cast<int>(k), 5));
    for (int side = 0; side < sides; ++side) {
      const int next = (side + 1) % sides;
      AddFacing(faces, rings[k][side], rings[k][next], rings[k + 1][next],
                inside, own);
      AddFacing(faces, rings[k][side], rings[k + 1][next], rings[k + 1][side],
                inside, own);
    }
  }
}

/// Boulders round a foot, half under water.
void AddSkerry(std::vector<Face>& faces, const Terrain& terrain,
               const Stones& stones, Vector3 middle, float radius,
               uint32_t seed) {
  constexpr int kRocks = 11;
  for (int k = 0; k < kRocks; ++k) {
    const float turn =
        kTurn * (static_cast<float>(k) + 0.6f * Roll(seed, k, 1)) / kRocks;
    const float size = 1.5f + 2.3f * Roll(seed, k, 2);
    const float out = radius + 0.3f * size;
    const float x = middle.x + out * std::cos(turn);
    const float z = middle.z + out * std::sin(turn);
    const Vector3 at{x, Foot(terrain, x, z) - 0.25f * size, z};
    for (Face face : GrowRock(Hash(seed, k, 3), size, stones)) {
      face.a = Vector3Add(face.a, at);
      face.b = Vector3Add(face.b, at);
      face.c = Vector3Add(face.c, at);
      faces.push_back(face);
    }
  }
}

std::vector<Face> BuildLighthouse(const Terrain& terrain, const Stones& stones,
                                  const world::Landmark& landmark) {
  const world::Lighthouse& own = landmark.lighthouse();
  const float height = landmark.size();
  const uint32_t seed = SeedOf(terrain, landmark);
  const Frame frame = FrameAt(
      {landmark.x(), Foot(terrain, landmark.x(), landmark.z()), landmark.z()},
      landmark.facing() * DEG2RAD);
  std::vector<Face> faces;
  constexpr int kSides = 10;
  constexpr int kCourses = 6;
  constexpr Color kDark{58, 54, 60, 255};
  const float foot = 0.17f * height;
  const float neck = 0.095f * height;
  const auto ring = [&](float share, float radius) {
    return Around(frame, {0.0f, share * height, 0.0f}, radius, kSides, 0.0f);
  };
  AddSkerry(faces, terrain, stones, frame.origin, foot * 1.5f, seed);
  AddSolid(faces, Around(frame, {0.0f, -2.5f, 0.0f}, foot * 1.5f, kSides, 0.0f),
           ring(0.05f, foot * 1.25f), Color{134, 126, 116, 255},
           Color{150, 142, 130, 255}, false);
  for (int k = 0; k < kCourses; ++k) {
    const auto at = [&](int course) {
      const float up = static_cast<float>(course) / kCourses;
      return ring(0.05f + (kGallery - 0.05f) * up, std::lerp(foot, neck, up));
    };
    const Color color = Opaque(k % 2 == 0 ? own.walls() : own.bands());
    AddSolid(faces, at(k), at(k + 1), color, color, false);
  }
  // Windows up the stairs, on turning sides.
  for (int k = 0; k < 4; ++k) {
    const float up = 0.2f + 0.14f * static_cast<float>(k);
    const float turn = 1.9f * static_cast<float>(k) + 0.6f;
    const float out =
        std::lerp(foot, neck, (up - 0.05f) / (kGallery - 0.05f)) - 0.02f;
    const Vector3 middle =
        frame.At(out * std::cos(turn), up * height, out * std::sin(turn));
    const Frame pane{
        .origin = middle,
        .right = Vector3Scale(
            Vector3Subtract(frame.At(-std::sin(turn), 0.0f, std::cos(turn)),
                            frame.origin),
            1.0f),
        .ahead = Vector3Subtract(frame.At(std::cos(turn), 0.0f, std::sin(turn)),
                                 frame.origin)};
    AddBox(faces, pane, {-0.32f, -0.5f, -0.12f}, {0.32f, 0.5f, 0.08f}, kDark);
    AddBox(faces, pane, {-0.22f, -0.38f, 0.0f}, {0.22f, 0.38f, 0.1f},
           ColorOf(own.light(), kLamplit));
  }
  AddBox(faces, frame, {-0.55f, 0.04f * height, foot * 0.8f},
         {0.55f, 0.04f * height + 2.0f, foot * 1.06f}, Opaque(own.roof()));
  // The gallery with its rail, the lamp's room and its roof.
  AddSolid(faces, ring(kGallery, neck), ring(kGallery + 0.02f, neck * 1.7f),
           kDark, kDark);
  AddSolid(faces, ring(kGallery + 0.02f, neck * 1.7f),
           ring(kGallery + 0.03f, neck * 1.7f), kDark, Shade(kDark, 1.3f),
           false);
  const std::vector<Vector3> rail = ring(kGallery + 0.095f, neck * 1.62f);
  const std::vector<Vector3> posts = ring(kGallery + 0.03f, neck * 1.62f);
  for (int k = 0; k < kSides; ++k) {
    AddBar(faces, posts[k], rail[k], 0.035f, kDark);
    AddBar(faces, rail[k], rail[(k + 1) % kSides], 0.035f, kDark);
  }
  AddSolid(faces, ring(kGallery + 0.03f, neck * 0.85f),
           ring(kEaves, neck * 0.85f), ColorOf(own.light(), kLamplit), kDark,
           false);
  const std::vector<Vector3> low = ring(kGallery + 0.03f, neck * 0.88f);
  const std::vector<Vector3> high = ring(kEaves, neck * 0.88f);
  for (int k = 0; k < kSides; k += 2) {
    AddBar(faces, low[k], high[k], 0.05f, kDark);
  }
  AddCone(faces, frame, {0.0f, kEaves * height, 0.0f}, neck * 1.25f,
          (0.98f - kEaves) * height, kSides, 0.0f, Opaque(own.roof()), kDark);
  AddKnob(faces, frame.At(0.0f, 0.985f * height, 0.0f), 0.025f * height, kDark);
  return faces;
}

std::vector<Face> BuildCarcass(const Terrain& terrain,
                               const world::Landmark& landmark) {
  const world::Carcass& own = landmark.carcass();
  const uint32_t seed = SeedOf(terrain, landmark);
  const float length = landmark.size();
  const Frame frame = FrameAt({landmark.x(), Terrain::kSeaLevel, landmark.z()},
                              landmark.facing() * DEG2RAD);
  const Color bone = Opaque(own.bones());
  std::vector<Face> faces;
  // Along x, from the tail to the skull, in a slow bend that dips under.
  const auto spine = [&](float t) {
    return frame.At(
        length * (t - 0.5f),
        0.05f * length * std::sin(2.6f * t + 0.3f) - 0.035f * length,
        0.1f * length * std::sin(2.2f * t));
  };
  constexpr int kJoints = 18;
  std::vector<Vector3> line;
  std::vector<float> radii;
  for (int k = 0; k <= kJoints; ++k) {
    const float t = 0.84f * static_cast<float>(k) / kJoints;
    line.push_back(spine(t));
    radii.push_back(length * (0.006f + 0.016f * std::sin(1.1f + 1.6f * t) *
                                           std::min(1.0f, 4.0f * t)));
    if (k % 2 == 0 && k > 0) {
      AddKnob(faces, line.back(), 1.9f * radii.back(), Stone(bone, seed, k));
    }
  }
  AddLimb(faces, line, radii, 6, bone, seed);

  const auto ribs = static_cast<int>(own.ribs());
  for (int k = 0; k < ribs; ++k) {
    const float share = static_cast<float>(k) / static_cast<float>(ribs - 1);
    const float t = std::lerp(0.26f, 0.7f, share);
    // The longest over the chest.
    const float tall =
        0.27f * length * (0.62f + 0.38f * std::sin(2.6f * share + 0.35f));
    for (const float side : {-1.0f, 1.0f}) {
      const int which = 2 * k + (side > 0.0f ? 1 : 0);
      // A few have broken off.
      const float left = Roll(seed, which, 1) < 0.2f
                             ? 0.45f + 0.25f * Roll(seed, which, 2)
                             : 1.0f;
      const Vector3 root = Vector3Subtract(spine(t), frame.origin);
      const float along = Vector3DotProduct(root, frame.right);
      const float aside = Vector3DotProduct(root, frame.ahead);
      constexpr int kBends = 7;
      std::vector<Vector3> bow;
      std::vector<float> thick;
      for (int b = 0; b <= kBends; ++b) {
        const float s = left * static_cast<float>(b) / kBends;
        const float turn = 2.55f * s;
        bow.push_back(
            frame.At(along - 0.06f * length * s * s +
                         0.02f * length * (Roll(seed, which, 3) - 0.5f) * s,
                     root.y + tall * 0.5f * (1.0f - std::cos(turn)) * 1.12f,
                     aside + side * 0.42f * tall * std::sin(turn) * 1.25f));
        thick.push_back(length * std::lerp(0.0125f, 0.0045f, s));
      }
      AddLimb(faces, bow, thick, 5,
              Shade(bone, 0.9f + 0.12f * Roll(seed, which, 4)), seed + which);
    }
  }

  // The skull lies on its jaw, with its horns swept back.
  const Vector3 neck = Vector3Subtract(spine(0.85f), frame.origin);
  const Frame head{.origin = frame.At(Vector3DotProduct(neck, frame.right),
                                      std::max(neck.y, -0.02f * length),
                                      Vector3DotProduct(neck, frame.ahead)),
                   .right = frame.right,
                   .ahead = frame.ahead};
  const float h = 0.075f * length;
  const auto cut = [&](float along, float wide, float low, float high) {
    return std::vector<Vector3>{head.At(along, low * h, -wide * h),
                                head.At(along, high * h * 0.7f, -wide * h),
                                head.At(along, high * h, -0.45f * wide * h),
                                head.At(along, high * h, 0.45f * wide * h),
                                head.At(along, high * h * 0.7f, wide * h),
                                head.At(along, low * h, wide * h)};
  };
  const std::vector<std::vector<Vector3>> cuts = {
      cut(-0.2f * h, 0.62f, 0.5f, 1.5f), cut(0.7f * h, 1.0f, 0.3f, 2.05f),
      cut(1.7f * h, 0.85f, 0.25f, 1.75f), cut(2.8f * h, 0.5f, 0.2f, 1.05f),
      cut(3.6f * h, 0.34f, 0.2f, 0.7f)};
  for (std::size_t k = 0; k + 1 < cuts.size(); ++k) {
    AddSolid(faces, cuts[k], cuts[k + 1],
             Stone(bone, seed, 40 + static_cast<int>(k)), bone);
  }
  const std::vector<std::vector<Vector3>> jaw = {
      cut(0.3f * h, 0.78f, -0.55f, 0.05f), cut(1.9f * h, 0.6f, -0.6f, -0.1f),
      cut(3.3f * h, 0.28f, -0.4f, -0.05f)};
  for (std::size_t k = 0; k + 1 < jaw.size(); ++k) {
    AddSolid(faces, jaw[k], jaw[k + 1], Shade(bone, 0.86f), Shade(bone, 0.86f));
  }
  constexpr Color kHollow{26, 20, 22, 255};
  for (const float side : {-1.0f, 1.0f}) {
    AddKnob(faces, head.At(1.35f * h, 1.32f * h, side * 0.78f * h), 0.36f * h,
            kHollow);
    AddKnob(faces, head.At(3.3f * h, 0.72f * h, side * 0.2f * h), 0.14f * h,
            kHollow);
    for (int tooth = 0; tooth < 6; ++tooth) {
      const float along = (1.5f + 0.36f * static_cast<float>(tooth)) * h;
      const float out =
          std::lerp(0.78f, 0.36f, static_cast<float>(tooth) / 5.0f);
      AddCone(faces, head, {along, 0.26f * h, side * out * h}, 0.1f * h,
              (tooth == 4 ? -0.62f : -0.34f) * h, 4, 0.4f, Shade(bone, 1.1f),
              bone);
    }
    std::vector<Vector3> horn;
    std::vector<float> thick;
    constexpr int kBends = 7;
    for (int b = 0; b <= kBends; ++b) {
      const float s = static_cast<float>(b) / kBends;
      horn.push_back(head.At((0.55f - 2.4f * s + 1.1f * s * s) * h,
                             (1.75f + 2.3f * s - 0.5f * s * s) * h,
                             side * (0.55f + 1.5f * std::sin(2.4f * s)) * h));
      thick.push_back(h * std::lerp(0.3f, 0.03f, s));
    }
    AddLimb(faces, horn, thick, 6, Shade(bone, 0.62f), seed + 90);
  }
  return faces;
}

std::vector<Face> BuildWreck(const Terrain& terrain,
                             const world::Landmark& landmark) {
  const world::Wreck& own = landmark.wreck();
  const uint32_t seed = SeedOf(terrain, landmark);
  const float length = landmark.size();
  const Color planks = Opaque(own.planks());
  const Frame level =
      FrameAt({landmark.x(), Terrain::kSeaLevel - 0.03f * length, landmark.z()},
              landmark.facing() * DEG2RAD);
  std::vector<Face> faces;
  // Over on one side, with its bow in the air.
  const float heel = 0.42f;
  const float trim = 0.13f;
  const auto at = [&](float along, float up, float aside) {
    const float y = up * std::cos(heel) - aside * std::sin(heel);
    const float z = up * std::sin(heel) + aside * std::cos(heel);
    return level.At(along * std::cos(trim) - y * std::sin(trim),
                    along * std::sin(trim) + y * std::cos(trim), z);
  };
  const auto beam = [&](float t) {
    return 0.15f * length *
           std::pow(std::sin(std::numbers::pi_v<float> *
                             std::clamp(0.12f + 0.88f * t, 0.0f, 1.0f)),
                    0.6f) *
           (t > 0.8f ? 1.0f - 0.9f * (t - 0.8f) / 0.2f : 1.0f);
  };
  const auto deck = [&](float t) {
    return length * (0.13f + 0.09f * (2.0f * t - 1.0f) * (2.0f * t - 1.0f));
  };
  constexpr int kStations = 9;
  constexpr int kStrakes = 5;
  const auto shell = [&](int station, float strake, float side, float in) {
    const float t = static_cast<float>(station) / kStations;
    const float s = strake / kStrakes;
    return at(length * (t - 0.5f),
              deck(t) * s * s * 0.35f + deck(t) * s * 0.65f,
              side * std::max(beam(t) * std::pow(s, 0.45f) - in, 0.0f));
  };
  for (int station = 0; station < kStations; ++station) {
    for (int strake = 0; strake < kStrakes; ++strake) {
      for (const float side : {-1.0f, 1.0f}) {
        const int which = station * 31 + strake * 7 + (side > 0.0f ? 3 : 0);
        // Stove in amidships, where the ribs show.
        const float gone =
            station > 2 && station < 7 && strake > 1 ? 0.42f : 0.05f;
        if (Roll(seed, which, 1) < gone) {
          continue;
        }
        const Color color = Color{Stone(planks, seed, which)};
        for (const float in : {0.0f, 0.06f}) {
          const Vector3 a =
              shell(station, static_cast<float>(strake), side, in);
          const Vector3 b =
              shell(station + 1, static_cast<float>(strake), side, in);
          const Vector3 c = shell(station + 1, strake + 0.93f, side, in);
          const Vector3 d = shell(station, strake + 0.93f, side, in);
          const Vector3 middle =
              at(length * ((station + 0.5f) / kStations - 0.5f), 0.08f * length,
                 0.0f);
          const Vector3 out = Vector3Subtract(Vector3Lerp(a, c, 0.5f), middle);
          AddPanel(faces, a, b, c, d, in == 0.0f ? out : Vector3Negate(out),
                   in == 0.0f ? color : Shade(color, 0.6f));
        }
      }
    }
  }
  const Color timber = Shade(planks, 0.72f);
  for (int station = 1; station < kStations; ++station) {
    for (const float side : {-1.0f, 1.0f}) {
      for (int strake = 0; strake < kStrakes; ++strake) {
        AddBar(faces, shell(station, static_cast<float>(strake), side, 0.09f),
               shell(station, static_cast<float>(strake + 1), side, 0.09f),
               0.07f, timber);
      }
    }
    if (station % 2 == 0) {
      AddBar(faces, shell(station, 4.4f, -1.0f, 0.1f),
             shell(station, 4.4f, 1.0f, 0.1f), 0.08f, timber);
    }
  }
  AddBar(faces, at(-0.5f * length, 0.0f, 0.0f), at(0.5f * length, 0.0f, 0.0f),
         0.16f, timber);
  AddBar(faces, at(0.49f * length, 0.0f, 0.0f),
         at(0.56f * length, deck(1.0f) + 0.1f * length, 0.0f), 0.13f, timber);
  // Its mast, broken, with what's left of the sail.
  const float mast = 0.62f * length;
  AddBar(faces, at(0.02f * length, 0.0f, 0.0f), at(-0.03f * length, mast, 0.0f),
         0.13f, timber);
  const float yard = 0.84f * mast;
  const auto spar = [&](float aside) {
    return at(-0.02f * length + 0.05f * aside, yard + 0.12f * aside, aside);
  };
  const float reach = 0.24f * length;
  AddBar(faces, spar(-reach), spar(reach), 0.08f, timber);
  constexpr int kCloths = 8;
  for (int k = 0; k < kCloths; ++k) {
    const float left = reach * (2.0f * static_cast<float>(k) / kCloths - 1.0f);
    const float right = left + 1.9f * reach / kCloths;
    const float torn = length * (0.1f + 0.24f * Roll(seed, k, 9));
    const auto hangs = [&](float aside, float down) {
      const Vector3 top = spar(aside);
      const float belly = 0.35f * std::sin(std::min(down, 2.5f));
      return Vector3Add(top,
                        {belly * level.right.x, -down, belly * level.right.z});
    };
    const Color cloth =
        Shade(Opaque(own.sail()), 0.86f + 0.14f * Roll(seed, k, 8));
    for (const float facing : {1.0f, -1.0f}) {
      AddPanel(faces, hangs(left, 0.0f), hangs(right, 0.0f),
               hangs(right, torn * (0.7f + 0.6f * Roll(seed, k, 7))),
               hangs(left, torn), Vector3Scale(level.right, facing), cloth);
    }
  }
  return faces;
}

std::vector<Face> BuildColumns(const Terrain& terrain,
                               const world::Landmark& landmark) {
  const LocalPlace at = terrain.Local(landmark.x(), landmark.z());
  const Stack stack{.x = at.x,
                    .z = at.z,
                    .radius = 0.5f * landmark.columns().across(),
                    .height = landmark.size()};
  const Color sides = Opaque(landmark.columns().sides());
  std::vector<Face> faces =
      BasaltColumns({stack}, sides, Opaque(landmark.columns().tops()),
                    SeedOf(terrain, landmark));
  // What shows between them, instead of the lava behind.
  const Frame frame{.origin = {stack.x, 0.0f, stack.z}};
  constexpr int kRings = 5;
  for (int k = 0; k < kRings; ++k) {
    const auto ring = [&](int step) {
      const float out = 0.88f * (1.0f - static_cast<float>(step) / kRings);
      return Around(frame,
                    {0.0f, stack.height * (0.86f - out * out) - 0.6f, 0.0f},
                    std::max(out, 0.02f) * stack.radius, 12, 0.0f);
    };
    AddSolid(faces, ring(k), ring(k + 1), Shade(sides, 0.5f),
             Shade(sides, 0.5f), false);
  }
  // The columns of a land stand on one pattern, which moves with its middle.
  const auto [x, z] = terrain.middle();
  for (Face& face : faces) {
    for (Vector3* corner : {&face.a, &face.b, &face.c}) {
      corner->x += x;
      corner->z += z;
    }
  }
  return faces;
}

}  // namespace

Vector3 LampOf(const Terrain& terrain, const world::Landmark& landmark) {
  return {landmark.x(),
          Foot(terrain, landmark.x(), landmark.z()) + kLamp * landmark.size(),
          landmark.z()};
}

void DrawBeams(Vector3 lamp, float turn, Color light, float strength,
               Vector3 eye) {
  constexpr float kReach = 70.0f;
  constexpr int kSteps = 10;
  rlDrawRenderBatchActive();
  rlDisableDepthMask();
  rlDisableBackfaceCulling();
  BeginBlendMode(BLEND_ADDITIVE);
  rlBegin(RL_TRIANGLES);
  for (const float way : {1.0f, -1.0f}) {
    const Vector3 along{way * std::cos(turn), -0.02f, way * std::sin(turn)};
    const Vector3 side = Vector3Normalize(
        Vector3CrossProduct(along, Vector3Subtract(eye, lamp)));
    // Bright along its middle, and gone at its edges and its end.
    const auto corner = [&](int step, float across) {
      const float t = static_cast<float>(step) / kSteps;
      const float alpha =
          across == 0.0f ? 170.0f * strength * (1.0f - t) * (1.0f - t) : 0.0f;
      const Vector3 at =
          Vector3Add(Vector3Add(lamp, Vector3Scale(along, kReach * t)),
                     Vector3Scale(side, across * std::lerp(0.7f, 6.5f, t)));
      rlColor4ub(light.r, light.g, light.b, static_cast<unsigned char>(alpha));
      rlVertex3f(at.x, at.y, at.z);
    };
    for (int step = 0; step < kSteps; ++step) {
      for (const float edge : {-1.0f, 1.0f}) {
        corner(step, 0.0f);
        corner(step + 1, 0.0f);
        corner(step + 1, edge);
        corner(step, 0.0f);
        corner(step + 1, edge);
        corner(step, edge);
      }
    }
  }
  rlEnd();
  rlDrawRenderBatchActive();
  EndBlendMode();
  rlEnableBackfaceCulling();
  rlEnableDepthMask();
}

std::vector<Face> BuildLandmark(const Terrain& terrain,
                                const world::Stones& stones,
                                const world::Landmark& landmark) {
  switch (landmark.kind_case()) {
    case world::Landmark::kLighthouse:
      return BuildLighthouse(terrain, StonesOf(stones), landmark);
    case world::Landmark::kCarcass:
      return BuildCarcass(terrain, landmark);
    case world::Landmark::kColumns:
      return BuildColumns(terrain, landmark);
    case world::Landmark::kWreck:
      return BuildWreck(terrain, landmark);
    case world::Landmark::KIND_NOT_SET:
      break;
  }
  return {};
}

}  // namespace nanommo
