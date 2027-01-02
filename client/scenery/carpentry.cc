#include "client/scenery/carpentry.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/palisade.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr Color kMoss = {96, 116, 62, 255};
constexpr Color kLeaf = {74, 112, 58, 255};
constexpr Color kIce = {196, 218, 238, 255};
constexpr Color kPot = {158, 92, 62, 255};

Color Mixed(Color from, Color to, float share) {
  Color mixed = ColorLerp(from, to, std::clamp(share, 0.0f, 1.0f));
  mixed.a = from.a;
  return mixed;
}

Vector3 Along(Vector3 from, Vector3 to, float share) {
  return Vector3Lerp(from, to, share);
}

// The x and z of a place on a side.
Vector2 PlanOf(const Side& side, float u, float off) {
  const float out = side.out + off;
  switch (side.quarter % 4) {
    case 0:
      return {u, out};
    case 1:
      return {out, -u};
    case 2:
      return {-u, -out};
    default:
      return {-out, u};
  }
}

// A shape's front with the sides, whose corners go round it, without a back.
void AddRelief(std::vector<Face>& faces, std::vector<Face>& sides,
               const std::vector<Vector3>& front,
               const std::vector<Vector3>& back, Color color, Color edges) {
  Vector3 middle{};
  for (const Vector3& corner : back) {
    middle = Vector3Add(middle, corner);
  }
  middle = Vector3Scale(middle, 1.0f / static_cast<float>(back.size()));
  Vector3 ahead{};
  for (const Vector3& corner : front) {
    ahead = Vector3Add(ahead, corner);
  }
  ahead = Vector3Scale(ahead, 1.0f / static_cast<float>(front.size()));
  const Vector3 inside =
      Vector3Add(middle, Vector3Scale(Vector3Subtract(middle, ahead), 2.0f));
  for (std::size_t k = 1; k + 1 < front.size(); ++k) {
    AddFacing(faces, front[0], front[k], front[k + 1], inside, color);
  }
  const Vector3 within = Vector3Lerp(middle, ahead, 0.5f);
  for (std::size_t k = 0; k < front.size(); ++k) {
    const std::size_t next = (k + 1) % front.size();
    AddFacing(sides, front[k], front[next], back[next], within, edges);
    AddFacing(sides, front[k], back[next], back[k], within, edges);
  }
}

}  // namespace

Carpenter::Carpenter(const Frame& frame, uint32_t seed, float crooked,
                     float snow, BuiltParts& parts)
    : frame_(frame),
      seed_(seed),
      crooked_(crooked),
      snow_(snow),
      parts_(parts) {
  lean_x_ = crooked * 0.085f * (Dice(1, 90) - 0.5f);
  lean_z_ = crooked * (0.006f + 0.024f * Dice(2, 90));
  bend_x_ = crooked * 0.011f * (Dice(3, 90) - 0.5f);
  bend_z_ = crooked * 0.004f * (Dice(4, 90) - 0.5f);
  twist_ = crooked * 0.014f * (Dice(5, 90) - 0.5f);
  phase_ = 6.0f * Dice(6, 90);
}

void Carpenter::Shift(float x, float z, float yaw) {
  shift_x_ = x;
  shift_z_ = z;
  shift_yaw_ = yaw;
}

Vector3 Carpenter::At(float x, float y, float z) const {
  // Up to here nothing leans, which keeps the walls on their footprint.
  constexpr float kRooted = 0.3f;
  const float up = std::max(0.0f, y - kRooted);
  const float loose = std::min(1.0f, up / 2.0f);
  const float turn = shift_yaw_ + twist_ * up;
  const float wave = 0.05f * crooked_ * loose;
  const float turned_x = x * std::cos(turn) - z * std::sin(turn);
  const float turned_z = x * std::sin(turn) + z * std::cos(turn);
  return frame_.At(
      turned_x + shift_x_ + lean_x_ * up + bend_x_ * up * up +
          wave * std::sin(1.1f * y + 0.9f * z + phase_),
      y + 0.9f * wave * std::sin(0.8f * x + 0.6f * z + 2.3f * phase_),
      turned_z + shift_z_ + lean_z_ * up + bend_z_ * up * up +
          wave * std::sin(1.3f * y + 0.8f * x + 1.7f * phase_));
}

Vector3 Carpenter::On(const Side& side, float u, float y, float off) const {
  const Vector2 on = PlanOf(side, u, off);
  return At(on.x, y, on.y);
}

void Carpenter::Walls(float x0, float x1, float z0, float z1, float low,
                      float high, const Paint& paint) {
  const float mid_x = (x0 + x1) / 2.0f;
  const float mid_z = (z0 + z1) / 2.0f;
  const float half_x = (x1 - x0) / 2.0f;
  const float half_z = (z1 - z0) / 2.0f;
  std::vector<RoomWall> walls;
  for (int quarter = 0; quarter < 4; ++quarter) {
    const bool ends = quarter % 2 == 0;
    const Side side = {.quarter = quarter,
                       .half = ends ? half_x : half_z,
                       .out = ends ? half_z : half_x};
    walls.push_back(
        {.at =
             [this, side, mid_x, mid_z](float u, float y, float off) {
               const Vector2 on = PlanOf(side, u, off);
               return At(mid_x + on.x, y, mid_z + on.y);
             },
         .half = side.half});
  }
  const RoomShell shell(walls, false, low, high);
  for (int quarter = 0; quarter < 4; ++quarter) {
    shell.AddWall(parts_.solid, quarter, [&](float u, float y) {
      return paint(quarter, u + 0.4f, y);
    });
  }
  shell.AddFloor(parts_.solid, Shade(paint(0, 0.0f, low), 0.6f));
  shell.AddCeiling(parts_.solid, Shade(paint(0, 0.0f, high), 0.6f));
}

RoomWall Carpenter::WallOf(const Side& side, float thick,
                           std::vector<WallOpening> openings) const {
  return {.at = [this, side](float u, float y,
                             float off) { return On(side, u, y, off); },
          .half = side.half,
          .inner = side.half - thick,
          .thick = thick,
          .openings = std::move(openings)};
}

void Carpenter::Slab(std::vector<Face>& faces, const Side& side, float left,
                     float low, float right, float high, float from, float to,
                     Color color) const {
  const auto ring = [&](float off) {
    return std::vector<Vector3>{
        On(side, left, low, off), On(side, right, low, off),
        On(side, right, high, off), On(side, left, high, off)};
  };
  AddSolid(faces, ring(from), ring(to), color, color);
}

void Carpenter::Plate(std::vector<Face>& faces, const Side& side, float left,
                      float low, float right, float high, float to,
                      Color color) const {
  const auto ring = [&](float off) {
    return std::vector<Vector3>{
        On(side, left, low, off), On(side, right, low, off),
        On(side, right, high, off), On(side, left, high, off)};
  };
  AddRelief(faces, parts_.fine, ring(to), ring(-0.02f), color,
            Shade(color, 0.86f));
}

void Carpenter::Box(std::vector<Face>& faces, Vector3 low, Vector3 high,
                    Color color) const {
  Box(faces, low, high, color, color);
}

void Carpenter::Box(std::vector<Face>& faces, Vector3 low, Vector3 high,
                    Color sides, Color top) const {
  const auto ring = [&](float y) {
    return std::vector<Vector3>{At(low.x, y, low.z), At(high.x, y, low.z),
                                At(high.x, y, high.z), At(low.x, y, high.z)};
  };
  AddSolid(faces, ring(low.y), ring(high.y), sides, top);
}

void Carpenter::Timber(const Side& side, float u0, float y0, float u1, float y1,
                       float wide, Color color) {
  const float du = u1 - u0;
  const float dy = y1 - y0;
  const float length = std::hypot(du, dy);
  if (length < 0.05f) {
    return;
  }
  const int i = rolls_++;
  const float half = 0.5f * wide * (0.88f + 0.24f * Dice(i, 1));
  const float across_u = -dy / length * half;
  const float across_y = du / length * half;
  const float out = 0.05f + 0.025f * Dice(i, 2);
  const auto ring = [&](float off) {
    return std::vector<Vector3>{On(side, u0 + across_u, y0 + across_y, off),
                                On(side, u1 + across_u, y1 + across_y, off),
                                On(side, u1 - across_u, y1 - across_y, off),
                                On(side, u0 - across_u, y0 - across_y, off)};
  };
  const Color own = Shade(color, 0.84f + 0.32f * Dice(i, 3));
  AddRelief(parts_.trim, parts_.fine, ring(out), ring(-0.02f), own,
            Shade(own, 0.8f));
}

void Carpenter::Pattern(const Side& side, const Hole& panel, int pattern,
                        bool mirrored, Color color) {
  constexpr float kWide = 0.11f;
  const float left = mirrored ? panel.right : panel.left;
  const float right = mirrored ? panel.left : panel.right;
  const float middle = (left + right) / 2.0f;
  const float tall = panel.high - panel.low;
  switch (pattern % kPatterns) {
    case 0:
      Timber(side, left, panel.low, right, panel.high, kWide, color);
      Timber(side, left, panel.high, right, panel.low, kWide, color);
      break;
    case 1:
      Timber(side, left, panel.low, right, panel.high, kWide, color);
      break;
    case 2:
      Timber(side, left, panel.low, middle, panel.high, kWide, color);
      Timber(side, middle, panel.high, right, panel.low, kWide, color);
      break;
    case 3: {
      // An arc from the foot of one post to the head of the next.
      constexpr int kSegments = 4;
      const auto arc = [&](int k) {
        const float turn = kPi / 2.0f * static_cast<float>(k) / kSegments;
        return Vector2{left + (right - left) * std::sin(turn),
                       panel.low + tall * (1.0f - std::cos(turn))};
      };
      for (int k = 0; k < kSegments; ++k) {
        const Vector2 from = arc(k);
        const Vector2 to = arc(k + 1);
        Timber(side, from.x, from.y, to.x, to.y, kWide, color);
      }
      break;
    }
    case 4: {
      constexpr int kBones = 3;
      for (int k = 0; k < kBones; ++k) {
        const float low =
            panel.low + tall * static_cast<float>(k) / kBones * 0.8f;
        const float high = std::min(low + 0.42f * tall, panel.high);
        Timber(side, left, low, middle, high, 0.8f * kWide, color);
        Timber(side, middle, high, right, low, 0.8f * kWide, color);
      }
      break;
    }
    default:
      for (const float share : {0.33f, 0.67f}) {
        const float u = std::lerp(left, right, share);
        Timber(side, u, panel.low, u, panel.high, 0.9f * kWide, color);
      }
      break;
  }
}

