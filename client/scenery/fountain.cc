#include "client/scenery/fountain.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/shapes.h"
#include "common/content/buildings.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
constexpr float kPull = 9.8f;

// Meters.
constexpr float kWall = 0.42f;
constexpr float kCoping = 0.13f;
// The water's surface under the rim, and under the lip of a bowl.
constexpr float kBelow = 0.15f;
constexpr float kBrim = 0.035f;
// The bottom above the ground.
constexpr float kBottom = 0.04f;

constexpr Color kCopper = {176, 112, 62, 255};
constexpr Color kSilver = {186, 190, 188, 255};
constexpr Color kGold = {214, 172, 74, 255};

float WaterLevel(const world::Fountain& fountain, int bowl) {
  return bowl < 0 ? fountain.rim() - kBelow
                  : fountain.bowls(bowl).height() - kBrim;
}

// Colors the faces that look up with moss, by the share of them it covers.
void Grow(std::vector<Face>& faces, std::size_t from, Color moss, float share,
          uint32_t seed) {
  for (std::size_t k = from; k < faces.size(); ++k) {
    Face& face = faces[k];
    const float up = FaceNormal(face.a, face.b, face.c).y;
    const int i = static_cast<int>(k - from);
    if (Roll(seed, i, 40) < share * std::clamp(0.35f + 0.9f * up, 0.0f, 1.0f)) {
      face.color = Shade(moss, 0.8f + 0.35f * Roll(seed, i, 41));
    }
  }
}

class Mason {
 public:
  Mason(const Placed& placed, float snow, BuiltParts& parts)
      : fountain_(placed.building.fountain()),
        placed_(placed),
        seed_(QuirksOf(placed.building)),
        snow_(snow),
        stone_(ColorOf(fountain_.stone())),
        moss_(ColorOf(fountain_.moss())),
        parts_(parts) {}

  void Basin() {
    const Frame& frame = placed_.frame;
    const float outer = fountain_.radius();
    const float rim = fountain_.rim();
    const float foot = placed_.foot - 0.3f;
    std::vector<Face>& faces = parts_.solid;
    const std::size_t from = faces.size();
    constexpr int kStones = 22;
    constexpr int kCourses = 2;
    const Color mortar = Shade(stone_, 0.55f);
    for (int k = 0; k < kStones; ++k) {
      const float start = kTurn * static_cast<float>(k) / kStones;
      const float stop = kTurn * static_cast<float>(k + 1) / kStones;
      AddSector(faces, frame, start, stop, outer - kWall + 0.03f, outer - 0.11f,
                foot, rim - 0.05f, mortar, mortar);
    }
    for (int course = 0; course < kCourses; ++course) {
      const float low = course == 0 ? foot : 0.02f + (rim - kCoping) * 0.5f;
      const float high = course == 0 ? (rim - kCoping) * 0.5f : rim - kCoping;
      for (int k = 0; k < kStones; ++k) {
        const int i = 40 * course + k;
        const float shift = 0.5f * static_cast<float>(course);
        const float start =
            kTurn * (static_cast<float>(k) + shift) / kStones + 0.008f;
        const float stop =
            kTurn * (static_cast<float>(k + 1) + shift) / kStones - 0.008f;
        const float out = outer - 0.1f + 0.045f * (Roll(seed_, i, 1) - 0.5f);
        AddSector(faces, frame, start, stop, outer - kWall, out, low, high,
                  Stone(stone_, seed_, i), Stone(stone_, seed_, i));
      }
    }
    Grow(faces, from, Shade(moss_, 0.86f), 0.75f * fountain_.moss_share(),
         seed_ + 1);
    // Coping, worn hollow where people sit.
    const std::size_t top = faces.size();
    constexpr int kSlabs = 15;
    float turn = 0.0f;
    for (int k = 0; k < kSlabs; ++k) {
      const float wide = kTurn / kSlabs;
      const float next = k + 1 == kSlabs
                             ? kTurn
                             : wide * (static_cast<float>(k + 1) +
                                       0.24f * (Roll(seed_, k, 3) - 0.5f));
      const float sinks = 0.035f * Roll(seed_, k, 4);
      const float out = outer + 0.05f * (Roll(seed_, k, 5) - 0.7f);
      AddSector(faces, frame, turn + 0.007f, next - 0.007f,
                outer - kWall - 0.06f, out, rim - kCoping - 0.01f, rim - sinks,
                Stone(Shade(stone_, 1.04f), seed_, 90 + k),
                Stone(Shade(stone_, 1.14f), seed_, 90 + k));
      turn = next;
    }
    Grow(faces, top, moss_, 0.34f * fountain_.moss_share(), seed_ + 2);
    Bottom(outer - kWall);
    Drifts(outer, rim);
  }

