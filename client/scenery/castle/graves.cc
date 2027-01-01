#include "client/scenery/castle/graves.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/shade.h"
#include "client/scenery/castle/masonry.h"
#include "client/scenery/castle/parts.h"
#include "common/content/castle.h"

namespace nanommo {

namespace {

// Meters into the wall, less than half of a partition.
constexpr float kShelfDeep = 0.44f;

Skin BoneOf(uint32_t seed, int k) {
  const float shade = 0.82f + 0.3f * Dice(seed, k, 31);
  return {.stuff = Stuff::kStone, .tint = Shade({196, 184, 154, 255}, shade)};
}

// About 0.24 m across, on its jaw.
void AddSkull(Masonry& masonry, const Quarry& quarry, Vector3 foot, float yaw,
              const Skin& bone) {
  const FittingFrame frame = FittingFrame::At(foot, yaw);
  const auto ring = [&](float y, float z, float across, float up) {
    return Ring{frame.At(0.0f, y, z), across, up};
  };
  AddLoft(masonry,
          std::vector<Ring>{ring(0.16f, -0.13f, 0.05f, 0.05f),
                            ring(0.16f, -0.07f, 0.105f, 0.095f),
                            ring(0.165f, 0.03f, 0.11f, 0.1f),
                            ring(0.15f, 0.1f, 0.075f, 0.075f)},
          7, bone);
  AddBox(masonry, frame.At(0.0f, 0.045f, 0.06f), {0.05f, 0.045f, 0.05f}, yaw,
         bone);
  for (const float side : {-1.0f, 1.0f}) {
    AddBox(masonry, frame.At(0.042f * side, 0.15f, 0.098f),
           {0.024f, 0.026f, 0.014f}, yaw, quarry.dark);
  }
}

void AddLongBone(Masonry& masonry, Vector3 from, Vector3 to, const Skin& bone) {
  const auto ring = [&](float share, float thick) {
    return Ring{Vector3Lerp(from, to, share), thick, thick};
  };
  AddLoft(masonry,
          std::vector<Ring>{ring(0.0f, 0.036f), ring(0.14f, 0.02f),
                            ring(0.86f, 0.02f), ring(1.0f, 0.036f)},
          5, bone);
}

// On its back along the shelf, with its head to the left or to the right.
void AddLaid(Masonry& masonry, const Quarry& quarry, const WallFrame& frame,
             const Gap& gap, uint32_t seed) {
  const Skin bone = BoneOf(seed, 0);
  const float side = Dice(seed, 0, 41) < 0.5f ? -1.0f : 1.0f;
  const float out = -0.5f * kShelfDeep;
  const float long_way = std::min(gap.half - 0.1f, 0.86f);
  const auto at = [&](float along, float up, float off) {
    return frame.At(gap.middle + side * along * long_way, gap.sill + up,
                    out + off);
  };
  const Vector3 face = frame.Out(gap.middle);
  AddSkull(masonry, quarry, at(-0.94f, 0.02f, 0.0f),
           std::atan2(face.x, face.z) + side * 0.5f, bone);
  for (int rib = 0; rib < 5; ++rib) {
    const float along = -0.66f + 0.1f * static_cast<float>(rib);
    const float wide =
        0.13f - 0.012f * std::abs(static_cast<float>(rib) - 1.0f);
    const Vector3 low = at(along, 0.02f, -wide);
    const Vector3 top = at(along - 0.02f, 0.17f, 0.0f);
    const Vector3 end = at(along, 0.02f, wide);
    AddBeam(masonry, low, top, 0.014f, 0.014f, bone);
    AddBeam(masonry, top, end, 0.014f, 0.014f, bone);
  }
  AddBeam(masonry, at(-0.72f, 0.06f, 0.0f), at(-0.12f, 0.05f, 0.0f), 0.025f,
          0.025f, bone);
  const Vector3 hips = at(-0.08f, 0.07f, 0.0f);
  AddBox(masonry, hips, {0.09f, 0.05f, 0.09f}, 0.0f, bone);
  for (const float leg : {-1.0f, 1.0f}) {
    AddLongBone(masonry, at(-0.04f, 0.05f, 0.08f * leg),
                at(0.44f, 0.05f, 0.09f * leg), bone);
    AddLongBone(masonry, at(0.48f, 0.05f, 0.08f * leg),
                at(0.92f, 0.04f, 0.07f * leg), bone);
    AddLongBone(masonry, at(-0.62f, 0.04f, 0.16f * leg),
                at(-0.26f, 0.04f, 0.17f * leg), bone);
  }
}

void AddUrn(Masonry& masonry, const Quarry& quarry, Vector3 foot, float tall,
            uint32_t seed) {
  Skin clay = quarry.plain;
  clay.tint = Dice(seed, 3, 51) < 0.5f ? Color{112, 74, 58, 255}
                                       : Color{88, 92, 104, 255};
  AddLathe(masonry, foot,
           std::vector<Vector2>{{0.22f * tall, 0.0f},
                                {0.2f * tall, 0.06f * tall},
                                {0.4f * tall, 0.42f * tall},
                                {0.36f * tall, 0.66f * tall},
                                {0.18f * tall, 0.82f * tall},
                                {0.26f * tall, 0.92f * tall},
                                {0.0f, tall}},
           9, false, clay);
}

// A knight in stone, with hands on a sword.
void AddEffigy(Masonry& masonry, const Quarry& quarry,
               const FittingFrame& frame, float top, float deep) {
  Skin stone = quarry.plain;
  stone.tint = Shade(quarry.trim.tint, 0.92f);
  const float head = -deep + 0.42f;
  const float feet = deep - 0.3f;
  const auto ring = [&](float x, float y, float z, float across, float up) {
    return Ring{frame.At(x, top + y, z), across, up};
  };
  AddBox(masonry, frame.At(0.0f, top + 0.05f, head), {0.24f, 0.05f, 0.17f},
         frame.yaw, stone);
  AddLoft(masonry,
          std::vector<Ring>{ring(0.0f, 0.17f, head - 0.12f, 0.06f, 0.06f),
                            ring(0.0f, 0.18f, head - 0.04f, 0.12f, 0.11f),
                            ring(0.0f, 0.18f, head + 0.08f, 0.11f, 0.11f),
                            ring(0.0f, 0.14f, head + 0.16f, 0.07f, 0.07f)},
          8, stone);
  AddLoft(masonry,
          std::vector<Ring>{ring(0.0f, 0.1f, head + 0.14f, 0.14f, 0.08f),
                            ring(0.0f, 0.12f, head + 0.3f, 0.3f, 0.13f),
                            ring(0.0f, 0.13f, head + 0.62f, 0.25f, 0.13f),
                            ring(0.0f, 0.1f, head + 0.9f, 0.26f, 0.11f),
                            ring(0.0f, 0.09f, feet - 0.1f, 0.22f, 0.09f),
                            ring(0.0f, 0.13f, feet, 0.2f, 0.14f)},
          9, stone);
  for (const float side : {-1.0f, 1.0f}) {
    AddLoft(masonry,
            std::vector<Ring>{
                ring(0.31f * side, 0.12f, head + 0.32f, 0.08f, 0.08f),
                ring(0.33f * side, 0.12f, head + 0.6f, 0.065f, 0.07f),
                ring(0.06f * side, 0.26f, head + 0.68f, 0.05f, 0.05f)},
            6, stone);
  }
  AddBeam(masonry, frame.At(0.0f, top + 0.25f, head + 0.56f),
          frame.At(0.0f, top + 0.21f, feet - 0.14f), 0.035f, 0.014f, stone);
  AddBeam(masonry, frame.At(-0.13f, top + 0.26f, head + 0.74f),
          frame.At(0.13f, top + 0.26f, head + 0.74f), 0.022f, 0.02f, stone);
}

}  // namespace

void AddTomb(Works& works, const Quarry& quarry, const CastleFitting& tomb,
             uint32_t seed) {
  const FittingFrame frame = FittingFrame::Of(tomb);
  const float w = tomb.width / 2.0f;
  const float d = tomb.depth / 2.0f;
  const float h = tomb.height - 0.28f;
  Masonry& main = works.main;
  const auto box = [&](float x, float y, float z, Vector3 half,
                       const Skin& skin) {
    AddBox(main, frame.At(x, y, z), half, frame.yaw, skin);
  };
  Skin chest = quarry.plain;
  chest.tint = Shade(quarry.stone.tint, 0.95f + 0.15f * Dice(seed, 0, 61));
  Skin panel = chest;
  panel.tint = Shade(chest.tint, 0.7f);
  box(0, 0.07f, 0, {w, 0.07f, d}, quarry.trim);
  box(0, 0.18f, 0, {w - 0.06f, 0.05f, d - 0.06f}, quarry.trim);
  const bool open = Dice(seed, 1, 61) < 0.32f;
  const float half = (h - 0.36f) / 2.0f;
  const float middle = 0.2f + half;
  if (open) {
    for (const float side : {-1.0f, 1.0f}) {
      box(side * (w - 0.16f), middle, 0, {0.06f, half, d - 0.1f}, chest);
      box(0, middle, side * (d - 0.16f), {w - 0.1f, half, 0.06f}, chest);
    }
    box(0, middle - 0.12f, 0, {w - 0.2f, half - 0.12f, d - 0.2f}, quarry.dark);
  } else {
    box(0, middle, 0, {w - 0.1f, half, d - 0.1f}, chest);
  }
  // Panels between ribs, on the long sides and at the ends.
  const int panels = std::max(2, static_cast<int>(std::lround(d / 0.42f)));
  const float wide = (d - 0.16f) / static_cast<float>(panels);
  for (const float side : {-1.0f, 1.0f}) {
    for (int k = 0; k < panels; ++k) {
      const float z = -d + 0.16f + wide * (2.0f * static_cast<float>(k) + 1.0f);
      box(side * (w - 0.1f), middle, z, {0.012f, half - 0.07f, wide - 0.07f},
          panel);
      box(side * (w - 0.09f), middle, z + wide, {0.03f, half, 0.045f},
          quarry.trim);
    }
    box(0, middle, side * (d - 0.1f), {w - 0.24f, half - 0.07f, 0.012f}, panel);
  }
  const float slid = open ? 0.34f + 0.2f * Dice(seed, 2, 61) : 0.0f;
  const float lean = open ? 0.2f : 0.0f;
  const FittingFrame lid = FittingFrame::At(
      frame.At(slid, h - 0.1f, open ? 0.12f : 0.0f), frame.yaw + lean);
  AddBox(main, lid.At(0, 0, 0), {w, 0.06f, d}, lid.yaw, quarry.trim);
  AddBox(main, lid.At(0, 0.08f, 0), {w - 0.09f, 0.03f, d - 0.09f}, lid.yaw,
         quarry.trim);
  if (Dice(seed, 3, 61) < 0.72f && !open) {
    AddEffigy(works.main, quarry, lid, 0.11f, d);
  } else {
    // A cross in relief.
    AddBox(main, lid.At(0, 0.12f, 0), {0.07f, 0.02f, 0.76f * d}, lid.yaw,
           quarry.trim);
    AddBox(main, lid.At(0, 0.12f, -0.3f * d), {0.56f * w, 0.02f, 0.07f},
           lid.yaw, quarry.trim);
  }
  if (open) {
    AddSkull(works.fine, quarry, frame.At(-0.2f, 2.0f * middle - 0.42f, -0.5f),
             frame.yaw + 0.4f, BoneOf(seed, 4));
  }
}

void AddBones(Works& works, const Quarry& quarry, const FittingFrame& frame,
              float radius, uint32_t seed) {
  const int skulls = 3 + static_cast<int>(3.0f * Dice(seed, 0, 71));
  for (int k = 0; k < skulls; ++k) {
    const float turn = 2.0f * PI * (static_cast<float>(k) + Dice(seed, k, 72)) /
                       static_cast<float>(skulls);
    const float out =
        k == 0 ? 0.0f : radius * (0.35f + 0.4f * Dice(seed, k, 73));
    AddSkull(works.main, quarry,
             frame.At(out * std::cos(turn), k == 0 ? 0.13f : 0.0f,
                      out * std::sin(turn)),
             6.28f * Dice(seed, k, 74), BoneOf(seed, k));
  }
  const int bones = 9;
  for (int k = 0; k < bones; ++k) {
    const float turn = 6.28f * Dice(seed, k, 75);
    const float x = radius * (1.4f * Dice(seed, k, 76) - 0.7f);
    const float z = radius * (1.4f * Dice(seed, k, 77) - 0.7f);
    const float up = 0.04f + 0.09f * Dice(seed, k, 78);
    const float half = 0.18f + 0.08f * Dice(seed, k, 79);
    AddLongBone(
        works.fine,
        frame.At(x - half * std::cos(turn), 0.035f, z - half * std::sin(turn)),
        frame.At(x + half * std::cos(turn), up, z + half * std::sin(turn)),
        BoneOf(seed, 20 + k));
  }
}

std::vector<Gap> NicheGaps(const WallFrame& frame,
                           const CastleFitting& niches) {
  // Meters off the face for a fitting on it.
  constexpr float kOn = 0.4f;
  constexpr float kShelfWide = 1.95f;
  const Vector3 along = frame.Along(0.0f);
  const Vector3 out = frame.Out(0.0f);
  const Vector3 from =
      Vector3Subtract({niches.x, 0.0f, niches.z}, frame.At(0.0f, 0.0f, 0.0f));
  const Place faces = WayOf(niches.facing);
  if (std::abs(Vector3DotProduct(from, out)) > kOn ||
      faces.x * out.x + faces.z * out.z < 0.9f) {
    return {};
  }
  const float middle = Vector3DotProduct(from, along);
  const int columns =
      std::max(1, static_cast<int>(std::lround(niches.width / kShelfWide)));
  const float wide = niches.width / static_cast<float>(columns);
  std::vector<Gap> gaps;
  for (int column = 0; column < columns; ++column) {
    const float u = middle - niches.width / 2.0f +
                    wide * (static_cast<float>(column) + 0.5f);
    for (const float sill : {0.32f, 1.04f, 1.76f}) {
      const float low = niches.y + sill;
      const bool top = sill > 1.5f;
      gaps.push_back({.middle = u,
                      .half = wide / 2.0f - 0.13f,
                      .sill = low,
                      .spring = low + (top ? 0.34f : 0.52f),
                      .top = low + (top ? 0.72f : 0.52f)});
    }
  }
  return gaps;
}

void AddNiche(Works& works, const Quarry& quarry, const WallFrame& frame,
              const Gap& gap, uint32_t seed) {
  Skin sides = quarry.plain;
  sides.tint = Shade(quarry.stone.tint, 0.8f);
  sides.head = 0.45f;
  AddReveal(works.main, frame, gap, gap, 0.0f, -kShelfDeep, sides);
  Skin back = quarry.plain;
  back.tint = Shade(quarry.stone.tint, 0.34f);
  AddPane(works.main, frame, gap, -kShelfDeep, back);
  const float roll = Dice(seed, 0, 81);
  const Vector3 out = frame.Out(gap.middle);
  const float yaw = std::atan2(out.x, out.z);
  if (roll < 0.42f) {
    AddLaid(works.fine, quarry, frame, gap, seed);
  } else if (roll < 0.68f) {
    const int skulls = 2 + static_cast<int>(4.0f * Dice(seed, 1, 81));
    for (int k = 0; k < skulls; ++k) {
      const float share =
          (static_cast<float>(k) + 0.5f) / static_cast<float>(skulls);
      AddSkull(works.fine, quarry,
               frame.At(gap.middle + (2.0f * share - 1.0f) * 0.86f * gap.half,
                        gap.sill, -0.2f - 0.08f * Dice(seed, k, 82)),
               yaw + 0.9f * (Dice(seed, k, 83) - 0.5f), BoneOf(seed, k));
    }
  } else if (roll < 0.86f) {
    for (const float side : {-0.45f, 0.4f}) {
      AddUrn(works.fine, quarry,
             frame.At(gap.middle + side * gap.half, gap.sill, -0.22f),
             0.34f + 0.12f * Dice(seed, side > 0.0f ? 1 : 2, 84), seed);
    }
  }
}

}  // namespace nanommo