void Carpenter::Stones(const Side& side, const Hole& wall,
                       const std::vector<Hole>& leave, Color stone,
                       float tall) {
  constexpr float kJoint = 0.016f;
  int i = 1000 * (side.quarter + 1) + rolls_;
  rolls_ += 7;
  for (float low = wall.low; low < wall.high - 0.06f;) {
    const float rise =
        std::min(tall * (0.75f + 0.5f * Dice(++i, 10)), wall.high - low);
    const float high = low + rise;
    for (float from = wall.left; from < wall.right - 0.05f;) {
      float to =
          std::min(from + tall * (1.1f + 1.3f * Dice(++i, 11)), wall.right);
      if (wall.right - to < 0.4f * tall) {
        to = wall.right;
      }
      float left = from;
      float right = to;
      from = to;
      for (const Hole& hole : leave) {
        if (hole.high < low + 0.04f || hole.low > high - 0.04f ||
            hole.right <= left || hole.left >= right) {
          continue;
        }
        if (hole.left - left > hole.right - left || hole.left <= left) {
          left = std::min(hole.right, right);
        } else {
          right = hole.left;
        }
      }
      if (right - left < 0.09f) {
        continue;
      }
      const auto corner = [&](float u, float y, int which) {
        return On(side, u + 0.016f * (Dice(i, 20 + which) - 0.5f),
                  y + 0.016f * (Dice(i, 30 + which) - 0.5f),
                  0.018f + 0.03f * Dice(i, 40 + which));
      };
      Color own = Shade(stone, 0.8f + 0.36f * Dice(i, 12));
      const float tint = Dice(i, 13);
      own = tint < 0.3f   ? Mixed(own, {150, 118, 88, 255}, 0.7f * tint)
            : tint > 0.8f ? Mixed(own, {112, 124, 140, 255}, tint - 0.7f)
                          : own;
      if (Dice(i, 14) < 0.5f - 0.5f * low) {
        own = Mixed(own, kMoss, 0.5f);
      }
      const Vector3 out =
          Vector3Subtract(On(side, left, low, 1.0f), On(side, left, low, 0.0f));
      AddPanel(parts_.fine, corner(left + kJoint, low + kJoint, 0),
               corner(right - kJoint, low + kJoint, 1),
               corner(right - kJoint, high - kJoint, 2),
               corner(left + kJoint, high - kJoint, 3), out, own);
    }
    low = high;
  }
}

void Carpenter::Quoins(const Side& side, float low, float high, Color stone) {
  constexpr float kCourse = 0.32f;
  const int courses =
      std::max(1, static_cast<int>(std::lround((high - low) / kCourse)));
  const float each = (high - low) / static_cast<float>(courses);
  for (int course = 0; course < courses; ++course) {
    const float y = low + each * static_cast<float>(course);
    // Long on one side of the corner is short on the other.
    const bool even = (course + side.quarter) % 2 == 0;
    const float wide = even ? 0.46f : 0.27f;
    const int i = rolls_++;
    const Color own = Shade(stone, 0.95f + 0.25f * Dice(i, 15));
    Plate(parts_.trim, side, side.half - wide, y + 0.012f, side.half + 0.05f,
          y + each - 0.012f, 0.05f, own);
    Plate(parts_.trim, side, -side.half - 0.05f, y + 0.012f,
          -side.half + (even ? 0.27f : 0.46f), y + each - 0.012f, 0.05f, own);
  }
  // Their backs, past the end of the wall, which show in a house cut open.
  constexpr float kBack = -0.02f;
  for (const float hand : {-1.0f, 1.0f}) {
    const float from = hand * (side.half - 0.03f);
    const float to = hand * (side.half + 0.05f);
    AddPanel(
        parts_.inside, On(side, from, low, kBack), On(side, to, low, kBack),
        On(side, to, high, kBack), On(side, from, high, kBack),
        Vector3Subtract(On(side, from, low, -1.0f), On(side, from, low, 0.0f)),
        Shade(stone, 0.9f));
  }
}

Color Carpenter::Pane(Color glass, int i) const {
  return Shade(glass, 0.7f + 0.9f * Dice(i, 16));
}

Carpenter::Glazed Carpenter::Window(const Side& side, const Glazing& glazing) {
  const int i = rolls_++;
  Color glass = glazing.glass;
  // A few rooms have nobody up.
  const bool dark = glazing.dark.value_or(Dice(i, 17) < 0.14f);
  glass.a = dark ? 255 : kLamplit;
  const float half = glazing.wide / 2.0f;
  const float left = glazing.u - half;
  const float right = glazing.u + half;
  const float low = glazing.low;
  const float high = low + glazing.tall;
  constexpr float kBar = 0.07f;
  constexpr float kFrameOut = 0.075f;
  // From the sill's top, under the glass.
  const float foot = low - 0.02f;
  const Vector3 ahead =
      Vector3Subtract(On(side, left, low, 1.0f), On(side, left, low, 0.0f));
  const auto square = [&](std::vector<Face>& faces, float x0, float y0,
                          float x1, float y1, float off, Color color,
                          bool within = false) {
    AddPanel(faces, On(side, x0, y0, off), On(side, x1, y0, off),
             On(side, x1, y1, off), On(side, x0, y1, off),
             within ? Vector3Negate(ahead) : ahead, color);
  };
  square(parts_.panes, left, foot, right, high, 0.02f, glass);
  const int columns =
      std::max(2, static_cast<int>(std::lround(glazing.wide / 0.24f)));
  const int rows =
      std::max(2, static_cast<int>(std::lround(glazing.tall / 0.27f)));
  for (int row = 0; row < rows; ++row) {
    for (int column = 0; column < columns; ++column) {
      const auto at = [&](int k, int count, float from, float to) {
        return std::lerp(from, to,
                         static_cast<float>(k) / static_cast<float>(count));
      };
      square(parts_.glass, at(column, columns, left, right),
             row == 0 ? foot : at(row, rows, low, high),
             at(column + 1, columns, left, right), at(row + 1, rows, low, high),
             0.028f, Pane(glass, 97 * i + 13 * row + column));
    }
  }
  // By corner of the arch, from the right, and by how far out of the glass.
  constexpr int kSegments = 5;
  const auto arch = [&](int k, float grow) {
    const float turn = kPi * static_cast<float>(k) / kSegments;
    return Vector2{glazing.u + (half + grow) * std::cos(turn),
                   high + (0.75f * half + grow) * std::sin(turn)};
  };
  const auto top = [&](float x) {
    for (int k = 0; glazing.arched && k < kSegments; ++k) {
      const Vector2 a = arch(k, 0.0f);
      const Vector2 b = arch(k + 1, 0.0f);
      if (x >= b.x && x <= a.x) {
        return std::lerp(a.y, b.y, (a.x - x) / (a.x - b.x));
      }
    }
    return high;
  };
  const Color lead = Shade(glazing.frame, 0.8f);
  for (int column = 1; column < columns; ++column) {
    const float x = std::lerp(
        left, right, static_cast<float>(column) / static_cast<float>(columns));
    square(parts_.fine, x - 0.014f, low, x + 0.014f, top(x), 0.045f, lead);
    square(parts_.inside, x - 0.014f, low, x + 0.014f, top(x), 0.02f, lead,
           true);
  }
  if (glazing.arched) {
    square(parts_.fine, left, high - 0.014f, right, high + 0.014f, 0.044f,
           lead);
    square(parts_.inside, left, high - 0.014f, right, high + 0.014f, 0.02f,
           lead, true);
  }
  for (int row = 1; row < rows; ++row) {
    const float y = std::lerp(
        low, high, static_cast<float>(row) / static_cast<float>(rows));
    square(parts_.fine, left, y - 0.014f, right, y + 0.014f, 0.044f, lead);
    square(parts_.inside, left, y - 0.014f, right, y + 0.014f, 0.02f, lead,
           true);
  }
  Plate(parts_.trim, side, left - kBar, low - 0.02f, left, high, kFrameOut,
        glazing.frame);
  Plate(parts_.trim, side, right, low - 0.02f, right + kBar, high, kFrameOut,
        glazing.frame);
  if (glazing.arched) {
    const Vector3 behind =
        Vector3Subtract(On(side, glazing.u, high, 0.0f), ahead);
    for (int k = 0; k < kSegments; ++k) {
      const Vector2 a = arch(k, 0.0f);
      const Vector2 b = arch(k + 1, 0.0f);
      const Vector2 c = arch(k + 1, 1.3f * kBar);
      const Vector2 e = arch(k, 1.3f * kBar);
      for (const auto& [faces, off] : {std::pair{&parts_.panes, 0.02f},
                                       std::pair{&parts_.glass, 0.028f}}) {
        AddFacing(*faces, On(side, glazing.u, high, off),
                  On(side, a.x, a.y, off), On(side, b.x, b.y, off), behind,
                  Pane(glass, 97 * i + 80 + k));
      }
      const auto ring = [&](float off) {
        return std::vector<Vector3>{
            On(side, a.x, a.y, off), On(side, b.x, b.y, off),
            On(side, c.x, c.y, off), On(side, e.x, e.y, off)};
      };
      AddRelief(parts_.trim, parts_.fine, ring(kFrameOut), ring(-0.02f),
                glazing.frame, Shade(glazing.frame, 0.85f));
    }
  } else {
    Plate(parts_.trim, side, left - kBar - 0.03f, high, right + kBar + 0.03f,
          high + 0.09f, kFrameOut + 0.02f, glazing.frame);
  }
  const float sill = 0.15f;
  Plate(parts_.trim, side, left - 0.13f, low - 0.1f, right + 0.13f, low - 0.02f,
        sill, Shade(glazing.frame, 1.1f));
  if (glazing.shutters.a > 0) {
    const float wide = 0.48f * glazing.wide;
    for (const float hand : {-1.0f, 1.0f}) {
      const float inner = glazing.u + hand * (half + kBar + 0.02f);
      const float outer = inner + hand * wide;
      const float from = std::min(inner, outer);
      const float to = std::max(inner, outer);
      Plate(parts_.trim, side, from, low, to, high, 0.05f,
            Shade(glazing.shutters, 0.9f + 0.2f * Dice(i, 18)));
      for (const float share : {0.18f, 0.78f}) {
        const float y = std::lerp(low, high, share);
        Plate(parts_.fine, side, from + 0.02f, y, to - 0.02f, y + 0.07f, 0.075f,
              Shade(glazing.shutters, 0.75f));
      }
    }
  }
  if (glazing.flowers.a > 0) {
    Slab(parts_.trim, side, left - 0.05f, low - 0.2f, right + 0.05f,
         low - 0.02f, 0.1f, 0.3f, Shade(glazing.frame, 1.25f));
    const int count = std::max(4, static_cast<int>(glazing.wide / 0.11f));
    for (int k = 0; k < count; ++k) {
      const float u =
          std::lerp(left, right,
                    (static_cast<float>(k) + 0.5f) / static_cast<float>(count));
      const float y = low + 0.03f + 0.09f * Dice(97 * i + k, 19);
      AddKnob(parts_.fine, On(side, u, y - 0.03f, 0.2f), 0.09f,
              Shade(kLeaf, 0.8f + 0.5f * Dice(97 * i + k, 20)));
      if (k % 2 == 0) {
        AddKnob(parts_.fine,
                On(side, u + 0.03f, y + 0.06f, 0.2f + 0.07f * Dice(k, 21)),
                0.05f, Shade(glazing.flowers, 0.85f + 0.3f * Dice(k, 22)));
      }
    }
  } else if (Dice(i, 23) < snow_) {
    const float thick = 0.04f + 0.05f * Dice(i, 24);
    const auto ring = [&](float y, float in) {
      return std::vector<Vector3>{
          On(side, left - 0.12f + in, y, 0.03f),
          On(side, right + 0.12f - in, y, 0.03f),
          On(side, right + 0.12f - in, y, sill + 0.01f - in),
          On(side, left - 0.12f + in, y, sill + 0.01f - in)};
    };
    AddSolid(parts_.trim, ring(low - 0.025f, 0.0f),
             ring(low - 0.02f + thick, 0.045f), Shade(kSnowWhite, 0.94f),
             kSnowWhite);
  }
  // Up to just within the frame, which hides the edge from outside.
  constexpr float kWithin = 0.006f;
  return {
      .opening = {.hole = {.left = left + kWithin,
                           .right = right - kWithin,
                           .low = low,
                           .high = high - (glazing.arched ? 0.0f : kWithin)},
                  .rise = glazing.arched ? 0.75f * half - kWithin : 0.0f,
                  .segments = kSegments,
                  .lining = Shade(glazing.frame, 0.9f)},
      .dark = dark};
}