  // Bowls with a scalloped lip on a turned stem.
  void Bowls() {
    float low = kBottom;
    float girth = 0.62f;
    for (int k = 0; k < fountain_.bowls_size(); ++k) {
      const world::Fountain::Bowl& bowl = fountain_.bowls(k);
      const float under = bowl.height() - 0.34f * std::sqrt(bowl.radius());
      Stem(low, under, girth, k);
      Bowl(bowl, under, 0.62f * girth, k);
      low = bowl.height() - 0.2f;
      girth *= 0.56f;
    }
    if (fountain_.ornament() == world::Fountain::HERON) {
      const world::Fountain::Bowl& last =
          fountain_.bowls(fountain_.bowls_size() - 1);
      const float top = last.height() + 0.14f;
      Stem(low, top, girth, 9);
      Heron(top);
    }
  }

 private:
  Vector3 At(float x, float y, float z) const {
    return placed_.frame.At(x, y, z);
  }

  Vector3 Out(float turn, float far, float y) const {
    return At(far * std::cos(turn), y, far * std::sin(turn));
  }

  // Rings of small tiles under the water, and the coins on them.
  void Bottom(float inner) {
    const Color tiles = ColorOf(fountain_.tiles());
    const auto level = [&](float far) {
      return kBottom - 0.05f * (1.0f - far / inner);
    };
    constexpr int kSides = 20;
    constexpr int kRings = 3;
    for (int ring = 0; ring < kRings; ++ring) {
      const float near = inner * static_cast<float>(ring) / kRings;
      const float far = inner * static_cast<float>(ring + 1) / kRings;
      for (int k = 0; k < kSides; ++k) {
        const float from = kTurn * static_cast<float>(k) / kSides;
        const float to = kTurn * static_cast<float>(k + 1) / kSides;
        const int i = ring * kSides + k;
        const Color own = Shade(tiles, (ring % 2 == 0 ? 0.82f : 1.06f) +
                                           0.22f * Roll(seed_, i, 11));
        AddPanel(parts_.trim, Out(from, near, level(near)),
                 Out(to, near, level(near)), Out(to, far, level(far)),
                 Out(from, far, level(far)), {0.0f, 1.0f, 0.0f}, own);
      }
    }
    for (int k = 0; k < static_cast<int>(fountain_.coins()); ++k) {
      const float turn = kTurn * Roll(seed_, k, 12);
      const float far = 0.7f + (inner - 0.85f) * std::sqrt(Roll(seed_, k, 13));
      const float metal = Roll(seed_, k, 14);
      const Color own = metal < 0.5f    ? kCopper
                        : metal < 0.78f ? kSilver
                                        : kGold;
      const Vector3 at = Out(turn, far, level(far) + 0.012f);
      const float half = 0.034f + 0.016f * Roll(seed_, k, 15);
      const Frame flat = FrameAt(at, kTurn * Roll(seed_, k, 16));
      const std::vector<Vector3> rim = Around(flat, {}, half, 6, 0.0f);
      const Vector3 tips = {0.0f, 0.018f * Roll(seed_, k, 17), 0.0f};
      for (int corner = 1; corner < 5; ++corner) {
        AddFacing(parts_.fine, Vector3Add(rim[0], tips),
                  rim[static_cast<std::size_t>(corner)],
                  rim[static_cast<std::size_t>(corner) + 1],
                  Vector3Add(at, {0.0f, -1.0f, 0.0f}), own);
      }
    }
  }

  // Snow left on the coping, where nobody sat.
  void Drifts(float outer, float rim) {
    constexpr int kParts = 26;
    for (int k = 0; k < kParts; ++k) {
      if (Roll(seed_, k / 2, 21) > 0.75f * snow_) {
        continue;
      }
      const float from = kTurn * (static_cast<float>(k) + 0.02f) / kParts;
      const float to = kTurn * (static_cast<float>(k) + 0.98f) / kParts;
      const float in = outer - kWall + 0.08f + 0.08f * Roll(seed_, k, 22);
      const float out = outer - 0.08f - 0.1f * Roll(seed_, k, 23);
      AddSector(parts_.trim, placed_.frame, from, to, in, out, rim - 0.06f,
                rim + 0.035f + 0.04f * Roll(seed_, k, 24),
                Shade(kSnowWhite, 0.94f), kSnowWhite);
    }
  }

