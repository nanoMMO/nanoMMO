#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/scenery/castle/courts.h"
#include "client/scenery/castle/masonry.h"
#include "client/scenery/castle/parts.h"
#include "common/content/castle.h"

namespace nanommo {

namespace {

// Up a wall from its foot, over so many meters of it.
void Climb(Works& works, const Quarry& quarry, const WallFrame& frame,
           float from, float to, float foot, float tall,
           const std::vector<Gap>& gaps, uint32_t seed) {
  // Stems that wander up from the foot, with leaves along them.
  const float wide = to - from;
  const int stems = std::max(3, static_cast<int>(wide * 3.6f));
  const auto covered = [&](float u, float v) {
    for (const Gap& gap : gaps) {
      if (std::abs(u - gap.middle) < gap.half + 0.12f && v > gap.sill - 0.2f &&
          v < gap.top + 0.1f) {
        return true;
      }
    }
    return false;
  };
  for (int stem = 0; stem < stems; ++stem) {
    const uint32_t own = seed + 97u * static_cast<uint32_t>(stem);
    float u = from + wide * (static_cast<float>(stem) + Dice(own, 0, 1)) /
                         static_cast<float>(stems);
    const float middle = 1.0f - std::abs(2.0f * (u - from) / wide - 1.0f);
    const float reach =
        tall * (0.3f + 0.7f * middle) * (0.45f + 0.7f * Dice(own, 0, 2));
    float v = foot;
    float lean = 0.0f;
    constexpr float kStride = 0.2f;
    for (int step = 0; v < foot + reach; ++step) {
      lean = 0.8f * lean + 1.3f * (Dice(own, step, 3) - 0.5f);
      u += lean * kStride;
      v += kStride * (1.0f - 0.4f * std::abs(lean));
      const float thin = 1.0f - 0.55f * (v - foot) / reach;
      for (int leaf = 0; leaf < 2; ++leaf) {
        const auto roll = [&](int die) {
          return Dice(own, step, 10 * leaf + die) - 0.5f;
        };
        const float at_u = u + 1.1f * roll(4) * thin;
        const float at_v = v + 0.3f * roll(5);
        if (covered(at_u, at_v)) {
          continue;
        }
        const Vector3 at =
            frame.At(at_u, at_v, 0.05f + 0.1f * (roll(6) + 0.5f));
        const Vector3 out = frame.Out(at_u);
        const Vector3 normal =
            Vector3Normalize({out.x + 0.9f * roll(7), 0.35f + 0.5f * roll(8),
                              out.z + 0.9f * roll(9)});
        const Vector3 side =
            Vector3Normalize(Vector3CrossProduct({0, 1, 0}, normal));
        const Vector3 up = Vector3CrossProduct(normal, side);
        const float size =
            (0.19f + 0.13f * (roll(3) + 0.5f)) * (0.55f + 0.45f * thin);
        Skin green = quarry.leaf;
        const float shade = 0.4f + 0.55f * (roll(2) + 0.5f);
        green.tint = Tinted(green.tint, shade);
        // A few have turned.
        if (Dice(own, step, 10 * leaf + 1) > 0.985f) {
          green.tint = {static_cast<unsigned char>(150 * shade),
                        static_cast<unsigned char>(88 * shade), 34, 255};
        }
        const auto corner = [&](float x, float y) {
          return Masonry::Corner{
              Vector3Add(at, Vector3Add(Vector3Scale(side, x * size),
                                        Vector3Scale(up, y * size))),
              normal,
              {x, y},
              green.tint};
        };
        // Half of them stay from afar.
        Masonry& to_mesh = (step + leaf) % 2 == 0 ? works.main : works.fine;
        to_mesh.Add(corner(-1.0f, 0.25f), corner(0.0f, -1.1f),
                    corner(1.0f, 0.25f), corner(0.0f, 0.8f), green.stuff);
      }
    }
  }
}

// A patch of it at most every so many meters.
constexpr float kPatch = 5.2f;

void Overgrow(Works& works, const Quarry& quarry, const WallFrame& frame,
              float length, const castle::Castle& castle, const Courts& courts,
              const std::vector<Gap>& gaps, uint32_t seed) {
  const float foot = castle.crag().height();
  const int patches = static_cast<int>(length / kPatch);
  for (int k = 0; k < patches; ++k) {
    if (Dice(seed, k, 0) >= castle.look().ivied()) {
      continue;
    }
    const float wide = 2.6f + 4.2f * Dice(seed, k, 1);
    const float middle =
        std::clamp(kPatch * (static_cast<float>(k) + Dice(seed, k, 2)),
                   0.5f * wide, length - 0.5f * wide);
    const Vector3 before = frame.At(middle, foot, 0.8f);
    const float x = before.x - castle.x();
    const float z = before.z - castle.z();
    const bool roofed = std::ranges::any_of(
        castle.cloisters(), [&](const castle::Cloister& cloister) {
          return x > cloister.in().x0() && x < cloister.in().x1() &&
                 z > cloister.in().z0() && z < cloister.in().z1();
        });
    if (!roofed && !courts.Built(before.x, before.z, 0.0f)) {
      Climb(works, quarry, frame, middle - 0.5f * wide, middle + 0.5f * wide,
            foot, 3.5f + 9.0f * Dice(seed, k, 3), gaps,
            seed + 31u * static_cast<uint32_t>(k));
    }
  }
}

}  // namespace

void AddIvy(Works& works, const Quarry& quarry, const castle::Castle& castle,
            const CastlePlan& plan) {
  const Courts courts(castle);
  uint32_t seed = 5000;
  for (const CastleWall& wall : plan.walls) {
    seed += 211;
    if (wall.kind != CastleWall::Kind::kWing &&
        wall.kind != CastleWall::Kind::kRampart) {
      continue;
    }
    std::vector<Gap> gaps;
    gaps.reserve(wall.openings.size());
    for (const CastleOpening& opening : wall.openings) {
      gaps.push_back(GapOf(opening));
    }
    Overgrow(works, quarry, FaceOf(wall, true), wall.length(), castle, courts,
             gaps, seed);
    if (wall.kind == CastleWall::Kind::kRampart) {
      Overgrow(works, quarry, FaceOf(wall, false), wall.length(), castle,
               courts, gaps, seed + 97);
    }
  }
  for (const CastleRing& ring : plan.rings) {
    seed += 211;
    std::vector<Gap> gaps;
    gaps.reserve(ring.openings.size());
    for (const CastleOpening& opening : ring.openings) {
      gaps.push_back(GapOf(opening, ring.outer));
    }
    Overgrow(works, quarry,
             WallFrame::Round({ring.x, 0.0f, ring.z}, ring.outer),
             2.0f * PI * ring.outer, castle, courts, gaps, seed);
  }
}

}  // namespace nanommo