void Carpenter::Turned(std::vector<Face>& faces, float x, float z,
                       const std::vector<Vector2>& rings, int sides,
                       Color color, Color top) const {
  const auto corner = [&](std::size_t ring, int k) {
    const float turn = 2.0f * kPi * (static_cast<float>(k % sides) + 0.5f) /
                       static_cast<float>(sides);
    return At(x + rings[ring].x * std::cos(turn), rings[ring].y,
              z + rings[ring].x * std::sin(turn));
  };
  for (std::size_t ring = 0; ring + 1 < rings.size(); ++ring) {
    const Vector3 inside =
        At(x,
           (rings[ring].y + rings[ring + 1].y) / 2.0f -
               0.3f * std::max(0.0f, rings[ring].x - rings[ring + 1].x),
           z);
    const bool last = ring + 2 == rings.size();
    for (int k = 0; k < sides; ++k) {
      const Color own = Shade(last ? top : color, k % 2 == 0 ? 1.0f : 0.94f);
      if (rings[ring].x > 0.001f) {
        AddFacing(faces, corner(ring, k), corner(ring, k + 1),
                  corner(ring + 1, k + 1), inside, own);
      }
      if (rings[ring + 1].x > 0.001f) {
        AddFacing(faces, corner(ring, k), corner(ring + 1, k + 1),
                  corner(ring + 1, k), inside, own);
      }
    }
  }
  for (const std::size_t end : {std::size_t{0}, rings.size() - 1}) {
    if (rings[end].x <= 0.001f) {
      continue;
    }
    const Vector3 middle = At(x, rings[end].y, z);
    const Vector3 inside = At(x, rings[end].y + (end == 0 ? 1.0f : -1.0f), z);
    for (int k = 0; k < sides; ++k) {
      AddFacing(faces, middle, corner(end, k), corner(end, k + 1), inside,
                end == 0 ? Shade(color, 0.7f) : top);
    }
  }
}

void Carpenter::SnowOn(Vector3 low, Vector3 high) {
  if (snow_ <= 0.0f || Dice(rolls_++, 25) > 0.3f + snow_) {
    return;
  }
  const float in =
      std::min(0.05f, 0.25f * std::min(high.x - low.x, high.z - low.z));
  const auto ring = [&](float y, float by) {
    return std::vector<Vector3>{
        At(low.x + by, y, low.z + by), At(high.x - by, y, low.z + by),
        At(high.x - by, y, high.z - by), At(low.x + by, y, high.z - by)};
  };
  AddSolid(parts_.trim, ring(low.y, 0.0f), ring(high.y, in),
           Shade(kSnowWhite, 0.94f), kSnowWhite, false);
}

void Carpenter::Lantern(Vector3 at, float size, Color iron, Color glass,
                        float reach, float strength, float drop) {
  const auto ring = [&](float half, float y) {
    return std::vector<Vector3>{
        At(at.x - half, y, at.z - half), At(at.x + half, y, at.z - half),
        At(at.x + half, y, at.z + half), At(at.x - half, y, at.z + half)};
  };
  const Vector3 hook = At(at.x, at.y + drop, at.z);
  Hung hung{.at = hook,
            .along = Vector3Normalize(
                Vector3Subtract(At(at.x, at.y + drop, at.z + 1.0f), hook))};
  std::vector<Face>& body = drop > 0.0f ? hung.faces : parts_.trim;
  std::vector<Face>& bars = drop > 0.0f ? hung.fine : parts_.fine;
  const float half = 0.5f * size;
  const float low = at.y - 0.75f * size;
  const float high = at.y + 0.75f * size;
  AddSolid(body, ring(0.8f * half, low - 0.18f * size), ring(0.95f * half, low),
           iron, iron);
  glass.a = kLamplit;
  AddSolid(body, ring(0.72f * half, low), ring(half, high), glass, glass);
  for (const float x : {-1.0f, 1.0f}) {
    for (const float z : {-1.0f, 1.0f}) {
      AddBar(bars, At(at.x + 0.74f * half * x, low, at.z + 0.74f * half * z),
             At(at.x + 1.02f * half * x, high, at.z + 1.02f * half * z),
             0.07f * size, iron);
    }
  }
  // Glazing bars: a cross on each pane, a little off center and out of square.
  for (int pane = 0; pane < 4; ++pane) {
    const auto off = [&](int die, float most) {
      return most * (2.0f * Dice(4 * rolls_ + pane, die) - 1.0f);
    };
    const auto on = [&](float across, float up) {
      const float out = std::lerp(0.74f, 1.02f, up) * half;
      const float along = across * out;
      const std::array<Vector2, 4> plan = {
          Vector2{along, out}, {out, -along}, {-along, -out}, {-out, along}};
      return At(at.x + plan.at(pane).x, std::lerp(low, high, up),
                at.z + plan.at(pane).y);
    };
    AddBar(bars, on(off(31, 0.14f), 0.0f), on(off(32, 0.14f), 1.0f),
           0.032f * size, iron);
    const float bar = 0.56f + off(33, 0.05f);
    AddBar(bars, on(-1.0f, bar + off(34, 0.035f)),
           on(1.0f, bar + off(35, 0.035f)), 0.032f * size, iron);
  }
  AddSolid(body, ring(1.35f * half, high),
           ring(0.35f * half, high + 0.55f * size), iron, iron);
  AddKnob(bars, At(at.x, high + 0.7f * size, at.z), 0.14f * size, iron);
  if (Dice(rolls_++, 26) < snow_) {
    AddSolid(body, ring(1.25f * half, high + 0.14f * size),
             ring(0.4f * half, high + 0.74f * size), Shade(kSnowWhite, 0.95f),
             kSnowWhite, false);
  }
  if (drop > 0.0f) {
    AddBar(body, At(at.x, high + 0.6f * size, at.z), hook, 0.05f * size, iron);
    parts_.lamps.push_back(std::move(hung));
  }
  if (strength > 0.0f) {
    parts_.lights.push_back(
        {.at = At(at.x, at.y, at.z), .reach = reach, .strength = strength});
  }
}

void Carpenter::Lamp(Vector3 under, float drop, float size, Color iron,
                     Color glass, const StillLight& light) {
  const float half = 0.5f * size;
  const float high = under.y - drop;
  const float low = high - 1.5f * size;
  const auto ring = [&](float reach, float y) {
    return std::vector<Vector3>{At(under.x - reach, y, under.z - reach),
                                At(under.x + reach, y, under.z - reach),
                                At(under.x + reach, y, under.z + reach),
                                At(under.x - reach, y, under.z + reach)};
  };
  AddBar(parts_.inside, At(under.x, under.y, under.z),
         At(under.x, high + 0.4f * size, under.z), 0.012f, iron);
  AddSolid(parts_.inside, ring(1.3f * half, high),
           ring(0.35f * half, high + 0.5f * size), iron, iron);
  AddSolid(parts_.inside, ring(0.72f * half, low), ring(half, high), glass,
           glass);
  AddSolid(parts_.inside, ring(0.7f * half, low - 0.16f * size),
           ring(0.92f * half, low), iron, iron);
  for (const float x : {-1.0f, 1.0f}) {
    for (const float z : {-1.0f, 1.0f}) {
      AddBar(parts_.inside,
             At(under.x + 0.74f * half * x, low, under.z + 0.74f * half * z),
             At(under.x + 1.02f * half * x, high, under.z + 1.02f * half * z),
             0.08f * size, iron);
    }
  }
  if (light.strength > 0.0f) {
    StillLight own = light;
    own.at = At(under.x, (low + high) / 2.0f, under.z);
    parts_.lights.push_back(own);
  }
}

float RoofShape::Drop(float away) const {
  const float width = span();
  const float from = 0.3f * width;
  const float past = std::max(0.0f, away - from);
  return slope * (away - 0.72f * sweep * past * past / (2.0f * (width - from)));
}

float RoofShape::Height(float r, float t) const {
  const float width = span();
  float away = std::abs(t);
  if (hipped) {
    away = std::max(away, std::abs(r) - (run() - width));
  }
  const float along_ridge = std::clamp(std::abs(r) / run(), 0.0f, 1.2f);
  const float hangs = std::max(0.0f, 1.0f - along_ridge * along_ridge) *
                      std::max(0.0f, 1.0f - away / width);
  const float kicks = hipped ? 0.0f
                             : 0.8f * sag * std::pow(along_ridge, 6.0f) *
                                   std::max(0.0f, 1.0f - 0.7f * away / width);
  return ridge() - Drop(away) - sag * hangs + kicks;
}

