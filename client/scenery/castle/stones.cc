#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/shade.h"
#include "client/scenery/castle/masonry.h"

namespace nanommo {

namespace {

// Counterclockwise and convex, in meters along the face and up it.
using Outline = std::vector<Vector2>;

// What of an outline is on the left of the line from `a` to `b`.
Outline LeftOf(const Outline& outline, Vector2 a, Vector2 b) {
  const auto side = [&](Vector2 at) {
    return (b.x - a.x) * (at.y - a.y) - (b.y - a.y) * (at.x - a.x);
  };
  Outline kept;
  for (std::size_t k = 0; k < outline.size(); ++k) {
    const Vector2 here = outline[k];
    const Vector2 next = outline[(k + 1) % outline.size()];
    const float from = side(here);
    const float to = side(next);
    if (from >= 0.0f) {
      kept.push_back(here);
    }
    if ((from < 0.0f) != (to < 0.0f)) {
      kept.push_back(Vector2Lerp(here, next, from / (from - to)));
    }
  }
  return kept;
}

Vector2 MiddleOf(const Outline& outline) {
  Vector2 sum{};
  for (const Vector2& at : outline) {
    sum = Vector2Add(sum, at);
  }
  return Vector2Scale(sum, 1.0f / static_cast<float>(outline.size()));
}

struct Corners {
  Vector2 low;
  Vector2 high;
};

// The corners of the rectangle round an outline, which has a point or more.
Corners CornersOf(const Outline& outline) {
  Corners corners{.low = outline.front(), .high = outline.front()};
  for (const Vector2& at : outline) {
    corners.low = Vector2Min(corners.low, at);
    corners.high = Vector2Max(corners.high, at);
  }
  return corners;
}

// Too small to lay, or without an inside.
bool Sliver(const Outline& outline) {
  constexpr float kLeast = 0.012f;
  constexpr float kNarrow = 0.07f;
  if (outline.size() < 3) {
    return true;
  }
  float area = 0.0f;
  for (std::size_t k = 0; k < outline.size(); ++k) {
    const Vector2 a = outline[k];
    const Vector2 b = outline[(k + 1) % outline.size()];
    area += 0.5f * (a.x * b.y - b.x * a.y);
  }
  const auto [low, high] = CornersOf(outline);
  return area < kLeast || high.x - low.x < kNarrow || high.y - low.y < kNarrow;
}

// The stones of one course that are left round the gaps of a face.
//
//    ____ ______ ____
//   |____|__/   \_|__|     `Gap::Reach` leans the ends to an arch, and a sill
//   |__|___|     |__|_|    or a lintel cuts the stones across
//   |___|__|_____|_|__|
//
std::vector<Outline> Around(Outline stone, const std::vector<Gap>& gaps,
                            float low, float high) {
  constexpr float kEase = 0.03f;
  std::vector<Outline> left{std::move(stone)};
  for (const Gap& gap : gaps) {
    const float sill = gap.sill - kEase;
    const float top = gap.top + kEase;
    if (sill >= high || top <= low) {
      continue;
    }
    const float at_foot = gap.Reach(std::max(low, gap.sill)) + kEase;
    const float at_head = gap.Reach(std::min(high, gap.top)) + kEase;
    const float widest = std::max(at_foot, at_head);
    std::vector<Outline> kept;
    for (const Outline& part : left) {
      const auto [start, end] = CornersOf(part);
      if (end.x <= gap.middle - widest || start.x >= gap.middle + widest) {
        kept.push_back(part);
        continue;
      }
      kept.push_back(LeftOf(part, {gap.middle - at_foot, low},
                            {gap.middle - at_head, high}));
      kept.push_back(LeftOf(part, {gap.middle + at_head, high},
                            {gap.middle + at_foot, low}));
      const Outline between = LeftOf(
          LeftOf(part, {gap.middle - widest, high}, {gap.middle - widest, low}),
          {gap.middle + widest, low}, {gap.middle + widest, high});
      if (!gap.round && sill > low) {
        kept.push_back(LeftOf(between, {1.0f, sill}, {0.0f, sill}));
      }
      if (!gap.round && gap.spring >= gap.top && top < high) {
        kept.push_back(LeftOf(between, {0.0f, top}, {1.0f, top}));
      }
    }
    std::erase_if(kept, Sliver);
    left = std::move(kept);
  }
  std::erase_if(left, Sliver);
  return left;
}

// Knocks off a corner here and there.
Outline Worn(const Outline& outline, uint32_t seed, int nth) {
  constexpr float kChance = 0.09f;
  Outline worn;
  for (std::size_t k = 0; k < outline.size(); ++k) {
    const Vector2 at = outline[k];
    const int corner = 8 * nth + static_cast<int>(k);
    if (Dice(seed, corner, 71) > kChance) {
      worn.push_back(at);
      continue;
    }
    const auto toward = [&](Vector2 other) {
      const float length = std::max(Vector2Distance(at, other), 1e-3f);
      const float off = std::lerp(0.05f, 0.13f, Dice(seed, corner, 72));
      return Vector2Lerp(at, other, std::min(off / length, 0.4f));
    };
    worn.push_back(toward(outline[(k + outline.size() - 1) % outline.size()]));
    worn.push_back(toward(outline[(k + 1) % outline.size()]));
  }
  return worn;
}

struct Hewn {
  float proud = 0.0f;
  float bevel = 0.0f;
  Color tone = WHITE;
};

// A stone out of the mortar, with a bevel round the front.
void Lay(Masonry& masonry, const WallFrame& frame, const Outline& outline,
         const Hewn& stone) {
  constexpr float kHalfJoint = 0.014f;
  const Vector2 middle = MiddleOf(outline);
  const auto inward = [&](Vector2 at, float by) {
    const float away = std::max(Vector2Distance(at, middle), 1e-3f);
    return Vector2Lerp(at, middle, std::min(by / away, 0.6f));
  };
  std::vector<Vector3> back;
  std::vector<Vector3> front;
  for (const Vector2& at : outline) {
    const Vector2 foot = inward(at, 1.4f * kHalfJoint);
    const Vector2 head = inward(at, 1.4f * (kHalfJoint + stone.bevel));
    back.push_back(frame.At(foot.x, foot.y, 0.0f));
    front.push_back(frame.At(head.x, head.y, stone.proud));
  }
  const Vector3 heart = frame.At(middle.x, middle.y, -0.6f);
  const Skin skin{.stuff = Stuff::kStone, .tint = stone.tone};
  for (std::size_t k = 0; k < outline.size(); ++k) {
    const std::size_t next = (k + 1) % outline.size();
    const Vector3 out =
        Vector3Subtract(Vector3Lerp(back[k], front[next], 0.5f), heart);
    masonry.AddFlat(back[k], back[next], front[next], front[k], out, skin);
  }
  for (std::size_t k = 1; k + 1 < front.size(); ++k) {
    masonry.AddFlat(front[0], front[k], front[k + 1], frame.Out(middle.x),
                    skin);
  }
}

}  // namespace

void AddStones(Masonry& masonry, const WallFrame& frame, const FaceShape& shape,
               const Dressed& stones, const Skin& shade, uint32_t seed) {
  // In meters.
  constexpr float kFades = 0.9f;
  constexpr float kRoundStep = 0.6f;
  FaceShape bed = shape;
  if (frame.round()) {
    bed.step_u = std::min(bed.step_u, kRoundStep);
  }
  AddFace(masonry, frame, bed,
          {.stuff = Stuff::kStone,
           .tint = stones.mortar,
           .foot = shade.foot,
           .head = shade.head});

  float highest = shape.v1;
  for (const Vector2& point : shape.crest) {
    highest = std::max(highest, point.y);
  }
  float low = shape.v0;
  for (int course = 0; low < highest - 0.1f; ++course) {
    float high =
        low + stones.tall * std::lerp(0.8f, 1.22f, Dice(seed, course, 73));
    // The last course goes up to the top.
    if (highest - high < 0.6f * stones.tall) {
      high = highest;
    }
    float from =
        shape.u0 - stones.wide * std::lerp(0.1f, 0.9f, Dice(seed, course, 74));
    for (int k = 0; from < shape.u1; ++k) {
      const int nth = 512 * course + k;
      const float to =
          from + stones.wide * std::lerp(0.6f, 1.35f, Dice(seed, nth, 75));
      const float left = std::max(from, shape.u0);
      const float right = std::min(to, shape.u1);
      from = to;
      if (right - left < 0.1f) {
        continue;
      }
      Outline stone{{left, low}, {right, low}, {right, high}, {left, high}};
      for (std::size_t p = 0; p + 1 < shape.crest.size(); ++p) {
        stone = LeftOf(stone, shape.crest[p + 1], shape.crest[p]);
      }
      if (Sliver(stone)) {
        continue;
      }
      int piece = 0;
      for (const Outline& part :
           Around(std::move(stone), shape.gaps, low, high)) {
        const Vector2 middle = MiddleOf(part);
        const float foot = std::lerp(
            shade.foot, 1.0f, std::min((middle.y - shape.v0) / kFades, 1.0f));
        const float head =
            std::lerp(shade.head, 1.0f,
                      std::clamp((highest - middle.y) / kFades, 0.0f, 1.0f));
        Lay(masonry, frame, Worn(part, seed, 4 * nth + piece),
            {.proud = std::lerp(0.028f, 0.062f, Dice(seed, nth, 76)),
             .bevel = std::lerp(0.022f, 0.04f, Dice(seed, nth, 77)),
             .tone = Shade(stones.Tone(seed, nth), std::min(foot, head))});
        ++piece;
      }
    }
    low = high;
  }
}

}  // namespace nanommo