  void Stem(float low, float high, float girth, int index) {
    const std::array<float, 8> radii = {
        1.0f * girth,  0.96f * girth, 0.62f * girth, 0.5f * girth,
        0.58f * girth, 0.5f * girth,  0.46f * girth, 0.66f * girth};
    std::vector<Face>& faces = parts_.solid;
    const std::size_t from = faces.size();
    AddTurned(faces, At(0.0f, low, 0.0f), At(0.0f, high, 0.0f), radii, 8,
              placed_.frame.ahead, 1.0f, stone_);
    for (std::size_t k = from; k < faces.size(); ++k) {
      faces[k].color = Stone(stone_, seed_ + 60 + static_cast<uint32_t>(index),
                             static_cast<int>(k - from) / 2);
    }
    Grow(faces, from, moss_, 0.7f * fountain_.moss_share(),
         seed_ + 70 + static_cast<uint32_t>(index));
  }

  void Bowl(const world::Fountain::Bowl& bowl, float under, float stem,
            int index) {
    constexpr int kSides = 18;
    const float radius = bowl.radius();
    const float lip = bowl.height();
    // Outward along the underside, over the lip and down to the stem inside.
    const std::array<Vector2, 7> profile = {
        Vector2{stem, under},
        {0.5f * radius, under + 0.12f * (lip - under)},
        {0.86f * radius, under + 0.55f * (lip - under)},
        {radius, lip - 0.03f},
        {0.97f * radius, lip},
        {0.86f * radius, lip - 0.11f},
        {0.3f * radius, lip - 0.24f}};
    // The lip dips where the water runs over it.
    const auto corner = [&](std::size_t ring, int k) {
      const float turn = kTurn * static_cast<float>(k % kSides) / kSides;
      const bool edge = ring == 3 || ring == 4;
      const float lobe = k % 2 == 0 ? 1.0f : 0.0f;
      const float wear =
          0.02f *
          (Roll(seed_ + 80 + static_cast<uint32_t>(index), k % kSides, 5) -
           0.5f);
      return Out(turn,
                 profile.at(ring).x * (edge ? 0.985f + 0.03f * lobe : 1.0f),
                 profile.at(ring).y + (edge ? wear - 0.02f * lobe : 0.0f));
    };
    std::vector<Face>& faces = parts_.solid;
    const std::size_t from = faces.size();
    for (std::size_t ring = 0; ring + 1 < profile.size(); ++ring) {
      const bool inside = ring >= 4;
      const Vector2 middle =
          Vector2Lerp(profile.at(ring), profile.at(ring + 1), 0.5f);
      for (int k = 0; k < kSides; ++k) {
        const float turn = kTurn * (static_cast<float>(k) + 0.5f) / kSides;
        // A point in the stone, on the far side of the surface.
        const Vector3 within =
            inside ? Out(turn, middle.x + 0.02f, middle.y - 0.3f)
                   : Out(turn, 0.8f * middle.x, middle.y + 0.2f);
        const Color own = Stone(Shade(stone_, inside ? 0.7f : 1.02f), seed_,
                                200 + 40 * index + k / 2);
        AddFacing(faces, corner(ring, k), corner(ring, k + 1),
                  corner(ring + 1, k + 1), within, own);
        AddFacing(faces, corner(ring, k), corner(ring + 1, k + 1),
                  corner(ring + 1, k), within, own);
      }
    }
    Grow(faces, from, moss_, 0.8f * fountain_.moss_share(),
         seed_ + 90 + static_cast<uint32_t>(index));
  }