Vector2 RoofShape::Plan(int slope_index, float along_eaves, float up) const {
  const float width = span();
  if (!hipped) {
    const float reach = run() + 0.2f * up;
    const float side = slope_index == 0 ? 1.0f : -1.0f;
    return {std::lerp(-reach, reach, along_eaves), side * width * (1.0f - up)};
  }
  const float reach = run() - width + width * (1.0f - up);
  if (slope_index < 2) {
    const float side = slope_index == 0 ? 1.0f : -1.0f;
    return {std::lerp(-reach, reach, along_eaves), side * width * (1.0f - up)};
  }
  const float end = slope_index == 2 ? 1.0f : -1.0f;
  const float half = width * (1.0f - up);
  return {end * reach, std::lerp(-half, half, along_eaves)};
}

namespace {

// r along the ridge, t across it.
Vector3 OverPlan(const Carpenter& carpenter, const RoofShape& roof, float r,
                 float y, float t) {
  return roof.turned ? carpenter.At(t, y, r) : carpenter.At(r, y, t);
}

// Up from the boards under the tiles.
constexpr float kUpThick = 1.5f * kRoofThick;

class RoofBuilder {
 public:
  RoofBuilder(Carpenter& carpenter, const RoofShape& roof, Color tiles,
              Color boards)
      : carpenter_(carpenter),
        parts_(carpenter.parts()),
        roof_(roof),
        tiles_(tiles),
        boards_(boards),
        seed_(carpenter.seed()),
        slant_(std::hypot(roof.span(), roof.Drop(roof.span()))),
        peak_(roof.hipped ? roof.run() - roof.span() : roof.run() + 0.2f) {}

  void Build() {
    for (int slope = 0; slope < roof_.slopes(); ++slope) {
      const float eaves = Vector2Distance(roof_.Plan(slope, 0.0f, 0.0f),
                                          roof_.Plan(slope, 1.0f, 0.0f));
      AddDeck(slope, eaves);
      AddCourses(slope);
      if (carpenter_.snow() > 0.0f) {
        AddSnow(slope, eaves);
      }
    }
    AddRidge();
    if (roof_.hipped) {
      AddHips();
      return;
    }
    for (const float end : {0.0f, 1.0f}) {
      AddGableBoards(end);
      AddFinial(end);
    }
  }

 private:
  // Parts of a slope from the eaves to the ridge.
  static constexpr int kUp = 6;

  // `u` along the eaves of a slope, `v` up to the ridge, both from 0 to 1.
  Vector3 Over(int slope, float u, float v, float lift) const {
    const Vector2 plan = roof_.Plan(slope, u, v);
    return OverPlan(carpenter_, roof_, plan.x,
                    roof_.Height(plan.x, plan.y) + lift, plan.y);
  }

  static void AddQuad(std::vector<Face>& faces, Vector3 a, Vector3 b, Vector3 c,
                      Vector3 e, Vector3 away, Color color) {
    if (Vector3Distance(a, b) > 1e-4f && Vector3Distance(b, c) > 1e-4f) {
      AddFacing(faces, a, b, c, away, color);
    }
    if (Vector3Distance(c, e) > 1e-4f && Vector3Distance(e, a) > 1e-4f) {
      AddFacing(faces, a, c, e, away, color);
    }
  }

  // The boards with the ground of the tiles over them.
  void AddDeck(int slope, float eaves) {
    const int across = std::max(2, static_cast<int>(std::lround(eaves)));
    const auto share = [across](int k) {
      return static_cast<float>(k) / static_cast<float>(across);
    };
    // Straight up from the middle of the slope, and out over the eaves.
    const Vector3 inside_low = Over(slope, 0.5f, 0.5f, -3.0f);
    const Vector3 above = Over(slope, 0.5f, 0.5f, 40.0f);
    const Color under = Shade(boards_, 0.75f);
    for (int j = 0; j < kUp; ++j) {
      const float v0 = static_cast<float>(j) / kUp;
      const float v1 = static_cast<float>(j + 1) / kUp;
      for (int i = 0; i < across; ++i) {
        const float u0 = share(i);
        const float u1 = share(i + 1);
        const Color own = Shade(
            tiles_, 0.82f + 0.2f * Roll(seed_, 64 * slope + 8 * j + i, 50));
        AddQuad(parts_.solid, Over(slope, u0, v0, kUpThick),
                Over(slope, u1, v0, kUpThick), Over(slope, u1, v1, kUpThick),
                Over(slope, u0, v1, kUpThick), inside_low, own);
        AddQuad(parts_.solid, Over(slope, u0, v0, 0.0f),
                Over(slope, u1, v0, 0.0f), Over(slope, u1, v1, 0.0f),
                Over(slope, u0, v1, 0.0f), above, under);
      }
      if (!roof_.hipped) {
        for (const float end : {0.0f, 1.0f}) {
          AddQuad(parts_.solid, Over(slope, end, v0, kUpThick),
                  Over(slope, end, v1, kUpThick), Over(slope, end, v1, 0.0f),
                  Over(slope, end, v0, 0.0f), Over(slope, 0.5f, 0.5f, 0.0f),
                  Shade(boards_, 0.9f));
        }
      }
    }
    for (int i = 0; i < across; ++i) {
      AddQuad(parts_.solid, Over(slope, share(i), 0.0f, kUpThick),
              Over(slope, share(i + 1), 0.0f, kUpThick),
              Over(slope, share(i + 1), 0.0f, 0.0f),
              Over(slope, share(i), 0.0f, 0.0f), Over(slope, 0.5f, 1.0f, 0.0f),
              Shade(boards_, 0.85f));
    }
  }

  // Of tiles, each course over the one under it.
  void AddCourses(int slope) {
    const int courses = std::max(3, static_cast<int>(slant_ / 0.4f));
    for (int course = 0; course < courses; ++course) {
      const float v = static_cast<float>(course) / static_cast<float>(courses);
      const float length = Vector2Distance(roof_.Plan(slope, 0.0f, v),
                                           roof_.Plan(slope, 1.0f, v));
      const int count = std::max(1, static_cast<int>(length / 0.48f));
      float from = 0.0f;
      for (int k = 0; k < count; ++k) {
        const int i = 4096 * slope + 128 * course + k;
        const float to = k + 1 == count ? 1.0f
                                        : (static_cast<float>(k + 1) +
                                           0.4f * (Roll(seed_, i, 51) - 0.5f)) /
                                              static_cast<float>(count);
        const float gap = 0.012f / std::max(length, 0.5f);
        AddTile(slope, course, static_cast<float>(courses), from + gap,
                to - gap, i);
        from = to;
      }
    }
  }

  void AddTile(int slope, int course, float courses, float left, float right,
               int i) {
    const float v = static_cast<float>(course) / courses;
    const float low =
        std::max(course == 0 ? -0.012f
                             : v - (0.1f + 0.3f * Roll(seed_, i, 52)) / courses,
                 -0.012f);
    const float high = std::min(v + 1.08f / courses, 1.0f);
    Color own = Shade(tiles_, 0.76f + 0.42f * Roll(seed_, i, 53));
    const float tint = Roll(seed_, i, 54);
    own = tint > 0.93f   ? Mixed(own, kMoss, 0.45f)
          : tint < 0.12f ? Mixed(own, {120, 96, 84, 255}, 0.35f)
                         : own;
    const float lift = kUpThick + 0.05f + 0.035f * Roll(seed_, i, 55);
    const Vector3 a = Over(slope, left, low, lift);
    const Vector3 b = Over(slope, right, low, lift);
    AddQuad(parts_.fine, a, b, Over(slope, right, high, kUpThick + 0.02f),
            Over(slope, left, high, kUpThick + 0.02f),
            Over(slope, 0.5f, 0.5f, -3.0f), own);
    AddQuad(parts_.fine, a, b, Over(slope, right, low, kUpThick - 0.02f),
            Over(slope, left, low, kUpThick - 0.02f),
            Over(slope, 0.5f, 1.0f, 0.0f), Shade(own, 0.7f));
  }

  // In patches, with icicles along the eaves.
  void AddSnow(int slope, float eaves) {
    const int across = std::max(3, static_cast<int>(eaves / 0.42f));
    const int up = std::max(4, static_cast<int>(slant_ / 0.42f));
    const auto at = [&](int i, int j, float lift) {
      return Over(slope, static_cast<float>(i) / static_cast<float>(across),
                  static_cast<float>(j) / static_cast<float>(up), lift);
    };
    const auto deep = [&](int i, int j) {
      return SnowAt(slope, static_cast<float>(i) / static_cast<float>(across),
                    static_cast<float>(j) / static_cast<float>(up));
    };
    const auto crest = [&](int i, int j, float depth) {
      return at(i, j,
                kUpThick +
                    (depth > 0.0f ? 0.09f + 0.15f * std::sqrt(depth) : 0.015f));
    };
    for (int j = 0; j < up; ++j) {
      for (int i = 0; i < across; ++i) {
        if (j == 0) {
          AddIcicles(slope, i, across);
        }
        const std::array<float, 4> depths = {
            deep(i, j), deep(i + 1, j), deep(i + 1, j + 1), deep(i, j + 1)};
        if (*std::ranges::max_element(depths) <= 0.0f) {
          continue;
        }
        const Vector3 a = crest(i, j, depths[0]);
        const Vector3 b = crest(i + 1, j, depths[1]);
        AddQuad(parts_.trim, a, b, crest(i + 1, j + 1, depths[2]),
                crest(i, j + 1, depths[3]), Over(slope, 0.5f, 0.5f, -3.0f),
                kSnowWhite);
        if (j == 0) {
          AddQuad(parts_.trim, a, b, at(i + 1, 0, kUpThick - 0.03f),
                  at(i, 0, kUpThick - 0.03f), Over(slope, 0.5f, 1.0f, 0.0f),
                  Shade(kSnowWhite, 0.93f));
        }
      }
    }
  }

  // Depth of the snow, from 0 to 1. It slides off the eaves, and lies longest
  // under the ridge.
  float SnowAt(int slope, float u, float v) const {
    const float lot = 0.4f * (Roll(seed_, slope, 61) - 0.5f);
    const Vector2 plan = roof_.Plan(slope, u, v);
    const float patchy =
        0.7f *
            Noise(seed_ + 61, 0.55f * plan.x + 31.0f, 0.55f * plan.y + 7.0f) +
        0.4f * Noise(seed_ + 62, 1.7f * plan.x, 1.7f * plan.y + 5.0f);
    return std::clamp(2.2f * carpenter_.snow() - 1.95f + lot + 0.95f * patchy +
                          1.1f * std::sqrt(v),
                      0.0f, 1.0f);
  }

  void AddIcicles(int slope, int i, int across) {
    for (int k = 0; k < 2; ++k) {
      const int die = 4096 * slope + 8 * i + k;
      if (Roll(seed_, die, 57) > carpenter_.snow()) {
        continue;
      }
      const float u = (static_cast<float>(i) + Roll(seed_, die, 58)) /
                      static_cast<float>(across);
      const float length = 0.1f + 0.32f * Roll(seed_, die, 59);
      const Vector3 tip = Over(slope, u, 0.004f, -length);
      const Vector3 hangs = Over(slope, u, 0.004f, 0.06f);
      std::array<Vector3, 3> root;
      for (int side = 0; side < 3; ++side) {
        const float turn = 2.0f * kPi * static_cast<float>(side) / 3.0f;
        root.at(side) = {hangs.x + 0.03f * std::cos(turn), hangs.y,
                         hangs.z + 0.03f * std::sin(turn)};
      }
      for (int side = 0; side < 3; ++side) {
        AddFacing(parts_.fine, root.at(side), root.at((side + 1) % 3), tip,
                  hangs, kIce);
      }
    }
  }

  void AddRidge() {
    if (peak_ <= 0.05f) {
      return;
    }
    const int caps = std::max(1, static_cast<int>(peak_ / 0.25f));
    const auto top = [&](float share) {
      const float r = std::lerp(-peak_, peak_, share);
      return OverPlan(carpenter_, roof_, r,
                      roof_.Height(r, 0.0f) + kUpThick + 0.05f, 0.0f);
    };
    for (int k = 0; k < caps; ++k) {
      AddBar(parts_.trim, top(static_cast<float>(k) / static_cast<float>(caps)),
             top((static_cast<float>(k) + 0.96f) / static_cast<float>(caps)),
             0.1f, Shade(Cap(), 0.85f + 0.3f * Roll(seed_, k, 60)));
    }
  }

  Color Cap() const { return Shade(tiles_, 0.7f); }

  // The four edges between the slopes of a hipped roof.
  void AddHips() {
    for (const int slope : {0, 1}) {
      for (const float end : {0.0f, 1.0f}) {
        for (int j = 0; j < kUp; ++j) {
          AddBar(
              parts_.trim,
              Over(slope, end, static_cast<float>(j) / kUp, kUpThick + 0.04f),
              Over(slope, end, static_cast<float>(j + 1) / kUp,
                   kUpThick + 0.04f),
              0.075f, Cap());
        }
      }
    }
  }

  void AddGableBoards(float end) {
    const float outward = end > 0.5f ? 0.06f : -0.06f;
    for (int slope = 0; slope < 2; ++slope) {
      const auto edge = [&](float v, float lift, float out) {
        const Vector2 plan = roof_.Plan(slope, end, v);
        return OverPlan(carpenter_, roof_, plan.x + out,
                        roof_.Height(plan.x, plan.y) + lift, plan.y);
      };
      for (int j = 0; j < kUp; ++j) {
        const float v0 = static_cast<float>(j) / kUp;
        const float v1 = static_cast<float>(j + 1) / kUp;
        const auto ring = [&](float out) {
          return std::vector<Vector3>{
              edge(v0, kUpThick + 0.05f, out), edge(v1, kUpThick + 0.05f, out),
              edge(v1, -0.17f, out), edge(v0, -0.17f, out)};
        };
        AddSolid(parts_.trim, ring(-0.2f * outward), ring(outward), boards_,
                 Shade(boards_, 1.12f));
      }
    }
  }

  void AddFinial(float end) {
    const float r = end > 0.5f ? peak_ : -peak_;
    const float y = roof_.Height(r, 0.0f) + kUpThick;
    const Vector3 foot = OverPlan(carpenter_, roof_, r, y - 0.55f, 0.0f);
    const Vector3 tip = OverPlan(carpenter_, roof_, r, y + 0.6f, 0.0f);
    AddBar(parts_.trim, foot, tip, 0.045f, boards_);
    AddKnob(parts_.trim, Along(foot, tip, 0.78f), 0.09f, boards_);
    AddKnob(parts_.fine, tip, 0.06f, Shade(boards_, 1.2f));
  }

  const Carpenter& carpenter_;
  BuiltParts& parts_;
  const RoofShape& roof_;
  Color tiles_;
  Color boards_;
  uint32_t seed_;
  // From the eaves to the ridge, in meters.
  float slant_;
  // Half the length of the ridge.
  float peak_;
};

}  // namespace

void AddRoof(Carpenter& carpenter, const RoofShape& roof, Color tiles,
             Color boards) {
  RoofBuilder(carpenter, roof, tiles, boards).Build();
}

void AddGables(Carpenter& carpenter, const RoofShape& roof, Color walls,
               const std::vector<WallOpening>& openings) {
  constexpr int kAcross = 8;
  constexpr int kAlong = 4;
  std::vector<Face>& faces = carpenter.parts().solid;
  const float low = roof.top - 0.12f;
  const auto r_at = [&](int k) {
    return std::lerp(-roof.along, roof.along, static_cast<float>(k) / kAlong);
  };
  const auto top = [&](float r, float t) { return roof.Height(r, t) + 0.03f; };
  std::vector<float> share;
  share.reserve(kAcross + 1);
  for (int k = 0; k <= kAcross; ++k) {
    share.push_back(
        std::lerp(-roof.across, roof.across, static_cast<float>(k) / kAcross));
  }
  std::vector<float> across;
  for (const int quarter : roof.turned ? std::array{0, 2} : std::array{1, 3}) {
    const float end = quarter < 2 ? roof.along : -roof.along;
    const RoomWall wall = carpenter.WallOf(
        {.quarter = quarter, .half = roof.across, .out = roof.along}, 0.0f,
        openings);
    const WallSheet sheet(
        wall, share, [low](float) { return low; },
        [&](float u) { return top(end, u); }, false);
    sheet.AddTo(faces, 0.0f, 1.0f, [&](float u, float) {
      return Shade(
          walls,
          0.95f + 0.07f * carpenter.Dice(
                              16 * quarter + static_cast<int>(u + 9.0f), 63));
    });
    // The same from both ends, as the openings are in their middle.
    across = sheet.Across();
  }
  const auto high = [&](int along, float t) {
    return OverPlan(carpenter, roof, r_at(along), top(r_at(along), t), t);
  };
  const auto base = [&](int along, float t) {
    return OverPlan(carpenter, roof, r_at(along), low, t);
  };
  const Vector3 middle = OverPlan(carpenter, roof, 0.0f, roof.top + 0.3f, 0.0f);
  const Vector3 far_up = OverPlan(carpenter, roof, 0.0f, 100.0f, 0.0f);
  const Vector3 far_down = OverPlan(carpenter, roof, 0.0f, -100.0f, 0.0f);
  for (int i = 0; i < kAlong; ++i) {
    for (std::size_t j = 0; j + 1 < across.size(); ++j) {
      const float t = across[j];
      const float next = across[j + 1];
      AddFacing(faces, high(i, t), high(i + 1, t), high(i + 1, next), far_down,
                walls);
      AddFacing(faces, high(i, t), high(i + 1, next), high(i, next), far_down,
                walls);
      AddFacing(faces, base(i, t), base(i + 1, t), base(i + 1, next), far_up,
                walls);
      AddFacing(faces, base(i, t), base(i + 1, next), base(i, next), far_up,
                walls);
    }
    for (const float t : {across.front(), across.back()}) {
      AddFacing(faces, base(i, t), base(i + 1, t), high(i + 1, t), middle,
                walls);
      AddFacing(faces, base(i, t), high(i + 1, t), high(i, t), middle, walls);
    }
  }
}