  // On one leg, 1.5 m tall, with a lantern in its beak.
  void Heron(float top) {
    const Color metal = ColorOf(fountain_.metal());
    const Color green = {96, 142, 122, 255};
    std::vector<Face>& faces = parts_.solid;
    const std::size_t from = faces.size();
    const Vector3 up = {0.0f, 1.0f, 0.0f};
    const auto turned = [&](Vector3 start, Vector3 stop,
                            std::vector<float> radii, int sides, float flat) {
      AddTurned(faces, At(start.x, top + start.y, start.z),
                At(stop.x, top + stop.y, stop.z), radii, sides, up, flat,
                metal);
    };
    turned({0.0f, -0.02f, 0.0f}, {0.0f, 0.07f, 0.0f}, {0.2f, 0.17f}, 8, 1.0f);
    turned({0.045f, 0.05f, 0.0f}, {0.04f, 0.36f, 0.03f}, {0.02f}, 5, 1.0f);
    turned({0.04f, 0.34f, 0.03f}, {0.05f, 0.7f, -0.04f},
           {0.03f, 0.022f, 0.045f}, 5, 1.0f);
    turned({-0.05f, 0.68f, -0.04f}, {-0.06f, 0.42f, 0.13f},
           {0.045f, 0.022f, 0.026f}, 5, 1.0f);
    turned({-0.06f, 0.43f, 0.13f}, {-0.05f, 0.3f, -0.1f}, {0.022f, 0.012f}, 5,
           1.0f);
    // Tail to breast.
    turned({0.0f, 0.6f, -0.5f}, {0.0f, 0.92f, 0.22f},
           {0.02f, 0.09f, 0.16f, 0.17f, 0.13f, 0.06f}, 8, 1.1f);
    for (const float side : {-1.0f, 1.0f}) {
      turned({side * 0.13f, 0.56f, -0.52f}, {side * 0.13f, 0.93f, 0.1f},
             {0.01f, 0.05f, 0.07f, 0.03f}, 6, 2.0f);
    }
    const std::array<Vector3, 6> neck = {
        Vector3{0.0f, 0.88f, 0.17f}, {0.0f, 1.0f, 0.31f},
        {0.0f, 1.13f, 0.27f},        {0.0f, 1.25f, 0.17f},
        {0.0f, 1.38f, 0.16f},        {0.0f, 1.46f, 0.25f}};
    for (std::size_t k = 0; k + 1 < neck.size(); ++k) {
      const float wide = 0.075f - 0.008f * static_cast<float>(k);
      turned(neck.at(k), neck.at(k + 1), {wide, wide - 0.006f}, 6, 1.0f);
    }
    turned({0.0f, 1.44f, 0.18f}, {0.0f, 1.46f, 0.36f},
           {0.02f, 0.052f, 0.045f, 0.02f}, 6, 0.9f);
    turned({0.0f, 1.455f, 0.33f}, {0.0f, 1.42f, 0.66f}, {0.026f, 0.006f}, 4,
           0.8f);
    turned({0.0f, 1.49f, 0.24f}, {0.0f, 1.44f, -0.06f}, {0.02f, 0.004f}, 4,
           0.6f);
    Grow(faces, from, green, 0.8f, seed_ + 95);
    // Crooked, as it hangs from the end of the beak.
    Carpenter smith(placed_.frame, seed_, 0.0f, snow_, parts_);
    AddBar(parts_.trim, At(0.0f, top + 1.43f, 0.6f),
           At(0.0f, top + 1.26f, 0.6f), 0.01f, Shade(metal, 0.7f));
    smith.Lantern({0.0f, top + 1.06f, 0.6f}, 0.24f, Shade(metal, 0.75f),
                  {232, 194, 122, 255}, 13.0f, 1.2f);
  }

  const world::Fountain& fountain_;
  const Placed& placed_;
  uint32_t seed_;
  float snow_;
  Color stone_;
  Color moss_;
  BuiltParts& parts_;
};

}  // namespace

BuiltParts BuildFountain(const Placed& placed, float snow) {
  BuiltParts parts;
  // The lantern stands over the bowls, which would keep its light in.
  parts.open = true;
  Mason mason(placed, snow, parts);
  mason.Basin();
  mason.Bowls();
  return parts;
}

FountainWater WaterOf(const std::vector<Placed>& placed) {
  FountainWater water;
  for (const Placed& building : placed) {
    if (!building.building.has_fountain()) {
      continue;
    }
    const world::Fountain& fountain = building.building.fountain();
    const auto at = [&](float y) { return building.frame.At(0.0f, y, 0.0f); };
    float inside = fountain.radius() - kWall;
    for (int k = -1; k < fountain.bowls_size(); ++k) {
      float lands = 0.0f;
      if (k + 1 < fountain.bowls_size()) {
        const world::Fountain::Bowl& next = fountain.bowls(k + 1);
        const float drop = next.height() - WaterLevel(fountain, k);
        lands = next.radius() + kSpillSpeed * std::sqrt(2.0f * drop / kPull);
        water.spills.push_back(
            {.at = at(next.height()), .radius = next.radius(), .drop = drop});
      }
      water.pools.push_back({.at = at(WaterLevel(fountain, k)),
                             .radius = inside,
                             .lands = lands});
      if (k + 1 < fountain.bowls_size()) {
        inside = 0.93f * fountain.bowls(k + 1).radius();
      }
    }
  }
  return water;
}

}  // namespace nanommo