void AddDormer(Carpenter& carpenter, const RoofShape& roof, float r, float side,
               float wide, Color walls, Color beams, Color tiles, Color glass,
               Color inside) {
  BuiltParts& parts = carpenter.parts();
  const float front = roof.across - 0.12f;
  const float half = wide / 2.0f;
  const float low = roof.Height(r, front) - 0.15f;
  const float eaves = low + 0.95f + 0.25f * wide;
  const float peak = eaves + 1.35f * half;
  // Back to where the roof is as high as the little ridge.
  float back = front;
  while (back > 0.05f && roof.Height(r, back) < peak + 0.05f) {
    back -= 0.05f;
  }
  back = std::max(0.02f, back - 0.1f);
  const auto at = [&](float across, float y, float away) {
    return OverPlan(carpenter, roof, r + across, y, side * away);
  };
  for (const float hand : {-1.0f, 1.0f}) {
    constexpr float kOut = 0.16f;
    const float reach = half + 0.17f;
    const float down = peak - (peak - eaves) * reach / half;
    const auto plank = [&](float away, float lift) {
      return std::vector<Vector3>{at(0.0f, peak + lift, away),
                                  at(hand * reach, down + lift, away),
                                  at(hand * reach, down + lift + 0.09f, away),
                                  at(0.0f, peak + lift + 0.11f, away)};
    };
    AddSolid(parts.solid, plank(back, 0.0f), plank(front + kOut, 0.0f),
             Shade(tiles, hand > 0.0f ? 0.95f : 0.88f), Shade(beams, 1.05f));
    constexpr int kRows = 3;
    for (int row = 0; row < kRows; ++row) {
      const float from = static_cast<float>(row) / kRows;
      const float to = static_cast<float>(row + 1) / kRows;
      const int count = std::max(2, static_cast<int>((front - back) / 0.45f));
      for (int k = 0; k < count; ++k) {
        const auto tile = [&](float share, float along, float lift) {
          return at(hand * reach * share, std::lerp(peak, down, share) + lift,
                    std::lerp(back, front + kOut, along));
        };
        const float a = static_cast<float>(k) / static_cast<float>(count);
        const float b = static_cast<float>(k + 1) / static_cast<float>(count);
        AddPanel(
            parts.fine, tile(from, a, 0.125f), tile(from, b, 0.125f),
            tile(to, b, 0.17f), tile(to, a, 0.17f),
            Vector3Subtract(at(hand, peak + 1.0f, front),
                            at(0.0f, peak, front)),
            Shade(tiles, 0.78f + 0.4f * carpenter.Dice(
                                            64 * row + k +
                                                static_cast<int>(100.0f * r),
                                            64)));
      }
    }
    if (carpenter.snow() > 0.25f) {
      const auto drift = [&](float away, float lift, float in) {
        return std::vector<Vector3>{
            at(0.0f, peak + 0.1f, away - in),
            at(hand * reach * 0.8f, std::lerp(peak, down, 0.8f) + 0.1f,
               away - in),
            at(hand * reach * 0.76f, std::lerp(peak, down, 0.76f) + lift,
               away - in),
            at(0.0f, peak + lift + 0.05f, away - in)};
      };
      AddSolid(parts.trim, drift(back, 0.24f, 0.0f),
               drift(front + kOut, 0.22f, 0.06f), kSnowWhite,
               Shade(kSnowWhite, 0.95f));
    }
  }
  AddBar(parts.trim, at(0.0f, peak + 0.14f, back),
         at(0.0f, peak + 0.14f, front + 0.2f), 0.06f, Shade(tiles, 0.7f));
  // The front of the dormer, as another side.
  const int quarter =
      roof.turned ? (side > 0.0f ? 1 : 3) : (side > 0.0f ? 0 : 2);
  // How a side's u runs against r.
  const float sign =
      roof.turned ? (side > 0.0f ? -1.0f : 1.0f) : (side > 0.0f ? 1.0f : -1.0f);
  const Side face = {.quarter = quarter, .half = half, .out = front};
  const float u = sign * r;
  for (const float hand : {-1.0f, 1.0f}) {
    carpenter.Timber(face, u + hand * (half - 0.05f), low,
                     u + hand * (half - 0.05f), eaves, 0.1f, beams);
    carpenter.Timber(face, u + hand * (half + 0.1f), eaves - 0.12f, u,
                     peak + 0.02f, 0.11f, beams);
  }
  carpenter.Timber(face, u - half, eaves - 0.02f, u + half, eaves - 0.02f, 0.1f,
                   beams);
  const auto [opening, dark] =
      carpenter.Window(face, {.u = u,
                              .low = low + 0.42f,
                              .wide = wide - 0.42f,
                              .tall = eaves - low - 0.6f,
                              .glass = glass,
                              .frame = beams});
  // The roof goes on under it, and leaves this much behind the glass.
  constexpr float kDeep = 0.2f;
  const RoomWall wall = {
      .at = [&](float across, float y,
                float off) { return carpenter.On(face, u + across, y, off); },
      .half = half,
      .openings = {{.hole = {.left = opening.hole.left - u,
                             .right = opening.hole.right - u,
                             .low = opening.hole.low,
                             .high = opening.hole.high},
                    .lining = opening.lining}}};
  const std::array<float, 2> ends = {-half, half};
  const WallSheet sheet(
      wall, ends, [&](float) { return low; }, [&](float) { return eaves; },
      false);
  const PanelPaint paint = [&](float, float) { return walls; };
  sheet.AddTo(parts.solid, 0.0f, 1.0f, paint);
  const float deep = front - back;
  const Vector3 middle = wall.at(0.0f, (low + eaves) / 2.0f, -deep / 2.0f);
  const std::vector<float> across = sheet.Across();
  const Vector3 last = wall.at(-half, low, -deep);
  for (std::size_t k = 0; k + 1 < across.size(); ++k) {
    AddFacing(parts.solid, wall.at(0.0f, peak, 0.0f),
              wall.at(across[k], eaves, 0.0f),
              wall.at(across[k + 1], eaves, 0.0f), middle, walls);
    AddFacing(parts.solid, last, wall.at(across[k], low, 0.0f),
              wall.at(across[k + 1], low, 0.0f), middle, walls);
  }
  AddFacing(parts.solid, last, wall.at(half, low, 0.0f),
            wall.at(half, low, -deep), middle, walls);
  const std::array<Vector2, 5> round = {Vector2{half, low},
                                        {half, eaves},
                                        {0.0f, peak},
                                        {-half, eaves},
                                        {-half, low}};
  for (std::size_t k = 0; k + 1 < round.size(); ++k) {
    const Vector2 from = round.at(k);
    const Vector2 to = round.at(k + 1);
    AddFacing(parts.solid, wall.at(from.x, from.y, 0.0f),
              wall.at(to.x, to.y, 0.0f), wall.at(to.x, to.y, -deep), middle,
              walls);
    AddFacing(parts.solid, wall.at(from.x, from.y, 0.0f),
              wall.at(to.x, to.y, -deep), wall.at(from.x, from.y, -deep),
              middle, walls);
    AddFacing(parts.solid, last, wall.at(from.x, from.y, -deep),
              wall.at(to.x, to.y, -deep), middle, walls);
  }
  AddNiche(parts.inside, wall, wall.openings.front(), kDeep, inside);
  if (!dark) {
    parts.lights.push_back({.at = wall.at(0.0f, opening.hole.high, -0.05f),
                            .reach = 2.5f,
                            .strength = 0.8f,
                            .indoors = true,
                            .walls_alone = true});
  }
}

void AddChimney(Carpenter& carpenter, const RoofShape& roof, float r, float t,
                float over, Color stone, int index) {
  BuiltParts& parts = carpenter.parts();
  const float low = roof.Height(r, t) - 0.5f;
  const float high = roof.ridge() + over;
  const float crooked = carpenter.crooked();
  constexpr float kEach = 0.5f;
  const int count =
      std::max(2, static_cast<int>(std::lround((high - low) / kEach)));
  const auto dice = [&](int k, int die) {
    return carpenter.Dice(64 * index + k, 70 + die);
  };
  float x = r;
  float z = t;
  float half = 0.36f + 0.06f * dice(0, 0);
  float yaw = 0.3f * crooked * (dice(0, 1) - 0.5f);
  const auto ring = [&](float mid_x, float mid_z, float turn, float reach,
                        float y) {
    std::vector<Vector3> corners;
    for (int k = 0; k < 4; ++k) {
      const float angle =
          turn + kPi / 4.0f + kPi / 2.0f * static_cast<float>(k);
      corners.push_back(OverPlan(
          carpenter, roof,
          mid_x + reach * std::numbers::sqrt2_v<float> * std::cos(angle), y,
          mid_z + reach * std::numbers::sqrt2_v<float> * std::sin(angle)));
    }
    return corners;
  };
  std::vector<Vector3> below = ring(x, z, yaw, half, low);
  const float each = (high - low) / static_cast<float>(count);
  const float bow = crooked * 0.16f * (dice(1, 1) - 0.5f);
  for (int k = 0; k < count; ++k) {
    const float y = low + each * static_cast<float>(k + 1);
    x += bow + 0.1f * crooked * (dice(k, 2) - 0.5f);
    z += 0.1f * crooked * (dice(k, 3) - 0.5f);
    yaw += 0.16f * crooked * (dice(k, 4) - 0.5f);
    half *= 0.975f;
    const std::vector<Vector3> above = ring(x, z, yaw, half, y);
    const Color own = Shade(stone, 0.85f + 0.2f * dice(k, 5));
    AddSolid(parts.solid, below, above, own, own);
    const Vector3 middle =
        Vector3Scale(Vector3Add(Vector3Add(above[0], above[2]),
                                Vector3Add(below[0], below[2])),
                     0.25f);
    for (int face = 0; face < 4; ++face) {
      const int next = (face + 1) % 4;
      const Vector3 out = Vector3Normalize(Vector3Subtract(
          Vector3Scale(Vector3Add(below[face], above[next]), 0.5f), middle));
      constexpr int kRows = 2;
      for (int row = 0; row < kRows; ++row) {
        const float split = 0.3f + 0.4f * dice(16 * k + 4 * row + face, 6);
        for (const auto& [from, to] : {std::pair{0.02f, split - 0.02f},
                                       std::pair{split + 0.02f, 0.98f}}) {
          const auto at = [&](float across, float up) {
            return Vector3Add(
                Along(Along(below[face], below[next], across),
                      Along(above[face], above[next], across), up),
                Vector3Scale(out, 0.02f));
          };
          const float up0 = (static_cast<float>(row) + 0.05f) / kRows;
          const float up1 = (static_cast<float>(row) + 0.95f) / kRows;
          AddPanel(parts.fine, at(from, up0), at(to, up0), at(to, up1),
                   at(from, up1), out,
                   Shade(stone, 0.82f + 0.4f * dice(32 * k + 8 * row + face +
                                                        (from > 0.1f ? 128 : 0),
                                                    7)));
        }
      }
    }
    below = above;
  }
  AddSolid(parts.solid, ring(x, z, yaw, half + 0.05f, high - 0.02f),
           ring(x, z, yaw, half + 0.1f, high + 0.12f), Shade(stone, 0.8f),
           Shade(stone, 0.95f));
  const int pots = dice(0, 8) < 0.45f ? 1 : 2;
  for (int k = 0; k < pots; ++k) {
    const float aside = pots == 1 ? 0.0f : (k == 0 ? -0.17f : 0.17f);
    const float px = x + aside * std::cos(yaw);
    const float pz = z + aside * std::sin(yaw);
    const float tall = 0.32f + 0.3f * dice(k, 9);
    const Vector3 foot = OverPlan(carpenter, roof, px, high + 0.1f, pz);
    const Vector3 lip = OverPlan(
        carpenter, roof, px + 0.12f * crooked * (dice(k, 10) - 0.5f),
        high + 0.12f + tall, pz + 0.12f * crooked * (dice(k, 11) - 0.5f));
    AddBar(parts.trim, foot, lip, 0.11f,
           Shade(kPot, 0.9f + 0.2f * dice(k, 12)));
    AddBar(parts.trim, Along(foot, lip, 0.86f), Along(foot, lip, 1.06f), 0.14f,
           Shade(kPot, 0.8f));
    if (k == 0) {
      parts.smoke.push_back(Along(foot, lip, 1.15f));
    }
  }
  if (carpenter.snow() > 0.2f) {
    AddSolid(parts.trim, ring(x, z, yaw, half + 0.09f, high + 0.11f),
             ring(x, z, yaw, half + 0.02f, high + 0.21f),
             Shade(kSnowWhite, 0.94f), kSnowWhite, false);
  }
}

WallOpening AddBay(Carpenter& carpenter, const Side& side, const Bay& bay) {
  BuiltParts& parts = carpenter.parts();
  const float half = bay.wide / 2.0f;
  const float cut = std::min(0.75f * bay.out, 0.3f * bay.wide);
  // Corners on the plan, along the wall and out from it, grown by `grow`.
  const auto plan = [&](float grow) {
    return std::array<Vector2, 4>{Vector2{bay.u - half - grow, -0.03f},
                                  {bay.u - half + cut - grow, bay.out + grow},
                                  {bay.u + half - cut + grow, bay.out + grow},
                                  {bay.u + half + grow, -0.03f}};
  };
  const auto ring = [&](float y, float grow) {
    std::vector<Vector3> corners;
    for (const Vector2& corner : plan(grow)) {
      corners.push_back(carpenter.On(side, corner.x, y, corner.y));
    }
    return corners;
  };
  Color glass = bay.glass;
  glass.a = bay.dark ? 255 : kLamplit;
  const Color paint = bay.paint;
  AddSolid(parts.solid, ring(bay.low, bay.hung ? -0.02f : 0.0f),
           ring(bay.sill, 0.0f), paint, Shade(paint, 1.1f));
  AddSolid(parts.solid, ring(bay.head, 0.03f), ring(bay.high, 0.06f), paint,
           Shade(paint, 1.1f));
  AddSolid(parts.trim, ring(bay.sill - 0.05f, 0.06f),
           ring(bay.sill + 0.03f, 0.06f), Shade(paint, 1.2f),
           Shade(paint, 1.2f));
  // A skirt of tiles from the head up to the wall.
  std::vector<Vector3> up;
  for (const float hand : {-1.0f, -0.6f, 0.6f, 1.0f}) {
    up.push_back(carpenter.On(side, bay.u + 0.9f * hand * half,
                              bay.high + 0.28f + 0.5f * bay.out,
                              std::abs(hand) < 0.9f ? 0.04f : -0.03f));
  }
  AddSolid(parts.solid, ring(bay.high - 0.01f, 0.13f), up,
           Shade(bay.tiles, 0.95f), bay.tiles);
  if (carpenter.snow() > 0.3f) {
    std::vector<Vector3> crest;
    crest.reserve(up.size());
    std::vector<Vector3> foot = ring(bay.high + 0.05f, 0.1f);
    for (std::size_t k = 0; k < up.size(); ++k) {
      crest.push_back(
          Vector3Add(Along(foot[k], up[k], 0.75f), {0.0f, 0.12f, 0.0f}));
    }
    AddSolid(parts.trim, foot, crest, kSnowWhite, kSnowWhite, false);
  }
  const std::array<Vector2, 4> corners = plan(-0.02f);
  for (int face = 0; face < 3; ++face) {
    const Vector2 from = corners.at(face);
    const Vector2 to = corners.at(face + 1);
    const float length = Vector2Distance(from, to);
    const Vector2 way = Vector2Scale(Vector2Subtract(to, from), 1.0f / length);
    const Vector2 out = {-way.y, way.x};
    const auto at = [&](float along, float y, float off) {
      return carpenter.On(side, from.x + way.x * along + out.x * off, y,
                          from.y + way.y * along + out.y * off);
    };
    const Vector3 outward =
        Vector3Subtract(at(0.0f, bay.sill, 1.0f), at(0.0f, bay.sill, 0.0f));
    const int columns =
        std::max(2, static_cast<int>(std::lround(length / 0.26f)));
    const int rows = std::max(
        2, static_cast<int>(std::lround((bay.head - bay.sill) / 0.29f)));
    const auto x_at = [&](int k) {
      return length * static_cast<float>(k) / static_cast<float>(columns);
    };
    const auto y_at = [&](int k) {
      return std::lerp(bay.sill, bay.head,
                       static_cast<float>(k) / static_cast<float>(rows));
    };
    const auto flat = [&](std::vector<Face>& faces, float x0, float y0,
                          float x1, float y1, float off, Color color) {
      AddPanel(faces, at(x0, y0, off), at(x1, y0, off), at(x1, y1, off),
               at(x0, y1, off),
               &faces == &parts.inside ? Vector3Negate(outward) : outward,
               color);
    };
    flat(parts.panes, 0.0f, bay.sill, length, bay.head, 0.0f, glass);
    for (int row = 0; row < rows; ++row) {
      for (int column = 0; column < columns; ++column) {
        flat(parts.glass, x_at(column), y_at(row), x_at(column + 1),
             y_at(row + 1), 0.01f,
             carpenter.Pane(glass, 512 * face + 32 * row + column +
                                       static_cast<int>(100.0f * bay.sill)));
      }
    }
    // In lengths of a meter at most, which follow the bend of the glass.
    const int tall =
        std::max(1, static_cast<int>(std::ceil(bay.head - bay.sill)));
    const int wide = std::max(1, static_cast<int>(std::ceil(length)));
    for (int k = 0; k < tall; ++k) {
      const auto y = [&](int at) {
        return std::lerp(bay.sill, bay.head,
                         static_cast<float>(at) / static_cast<float>(tall));
      };
      for (int column = 1; column < columns; ++column) {
        for (std::vector<Face>* faces : {&parts.fine, &parts.inside}) {
          flat(*faces, x_at(column) - 0.017f, y(k), x_at(column) + 0.017f,
               y(k + 1), faces == &parts.fine ? 0.026f : 0.0f, paint);
        }
      }
    }
    for (int k = 0; k < wide; ++k) {
      const float each = length / static_cast<float>(wide);
      for (int row = 1; row < rows; ++row) {
        for (std::vector<Face>* faces : {&parts.fine, &parts.inside}) {
          flat(*faces, each * static_cast<float>(k), y_at(row) - 0.017f,
               each * static_cast<float>(k + 1), y_at(row) + 0.017f,
               faces == &parts.fine ? 0.025f : 0.001f, paint);
        }
      }
    }
    AddBar(parts.trim, at(0.0f, bay.low, 0.0f), at(0.0f, bay.high, 0.0f), 0.05f,
           Shade(paint, 0.9f));
    AddBar(parts.trim, at(length, bay.low, 0.0f), at(length, bay.high, 0.0f),
           0.05f, Shade(paint, 0.9f));
    if (!bay.hung && face == 1) {
      const int panels = std::max(1, static_cast<int>(length / 0.6f));
      for (int k = 0; k < panels; ++k) {
        const float x0 = length * (static_cast<float>(k) + 0.12f) /
                         static_cast<float>(panels);
        const float x1 = length * (static_cast<float>(k) + 0.88f) /
                         static_cast<float>(panels);
        flat(parts.fine, x0, bay.low + 0.12f, x1, bay.sill - 0.14f, 0.045f,
             Shade(paint, 1.25f));
      }
    }
  }
  if (bay.hung) {
    std::vector<Vector3> foot;
    for (const float hand : {-1.0f, -0.7f, 0.7f, 1.0f}) {
      foot.push_back(carpenter.On(side, bay.u + 0.35f * hand * half,
                                  bay.low - 0.75f,
                                  std::abs(hand) < 0.9f ? 0.05f : -0.03f));
    }
    AddSolid(parts.solid, foot, ring(bay.low + 0.01f, -0.02f),
             Shade(paint, 0.8f), paint);
  }
  if (!bay.dark) {
    parts.lights.push_back(
        {.at = carpenter.On(side, bay.u, std::lerp(bay.sill, bay.head, 0.4f),
                            bay.out + 0.55f),
         .reach = bay.hung ? 4.0f : 5.5f,
         .strength = bay.hung ? 0.35f : 0.75f});
  }
  // Narrower than the bay, whose glass and posts end in the wall.
  constexpr float kWithin = 0.07f;
  return {.hole = {.left = bay.u - half + kWithin,
                   .right = bay.u + half - kWithin,
                   .low = bay.sill + 0.03f,
                   .high = bay.head - 0.02f},
          .lining = Shade(paint, 0.95f)};
}

void AddBracket(Carpenter& carpenter, const Side& side, float u, float top,
                float reach, float tall, Color wood) {
  constexpr int kSegments = 3;
  constexpr float kHalf = 0.065f;
  std::vector<Face>& faces = carpenter.parts().fine;
  const auto curve = [&](int k) {
    const float turn = kPi / 2.0f * static_cast<float>(k) / kSegments;
    return Vector2{0.09f + (reach - 0.09f) * (1.0f - std::cos(turn)),
                   top - tall + (tall - 0.09f) * std::sin(turn)};
  };
  for (int k = 0; k < kSegments; ++k) {
    const Vector2 from = curve(k);
    const Vector2 to = curve(k + 1);
    const auto ring = [&](float aside) {
      return std::vector<Vector3>{carpenter.On(side, u + aside, from.y, -0.02f),
                                  carpenter.On(side, u + aside, from.y, from.x),
                                  carpenter.On(side, u + aside, to.y, to.x),
                                  carpenter.On(side, u + aside, to.y, -0.02f)};
    };
    AddSolid(faces, ring(-kHalf), ring(kHalf), wood, wood);
  }
  const auto cap = [&](float aside) {
    return std::vector<Vector3>{
        carpenter.On(side, u + aside, top - 0.09f, -0.02f),
        carpenter.On(side, u + aside, top - 0.09f, reach),
        carpenter.On(side, u + aside, top, reach),
        carpenter.On(side, u + aside, top, -0.02f)};
  };
  AddSolid(faces, cap(-kHalf), cap(kHalf), Shade(wood, 1.1f),
           Shade(wood, 1.1f));
}

namespace {

// Silhouettes in a square a meter across, y up from the middle. A sign can
// have more than one, each a convex outline in one color.
struct Carved {
  std::vector<Vector2> outline;
  Color color;
  /// How much thicker it is than the first.
  float proud = 0.0f;
};

constexpr Color kGilt = {226, 178, 74, 255};
constexpr Color kSteel = {176, 186, 198, 255};
constexpr Color kLeather = {142, 84, 48, 255};
constexpr Color kCrust = {206, 142, 72, 255};
constexpr Color kScales = {112, 158, 176, 255};
constexpr Color kVial = {96, 178, 132, 255};
constexpr Color kPaper = {238, 226, 196, 255};
constexpr Color kCover = {132, 48, 52, 255};
constexpr Color kFoam = {244, 240, 226, 255};
constexpr Color kSacking = {190, 164, 118, 255};

std::vector<Vector2> Disc(Vector2 at, float wide, float tall, int sides,
                          float turn = 0.0f) {
  std::vector<Vector2> round;
  for (int k = 0; k < sides; ++k) {
    const float angle =
        2.0f * kPi * static_cast<float>(k) / static_cast<float>(sides);
    const float x = wide * std::cos(angle);
    const float y = tall * std::sin(angle);
    round.push_back({at.x + x * std::cos(turn) - y * std::sin(turn),
                     at.y + x * std::sin(turn) + y * std::cos(turn)});
  }
  return round;
}

std::vector<Carved> Carving(world::Trade trade) {
  switch (trade) {
    case world::TRADE_SWORD:
      return {{{{-0.07f, 0.12f},
                {0.07f, 0.12f},
                {0.06f, -0.4f},
                {0.0f, -0.52f},
                {-0.06f, -0.4f}},
               kSteel},
              {{{-0.27f, 0.1f}, {0.27f, 0.1f}, {0.3f, 0.19f}, {-0.3f, 0.19f}},
               kGilt,
               0.03f},
              {{{-0.045f, 0.18f},
                {0.045f, 0.18f},
                {0.045f, 0.38f},
                {-0.045f, 0.38f}},
               kLeather,
               0.01f},
              {Disc({0.0f, 0.43f}, 0.08f, 0.08f, 8), kGilt, 0.03f}};
    case world::TRADE_POTION:
      return {
          {Disc({0.0f, -0.17f}, 0.32f, 0.3f, 12), kVial},
          {{{-0.09f, 0.08f}, {0.09f, 0.08f}, {0.08f, 0.33f}, {-0.08f, 0.33f}},
           kVial,
           -0.01f},
          {{{-0.14f, 0.3f}, {0.14f, 0.3f}, {0.14f, 0.37f}, {-0.14f, 0.37f}},
           kGilt,
           0.03f},
          {{{-0.075f, 0.36f}, {0.075f, 0.36f}, {0.1f, 0.5f}, {-0.1f, 0.5f}},
           kLeather,
           0.0f},
          {{{-0.27f, -0.2f},
            {0.27f, -0.14f},
            {0.2f, -0.39f},
            {0.0f, -0.47f},
            {-0.2f, -0.39f}},
           {188, 74, 134, 255},
           0.02f}};
    case world::TRADE_BOOT:
      return {
          {{{-0.16f, -0.18f}, {0.14f, -0.18f}, {0.12f, 0.44f}, {-0.18f, 0.44f}},
           kLeather},
          {{{-0.17f, -0.36f},
            {0.36f, -0.36f},
            {0.38f, -0.26f},
            {0.26f, -0.13f},
            {0.1f, -0.06f},
            {-0.16f, -0.12f}},
           kLeather,
           0.005f},
          {{{-0.21f, 0.34f}, {0.15f, 0.34f}, {0.15f, 0.46f}, {-0.21f, 0.46f}},
           kGilt,
           0.03f},
          {{{-0.19f, -0.44f}, {0.4f, -0.44f}, {0.4f, -0.35f}, {-0.19f, -0.35f}},
           {70, 44, 30, 255},
           0.02f}};
    case world::TRADE_LOAF:
      return {
          {Disc({0.0f, 0.0f}, 0.46f, 0.24f, 14, 0.35f), kCrust},
          {{{-0.27f, -0.12f}, {-0.2f, -0.16f}, {-0.2f, 0.1f}, {-0.28f, 0.08f}},
           kPaper,
           0.03f},
          {{{-0.06f, -0.12f}, {0.02f, -0.12f}, {0.01f, 0.19f}, {-0.07f, 0.16f}},
           kPaper,
           0.03f},
          {{{0.16f, -0.02f}, {0.24f, 0.02f}, {0.22f, 0.26f}, {0.14f, 0.24f}},
           kPaper,
           0.03f}};
    case world::TRADE_FISH:
      return {
          {Disc({-0.06f, 0.0f}, 0.38f, 0.19f, 14), kScales},
          {{{0.24f, 0.0f}, {0.48f, -0.22f}, {0.42f, 0.0f}, {0.48f, 0.22f}},
           kGilt,
           -0.005f},
          {{{-0.14f, 0.15f}, {0.14f, 0.13f}, {0.1f, 0.3f}}, kGilt, -0.005f},
          {{{-0.08f, -0.15f}, {0.1f, -0.14f}, {0.08f, -0.28f}}, kGilt, -0.005f},
          {Disc({-0.28f, 0.05f}, 0.04f, 0.04f, 6), {30, 30, 36, 255}, 0.025f}};
    case world::TRADE_BOOK:
      return {
          {{{-0.46f, -0.3f}, {0.0f, -0.36f}, {0.0f, 0.24f}, {-0.46f, 0.32f}},
           kCover},
          {{{0.0f, -0.36f}, {0.46f, -0.3f}, {0.46f, 0.32f}, {0.0f, 0.24f}},
           kCover},
          {{{-0.41f, -0.24f},
            {-0.02f, -0.3f},
            {-0.02f, 0.27f},
            {-0.41f, 0.33f}},
           kPaper,
           0.02f},
          {{{0.02f, -0.3f}, {0.41f, -0.24f}, {0.41f, 0.33f}, {0.02f, 0.27f}},
           kPaper,
           0.02f},
          {{{0.1f, -0.4f}, {0.18f, -0.4f}, {0.18f, 0.29f}, {0.1f, 0.28f}},
           kGilt,
           0.03f}};
    case world::TRADE_TANKARD:
      return {
          {{{-0.24f, -0.36f}, {0.18f, -0.36f}, {0.15f, 0.2f}, {-0.21f, 0.2f}},
           kCrust},
          {{{0.15f, 0.1f}, {0.36f, 0.08f}, {0.36f, -0.0f}, {0.15f, 0.02f}},
           kGilt,
           0.0f},
          {{{0.3f, 0.08f}, {0.38f, 0.08f}, {0.36f, -0.2f}, {0.28f, -0.2f}},
           kGilt,
           0.0f},
          {{{0.15f, -0.16f}, {0.36f, -0.14f}, {0.34f, -0.23f}, {0.16f, -0.25f}},
           kGilt,
           0.0f},
          {{{-0.25f, -0.28f}, {0.19f, -0.28f}, {0.19f, -0.2f}, {-0.25f, -0.2f}},
           kGilt,
           0.025f},
          {{{-0.23f, 0.02f}, {0.17f, 0.02f}, {0.17f, 0.1f}, {-0.23f, 0.1f}},
           kGilt,
           0.025f},
          {Disc({-0.14f, 0.24f}, 0.13f, 0.12f, 8), kFoam, 0.02f},
          {Disc({0.07f, 0.26f}, 0.14f, 0.13f, 8), kFoam, 0.03f},
          {Disc({-0.03f, 0.34f}, 0.12f, 0.1f, 8), kFoam, 0.025f}};
    case world::TRADE_SACK:
      return {
          {{{-0.3f, -0.38f},
            {0.3f, -0.38f},
            {0.36f, -0.12f},
            {0.2f, 0.18f},
            {-0.2f, 0.18f},
            {-0.36f, -0.12f}},
           kSacking},
          {{{-0.16f, 0.14f}, {0.16f, 0.14f}, {0.13f, 0.22f}, {-0.13f, 0.22f}},
           kLeather,
           0.03f},
          {{{-0.13f, 0.21f}, {0.13f, 0.21f}, {0.24f, 0.42f}, {-0.24f, 0.42f}},
           kSacking,
           0.0f},
          {Disc({0.0f, -0.14f}, 0.13f, 0.13f, 10), kGilt, 0.03f}};
    case world::TRADE_HAMMER:
      return {
          {{{-0.05f, -0.48f}, {0.05f, -0.48f}, {0.05f, 0.24f}, {-0.05f, 0.24f}},
           kLeather},
          {{{-0.3f, 0.14f},
            {0.18f, 0.14f},
            {0.34f, 0.24f},
            {0.18f, 0.4f},
            {-0.3f, 0.4f}},
           kSteel,
           0.03f},
          {{{-0.34f, 0.12f}, {-0.26f, 0.12f}, {-0.26f, 0.42f}, {-0.34f, 0.42f}},
           kGilt,
           0.04f}};
    default:
      return {};
  }
}

}  // namespace

void AddSign(Carpenter& carpenter, const Side& side, float u, float y,
             world::Trade trade, Color iron) {
  const std::vector<Carved> carved = Carving(trade);
  if (carved.empty()) {
    return;
  }
  BuiltParts& parts = carpenter.parts();
  constexpr float kArm = 1.35f;
  constexpr float kSize = 1.05f;
  const float middle = 0.3f + kSize / 2.0f;
  const auto at = [&](float out, float up) {
    return carpenter.On(side, u, y + up, out);
  };
  AddBar(parts.trim, at(-0.02f, 0.0f), at(kArm, 0.0f), 0.03f, iron);
  AddBar(parts.trim, at(0.0f, 0.45f), at(0.0f, -0.35f), 0.035f, iron);
  // The scroll under the arm.
  constexpr int kTurns = 7;
  const auto scroll = [&](int k) {
    const float turn = 0.5f * kPi + 1.6f * kPi * static_cast<float>(k) / kTurns;
    const float reach = 0.3f * (1.0f - 0.09f * static_cast<float>(k));
    return at(0.34f + reach * std::cos(turn),
              -0.0f + 0.0f * reach + 0.3f + reach * std::sin(turn));
  };
  for (int k = 0; k < kTurns; ++k) {
    AddBar(parts.fine, scroll(k), scroll(k + 1), 0.018f, iron);
  }
  AddBar(parts.fine, at(0.02f, 0.42f), at(kArm - 0.05f, 0.02f), 0.016f, iron);
  Hung sign{.at = at(middle, -0.02f),
            .along = Vector3Normalize(
                Vector3Subtract(at(kArm, 0.0f), at(0.0f, 0.0f)))};
  const Vector3 across = Vector3Normalize(Vector3Subtract(
      carpenter.On(side, u + 1.0f, y, middle), at(middle, 0.0f)));
  constexpr float kDown = 0.14f;
  for (const float link : {-0.2f, 0.2f}) {
    AddBar(sign.faces, at(middle + link, 0.0f),
           at(middle + link, -kDown - 0.1f), 0.014f, iron);
  }
  // A dark board behind the shape, for it to show against a pale wall.
  const std::vector<Vector2> board = {
      {-0.5f, -0.42f}, {-0.36f, -0.56f}, {0.36f, -0.56f}, {0.5f, -0.42f},
      {0.5f, 0.42f},   {0.36f, 0.54f},   {-0.36f, 0.54f}, {-0.5f, 0.42f}};
  const auto slab = [&](const std::vector<Vector2>& outline, float half,
                        Color color) {
    const auto ring = [&](float aside) {
      std::vector<Vector3> corners;
      corners.reserve(outline.size());
      for (const Vector2& corner : outline) {
        corners.push_back(Vector3Add(at(middle + 0.86f * kSize * corner.x,
                                        -kDown - kSize * (0.54f - corner.y)),
                                     Vector3Scale(across, aside)));
      }
      return corners;
    };
    AddSolid(sign.faces, ring(-half), ring(half), color, color);
  };
  slab(board, 0.022f, {52, 40, 34, kWood});
  std::vector<Vector2> rim = board;
  for (Vector2& corner : rim) {
    corner = Vector2Scale(corner, 1.0f);
  }
  for (std::size_t k = 0; k < rim.size(); ++k) {
    const Vector2 from = rim[k];
    const Vector2 to = rim[(k + 1) % rim.size()];
    const auto on = [&](Vector2 corner) {
      return at(middle + 0.86f * kSize * corner.x,
                -kDown - kSize * (0.54f - corner.y));
    };
    AddBar(sign.faces, on(from), on(to), 0.035f, kGilt);
  }
  for (const Carved& shape : carved) {
    std::vector<Vector2> outline = shape.outline;
    for (Vector2& corner : outline) {
      corner = Vector2Scale(corner, 0.88f);
    }
    slab(outline, 0.05f + shape.proud, shape.color);
  }
  if (carpenter.snow() > 0.3f) {
    AddBar(sign.faces, at(middle - 0.33f, -kDown + 0.03f),
           at(middle + 0.33f, -kDown + 0.03f), 0.045f, kSnowWhite);
  }
  parts.signs.push_back(std::move(sign));
}

}  // namespace nanommo
