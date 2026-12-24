#include "client/scenery/crossing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/scenery/arch.h"
#include "client/scenery/basalt.h"
#include "client/scenery/paving.h"
#include "client/scenery/rocks.h"
#include "client/scenery/shapes.h"
#include "common/content/crossing.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// Meters.
constexpr float kMedallion = 2.1f;
constexpr float kPathHalf = 0.95f;
constexpr float kJoint = 0.035f;
constexpr float kSlab = 1.25f;
constexpr int kSteps = 3;

constexpr Color kIron{58, 54, 58, 255};
constexpr Color kBronze{150, 116, 66, 255};

using Outline = std::vector<Vector2>;

// Edge of a convex area, whose inside is on the side of `out` below 0.
struct Edge {
  Vector2 at{};
  Vector2 out{};

  float Past(Vector2 point) const {
    return Vector2DotProduct(Vector2Subtract(point, at), out);
  }
};

// Sutherland and Hodgman's clipping. Keeps the side with sign * Past() below 0.
Outline Cut(const Outline& outline, const Edge& edge, float sign) {
  Outline kept;
  for (std::size_t k = 0; k < outline.size(); ++k) {
    const Vector2 from = outline[k];
    const Vector2 to = outline[(k + 1) % outline.size()];
    const float a = sign * edge.Past(from);
    const float b = sign * edge.Past(to);
    if (a <= 0.0f) {
      kept.push_back(from);
    }
    if ((a < 0.0f && b > 0.0f) || (a > 0.0f && b < 0.0f)) {
      kept.push_back(Vector2Lerp(from, to, a / (a - b)));
    }
  }
  return kept;
}

float AreaOf(const Outline& outline) {
  float twice = 0.0f;
  for (std::size_t k = 0; k < outline.size(); ++k) {
    const Vector2 from = outline[k];
    const Vector2 to = outline[(k + 1) % outline.size()];
    twice += from.x * to.y - to.x * from.y;
  }
  return 0.5f * std::abs(twice);
}

// Convex pieces of the outline outside a convex area.
std::vector<Outline> Outside(const Outline& outline,
                             const std::vector<Edge>& area) {
  std::vector<Outline> pieces;
  Outline left = outline;
  for (const Edge& edge : area) {
    if (Outline piece = Cut(left, edge, -1.0f); piece.size() >= 3) {
      pieces.push_back(std::move(piece));
    }
    left = Cut(left, edge, 1.0f);
    if (left.size() < 3) {
      break;
    }
  }
  if (left.size() < 3 || AreaOf(left) < 1e-3f) {
    return {outline};
  }
  return pieces;
}

Vector2 MiddleOf(const Outline& outline) {
  Vector2 sum{};
  for (const Vector2 corner : outline) {
    sum = Vector2Add(sum, corner);
  }
  return Vector2Scale(sum, 1.0f / static_cast<float>(outline.size()));
}

// From a frame's meters to the land's. The frame mirrors x and z, which turns
// the faces inside out.
void AddPlaced(std::vector<Face>& faces, const std::vector<Face>& local,
               const Frame& frame) {
  const auto at = [&](Vector3 point) {
    return frame.At(point.x, point.y, point.z);
  };
  for (const Face& face : local) {
    faces.push_back({.a = at(face.a),
                     .b = at(face.c),
                     .c = at(face.b),
                     .color = face.color});
  }
}

class Builder {
 public:
  Builder(const Terrain& terrain, const world::Land& own)
      : terrain_(terrain),
        own_(own),
        crossing_(own.crossing()),
        middle_{crossing_.x(), crossing_.z()},
        half_(crossing_.across() / 2.0f),
        seed_(crossing_.seed()),
        stone_(ColorOf(crossing_.stone())),
        joint_(ColorOf(crossing_.joint())),
        moss_(ColorOf(crossing_.moss())) {
    for (const world::Gate& gate : own.gates()) {
      if (AtCrossing(crossing_, gate)) {
        gates_.push_back(&gate);
        const GateAxes axes = AxesOf(crossing_, gate);
        yards_.push_back(Square(axes, kGateYard, -kGateYard, kGateYard));
        const float out =
            std::hypot(gate.x() - middle_.x, gate.z() - middle_.y);
        paths_.push_back(Square(axes, kPathHalf, kMedallion - out, -kGateYard));
      }
    }
  }

  CrossingScene Build() {
    Bed();
    Medallion();
    Rings();
    Paths();
    Steps();
    Growth();
    for (const Taper& taper : TapersOf(own_)) {
      Raise(taper);
    }
    for (const world::Gate* gate : gates_) {
      Mark(*gate);
    }
    for (const world::Signpost& post : crossing_.signposts()) {
      Raise(post);
    }
    for (auto& [cell, raised] : ground_) {
      scene_.pieces.push_back(std::move(raised));
    }
    return std::move(scene_);
  }

 private:
  static std::vector<Edge> Square(const GateAxes& axes, float half_across,
                                  float near, float far) {
    const Vector2 across{std::cos(axes.yaw), std::sin(axes.yaw)};
    const Vector2 out{std::sin(axes.yaw), -std::cos(axes.yaw)};
    const auto edge = [&](Vector2 way, float reach) {
      return Edge{.at = {axes.x + reach * way.x, axes.z + reach * way.y},
                  .out = way};
    };
    return {edge(across, half_across), edge(Vector2Negate(across), half_across),
            edge(out, far), edge(Vector2Negate(out), -near)};
  }

  float Dice(int i, int die) const { return Roll(seed_, i, die); }

  Vector2 On(float yaw, float out) const {
    return {middle_.x + out * std::sin(yaw), middle_.y - out * std::cos(yaw)};
  }

  BuiltParts& PatchAt(Vector2 at) {
    const std::pair<int, int> cell = {
        static_cast<int>(std::floor(at.x / kPatch)),
        static_cast<int>(std::floor(at.y / kPatch))};
    Raised& raised = ground_[cell];
    raised.at = {(static_cast<float>(cell.first) + 0.5f) * kPatch,
                 crossing_.height(),
                 (static_cast<float>(cell.second) + 0.5f) * kPatch};
    return raised.parts;
  }

  BuiltParts& Standing(Vector3 at) {
    scene_.pieces.push_back({.at = at, .stands = true});
    return scene_.pieces.back().parts;
  }

  // Color of the soil in the joints, seen between the slabs and from afar.
  void Bed() {
    constexpr int kSides = 48;
    const float y = crossing_.height() - 0.045f;
    const Color far = ColorLerp(joint_, stone_, 0.25f);
    for (int k = 0; k < kSides; ++k) {
      const auto rim = [&](int side) {
        const Vector2 at =
            On(2.0f * kPi * static_cast<float>(side) / kSides, half_ + 0.1f);
        return Vector3{at.x, y, at.y};
      };
      const Vector3 from = rim(k);
      AddFacing(PatchAt({from.x, from.z}).solid, {middle_.x, y, middle_.y},
                from, rim(k + 1), {middle_.x, y - 1.0f, middle_.y}, far);
    }
  }

  Color Weathered(Color color, int i) const {
    Color own = Shade(color, 0.86f + 0.26f * Dice(i, 5));
    const float tint = Dice(i, 6);
    if (tint < 0.14f) {
      own = ColorLerp(own, {150, 124, 98, 255}, 0.3f);
    } else if (tint > 0.88f) {
      own = ColorLerp(own, {104, 110, 124, 255}, 0.3f);
    }
    return own;
  }

  void Slab(const Outline& outline, Color color, float lift = 0.0f) {
    if (outline.size() < 3 || AreaOf(outline) < 0.05f) {
      return;
    }
    const int i = slabs_++;
    const Vector2 middle = MiddleOf(outline);
    const float tilt_x = 0.02f * (Dice(i, 2) - 0.5f);
    const float tilt_z = 0.02f * (Dice(i, 3) - 0.5f);
    const float top = crossing_.height() + lift - 0.012f * Dice(i, 4);
    std::vector<Vector3> low;
    std::vector<Vector3> high;
    for (const Vector2 corner : outline) {
      const Vector2 in = Vector2Subtract(middle, corner);
      const float reach = std::max(Vector2Length(in), 0.01f);
      const Vector2 at = Vector2Add(
          corner, Vector2Scale(in, std::min(kJoint / reach * 1.4f, 0.4f)));
      low.push_back({at.x, top - 0.1f, at.y});
      high.push_back(
          {at.x, top + tilt_x * (at.x - middle.x) + tilt_z * (at.y - middle.y),
           at.y});
    }
    const Color own = Weathered(color, i);
    AddSolid(PatchAt(middle).trim, low, high, Shade(own, 0.62f), own, false);
  }

  Outline Wedge(float from, float to, float near, float far) const {
    Outline outline;
    const int parts =
        std::max(1, static_cast<int>(std::ceil((to - from) / 0.22f)));
    for (int k = 0; k <= parts; ++k) {
      outline.push_back(
          On(std::lerp(from, to, static_cast<float>(k) / parts), far));
    }
    for (int k = parts; k >= 0; --k) {
      outline.push_back(
          On(std::lerp(from, to, static_cast<float>(k) / parts), near));
    }
    return outline;
  }

  // Points to each gate with a wedge in the color of its path.
  void Medallion() {
    constexpr int kWedges = 16;
    Slab(Wedge(0.0f, 2.0f * kPi, 0.0f, 0.5f), kBronze, 0.012f);
    for (int k = 0; k < kWedges; ++k) {
      const float turn = 2.0f * kPi / kWedges;
      const float yaw = turn * static_cast<float>(k);
      Color color = Shade(stone_, k % 2 == 0 ? 1.08f : 0.86f);
      for (const world::Gate* gate : gates_) {
        const float apart = std::abs(
            std::remainder(AxesOf(crossing_, *gate).yaw - yaw, 2.0f * kPi));
        if (apart < 0.6f * turn) {
          color = ColorOf(gate->inlay());
        }
      }
      Slab(Wedge(yaw - turn / 2.0f, yaw + turn / 2.0f, 0.55f, kMedallion),
           color, 0.006f);
    }
  }

  void Rings() {
    float near = kMedallion;
    for (int ring = 0; near < half_ - 0.2f; ++ring) {
      float far = near + 0.85f + 0.4f * Dice(ring, 20);
      if (half_ - far < 0.7f) {
        far = half_;
      }
      const int count = std::max(
          8, static_cast<int>(std::lround(kPi * (near + far) / kSlab)));
      const float turn = 2.0f * kPi / static_cast<float>(count);
      const float start = turn * Dice(ring, 21);
      // The rim and every fourth ring are laid in darker stone.
      const bool band = ring % 4 == 2 || far == half_;
      std::vector<float> seams;
      seams.reserve(count + 1);
      for (int k = 0; k < count; ++k) {
        seams.push_back(start +
                        turn * (static_cast<float>(k) +
                                0.3f * (Dice(64 * ring + k, 22) - 0.5f)));
      }
      seams.push_back(seams.front() + 2.0f * kPi);
      for (int k = 0; k < count; ++k) {
        std::vector<Outline> pieces = {
            Wedge(seams[k], seams[k + 1], near, far)};
        for (const std::vector<std::vector<Edge>>* areas : {&yards_, &paths_}) {
          for (const std::vector<Edge>& area : *areas) {
            std::vector<Outline> left;
            for (const Outline& piece : pieces) {
              std::ranges::move(Outside(piece, area), std::back_inserter(left));
            }
            pieces = std::move(left);
          }
        }
        for (const Outline& piece : pieces) {
          Slab(piece, Shade(stone_, band ? 0.84f : 1.0f));
        }
      }
      near = far;
    }
  }

  // The path to each gate, and the border round its steps.
  void Paths() {
    for (const world::Gate* gate : gates_) {
      const GateAxes axes = AxesOf(crossing_, *gate);
      const Color inlay = ColorOf(gate->inlay());
      const auto block = [&](float left, float right, float near, float far,
                             Color color) {
        Outline outline;
        for (const auto& [across, out] : {std::pair(left, near),
                                          {right, near},
                                          {right, far},
                                          {left, far}}) {
          const Place at = axes.At(across, out);
          outline.push_back({at.x, at.z});
        }
        Slab(outline, color, 0.004f);
      };
      const float from =
          kMedallion - std::hypot(gate->x() - middle_.x, gate->z() - middle_.y);
      const int rows = std::max(
          1, static_cast<int>(std::lround((-kGateYard - from) / 0.72f)));
      const float deep = (-kGateYard - from) / static_cast<float>(rows);
      for (int row = 0; row < rows; ++row) {
        const float near = from + deep * static_cast<float>(row);
        const float seam =
            (row % 2 == 0 ? 0.32f : -0.32f) + 0.1f * (Dice(row, 24) - 0.5f);
        block(-kPathHalf, seam, near, near + deep, inlay);
        block(seam, kPathHalf, near, near + deep, inlay);
      }
      constexpr int kBlocks = 8;
      constexpr float kIn = 3.5f;
      const float wide = 2.0f * kGateYard / kBlocks;
      for (int k = 0; k < kBlocks; ++k) {
        const float left = wide * static_cast<float>(k) - kGateYard;
        const float right = left + wide;
        const Color own = k % 2 == 0 ? inlay : ColorLerp(inlay, stone_, 0.55f);
        block(left, right, -kGateYard, -kIn, own);
        block(left, right, kIn, kGateYard, own);
        if (k > 0 && k + 1 < kBlocks) {
          block(-kGateYard, -kIn, left, right, own);
          block(kIn, kGateYard, left, right, own);
        }
      }
    }
  }

  // Courses down to the slope. The terrain has a corner each two meters, which
  // the treads stay above.
  void Steps() {
    const float deep = kCrossingSteps / kSteps;
    const float rise = kCrossingRise / kSteps;
    for (int step = 0; step < kSteps; ++step) {
      const float near = half_ + deep * static_cast<float>(step);
      const float far = near + deep + 0.08f;
      const int count = static_cast<int>(kPi * (near + far) / 1.5f);
      const float turn = 2.0f * kPi / static_cast<float>(count);
      const float start = turn * Dice(step, 30);
      const float ideal =
          crossing_.height() - rise * static_cast<float>(step + 1);
      for (int k = 0; k < count; ++k) {
        const int i = 500 + 128 * step + k;
        const auto seam = [&](int at) {
          return start +
                 turn *
                     (static_cast<float>(at) +
                      0.36f * (Dice(500 + 128 * step + at % count, 31) - 0.5f));
        };
        const float gap = 0.03f / near;
        const float from = seam(k) + gap;
        const float to =
            (k + 1 == count ? 2.0f * kPi : 0.0f) + seam(k + 1) - gap;
        const Vector2 middle = On((from + to) / 2.0f, (near + far) / 2.0f);
        const float ground = terrain_.Height(middle.x, middle.y);
        const float worn = Dice(i, 32);
        const float top = std::max(ideal, ground + 0.03f) - 0.05f * worn * worn;
        const float slump = 0.07f * (Dice(i, 33) - 0.5f);
        const float out = 0.1f * (Dice(i, 34) - 0.4f);
        std::vector<Vector3> low;
        std::vector<Vector3> high;
        for (const auto& [yaw, reach, side] : {std::tuple(from, near, -1.0f),
                                               {to, near, 1.0f},
                                               {to, far + out, 1.0f},
                                               {from, far + out, -1.0f}}) {
          const Vector2 at = On(yaw, reach);
          low.push_back({at.x, ground - 0.6f, at.y});
          high.push_back({at.x, top + side * slump * 0.5f, at.y});
        }
        Color own = Weathered(Shade(stone_, 0.95f), i);
        if (Dice(i, 35) < 0.22f + 0.1f * static_cast<float>(step)) {
          own = ColorLerp(own, moss_, 0.4f + 0.3f * Dice(i, 36));
        }
        AddSolid(PatchAt(middle).solid, low, high, Shade(own, 0.8f), own,
                 false);
      }
    }
  }

  // Moss and grass in the joints, thicker to the rim where nobody walks.
  void Growth() {
    constexpr int kTufts = 150;
    for (int k = 0; k < kTufts; ++k) {
      const float yaw = 2.0f * kPi * Dice(k, 40);
      const float out = half_ * std::sqrt(0.2f + 0.8f * Dice(k, 41));
      const Vector2 at = On(yaw, out);
      const auto in = [&](const std::vector<Edge>& area) {
        return std::ranges::all_of(
            area, [&](const Edge& edge) { return edge.Past(at) < 0.1f; });
      };
      if (std::ranges::any_of(yards_, in) || std::ranges::any_of(paths_, in) ||
          Dice(k, 42) > 1.2f * out / half_ - 0.2f) {
        continue;
      }
      BuiltParts& parts = PatchAt(at);
      const Color green = Shade(moss_, 0.85f + 0.4f * Dice(k, 43));
      const float y = crossing_.height() - 0.01f;
      const int sides = 7;
      const float wide = 0.12f + 0.24f * Dice(k, 44);
      std::vector<Vector3> low;
      std::vector<Vector3> high;
      for (int side = 0; side < sides; ++side) {
        const float turn = 2.0f * kPi * static_cast<float>(side) / sides;
        const float reach = wide * (0.7f + 0.6f * Dice(16 * k + side, 45));
        const Vector2 way{std::cos(turn), std::sin(turn)};
        low.push_back({at.x + reach * way.x, y, at.y + reach * way.y});
        high.push_back({at.x + 0.7f * reach * way.x, y + 0.03f,
                        at.y + 0.7f * reach * way.y});
      }
      AddSolid(parts.fine, low, high, Shade(green, 0.8f), green, false);
      const int blades = static_cast<int>(6.0f * Dice(k, 46));
      for (int blade = 0; blade < blades; ++blade) {
        const auto dice = [&](int die) { return Dice(8 * k + blade, die); };
        const Frame frame{.origin = {at.x + wide * (dice(47) - 0.5f), y,
                                     at.y + wide * (dice(48) - 0.5f)}};
        AddCone(parts.fine, frame, {}, 0.035f, 0.14f + 0.2f * dice(49), 3,
                6.0f * dice(50), Shade(green, 1.15f), green);
      }
      if (Dice(k, 51) < 0.25f) {
        const Color petal = Dice(k, 52) < 0.5f ? Color{244, 236, 214, 255}
                                               : Color{236, 196, 96, 255};
        for (int bloom = 0; bloom < 3; ++bloom) {
          AddKnob(parts.fine,
                  {at.x + 0.24f * (Dice(4 * k + bloom, 53) - 0.5f), y + 0.13f,
                   at.y + 0.24f * (Dice(4 * k + bloom, 54) - 0.5f)},
                  0.035f, petal);
        }
      }
    }
  }

  void Raise(const Taper& taper) {
    constexpr int kSides = 6;
    constexpr int kCourses = 6;
    const uint32_t seed = taper.seed;
    const Vector3 foot{taper.x, crossing_.height(), taper.z};
    BuiltParts& parts = Standing(foot);
    const Color stone = ColorOf(crossing_.tapers().stone());
    const float turned = 2.0f * kPi * Roll(seed, 0, 0);
    const Vector2 lean{0.05f * taper.height * (Roll(seed, 0, 1) - 0.5f),
                       0.05f * taper.height * (Roll(seed, 0, 2) - 0.5f)};
    const auto ring = [&](int course) {
      const float up = static_cast<float>(course) / kCourses;
      const float radius =
          0.5f * taper.wide * (1.0f - 0.5f * up - 0.08f * std::sin(kPi * up));
      std::vector<Vector3> corners;
      for (int side = 0; side < kSides; ++side) {
        const float turn = turned + 2.0f * kPi *
                                        (static_cast<float>(side) +
                                         0.4f * (Roll(seed, side, 3) - 0.5f)) /
                                        kSides;
        const float out =
            radius * (0.86f + 0.22f * Roll(seed, 16 * course + side, 4));
        corners.push_back({foot.x + lean.x * up + out * std::cos(turn),
                           foot.y - 0.5f * (course == 0) + up * taper.height,
                           foot.z + lean.y * up + out * std::sin(turn)});
      }
      return corners;
    };
    for (int course = 0; course < kCourses; ++course) {
      const std::vector<Vector3> low = ring(course);
      const std::vector<Vector3> high = ring(course + 1);
      const float up = static_cast<float>(course) / kCourses;
      const Vector3 inside{foot.x + lean.x * up,
                           foot.y + (up + 0.5f / kCourses) * taper.height,
                           foot.z + lean.y * up};
      for (int side = 0; side < kSides; ++side) {
        const int next = (side + 1) % kSides;
        Color own = Stone(stone, seed + 5, 3 * side + course / 2);
        // Moss from the foot up, on the sides away from the sun.
        const float mossy = Roll(seed, 16 * course + side, 6) +
                            0.35f * (high[side].z < foot.z ? 1.0f : 0.0f);
        if (mossy > 0.45f + 1.6f * up) {
          own = ColorLerp(own, moss_, 0.6f);
        }
        AddFacing(parts.solid, low[side], low[next], high[next], inside, own);
        AddFacing(parts.solid, low[side], high[next], high[side], inside,
                  Shade(own, 1.04f));
      }
    }
    const Frame head{
        .origin = {foot.x + lean.x, foot.y + taper.height, foot.z + lean.y}};
    const auto level = [&](float y, float radius) {
      return Around(head, {0.0f, y, 0.0f}, radius, 8, turned);
    };
    AddSolid(parts.solid, level(-0.05f, 0.17f), level(0.1f, 0.2f), kIron,
             kIron);
    AddSolid(parts.solid, level(0.1f, 0.2f), level(0.3f, 0.4f), kIron,
             Color{255, 150, 60, kLamplit});
    for (int prong = 0; prong < 4; ++prong) {
      const float turn = turned + 0.5f * kPi * static_cast<float>(prong);
      const Vector2 way{std::cos(turn), std::sin(turn)};
      AddBar(parts.trim, head.At(0.36f * way.x, 0.22f, 0.36f * way.y),
             head.At(0.46f * way.x, 0.56f, 0.46f * way.y), 0.028f, kIron);
    }
    scene_.flames.push_back(
        {.at = {head.origin.x, head.origin.y + 0.26f, head.origin.z},
         .tall = 1.05f + 0.25f * Roll(seed, 0, 8),
         .color = ColorOf(crossing_.tapers().flame())});
  }

  void Mark(const world::Gate& gate) {
    const GateAxes axes = AxesOf(crossing_, gate);
    const auto frame = [&](float across, float out) {
      const Place at = axes.At(across, out);
      return FrameAt({at.x, terrain_.Height(at.x, at.z), at.z}, axes.yaw);
    };
    const uint32_t seed = Hash(seed_, static_cast<int32_t>(gate.x()),
                               static_cast<int32_t>(gate.z()));
    if (gate.has_basalt()) {
      Raise(gate.basalt(), frame, seed);
    } else if (gate.has_ruin()) {
      Raise(gate.ruin(), frame, seed);
    } else if (gate.has_banners()) {
      Raise(gate.banners(), frame, axes, seed);
    }
  }

  void Raise(const world::Basalt& basalt, const auto& frame, uint32_t seed) {
    const Frame at = frame(0.0f, kMarkOut);
    BuiltParts& parts = Standing(at.origin);
    const float tall = basalt.height();
    const std::vector<Stack> stacks = {
        {.x = 0.2f,
         .z = 0.4f,
         .radius = 2.5f,
         .height = tall,
         .falls = 0.55f,
         .rough = 0.9f},
        {.x = -3.1f,
         .z = -0.3f,
         .radius = 1.6f,
         .height = 0.55f * tall,
         .falls = 0.6f,
         .rough = 0.7f},
        {.x = 3.2f,
         .z = 0.0f,
         .radius = 1.6f,
         .height = 0.68f * tall,
         .falls = 0.6f,
         .rough = 0.7f},
        {.x = -4.7f, .z = -1.4f, .radius = 0.9f, .height = 0.9f, .falls = 0.4f},
        {.x = 4.9f, .z = -1.2f, .radius = 0.9f, .height = 1.3f, .falls = 0.4f},
    };
    const Color ember = ColorOf(basalt.embers(), kLamplit);
    std::vector<Face> columns = BasaltColumns(stacks, ColorOf(basalt.sides()),
                                              ColorOf(basalt.tops()), seed);
    // Molten tops, on the lower columns. The faces of a top share corner a.
    for (Face& face : columns) {
      if (face.a.y == face.b.y && face.a.y == face.c.y &&
          face.a.y < 0.72f * tall &&
          Roll(seed, static_cast<int>(std::lround(50.0f * face.a.x)),
               static_cast<int>(std::lround(50.0f * face.a.z))) < 0.55f) {
        face.color = ember;
      }
    }
    AddPlaced(parts.solid, columns, at);
    for (const Stack& stack : stacks) {
      const Vector3 middle = at.At(stack.x, 0.0f, stack.z);
      scene_.bulks.push_back({.at = middle,
                              .right = at.right,
                              .half_x = 0.8f * stack.radius,
                              .half_z = 0.8f * stack.radius,
                              .low = middle.y - 1.0f,
                              .high = middle.y + 0.8f * stack.height});
    }
    // Cinders at the foot of the columns, on the side of the gate.
    for (int k = 0; k < 18; ++k) {
      const auto dice = [&](int die) { return Roll(seed, k, die); };
      const float across = 10.0f * (dice(0) - 0.5f);
      const float out =
          -2.1f - 0.55f * dice(1) + 0.12f * std::abs(across) * (dice(2) - 0.7f);
      const Place place = {.x = at.At(across, 0.0f, out).x,
                           .z = at.At(across, 0.0f, out).z};
      const float ground = std::max(
          terrain_.Height(place.x, place.z),
          std::hypot(place.x - middle_.x, place.z - middle_.y) < half_ + 0.5f
              ? crossing_.height()
              : 0.0f);
      const bool lit = k % 3 != 0;
      const float size = lit ? 0.1f + 0.08f * dice(3) : 0.18f + 0.2f * dice(3);
      AddKnob(parts.solid, {place.x, ground + 0.4f * size, place.z}, size,
              lit ? ember : Stone(ColorOf(basalt.sides()), seed, k));
    }
  }

  void Raise(const world::Ruin& ruin, const auto& frame, uint32_t seed) {
    const Frame at = frame(0.0f, kMarkOut - 0.4f);
    BuiltParts& parts = Standing(at.origin);
    const Color stone = ColorOf(ruin.stone());
    const Color moss = ColorOf(ruin.moss());
    const Arch arch{.half = 1.25f,
                    .straight = 2.5f,
                    .curve = 2.6f,
                    .thick = 0.62f,
                    .deep = 1.0f};
    AddPlaced(parts.solid, ArchStones(arch, stone, seed), at);
    AddBox(parts.solid, at, {-2.3f, -1.5f, -0.75f}, {2.3f, 0.2f, 0.75f},
           Shade(stone, 0.8f), stone);
    AddBox(parts.solid, at, {-2.0f, 0.2f, -0.58f}, {2.0f, kArchSteps, 0.58f},
           Shade(stone, 0.8f), Shade(stone, 1.05f));
    // Courses that stop short, lower the further from the arch.
    constexpr float kCourse = 0.42f;
    for (const float side : {-1.0f, 1.0f}) {
      const float tall = ruin.height() * (side < 0.0f ? 1.0f : 0.68f);
      const int courses = static_cast<int>(tall / kCourse);
      for (int course = -3; course < courses; ++course) {
        const float share =
            std::max(static_cast<float>(course), 0.0f) / courses;
        const float end =
            4.15f - 2.1f * share * share -
            0.7f * Roll(seed, course + 8, side < 0.0f ? 10 : 11) * share;
        float left = arch.half + arch.thick - 0.12f;
        for (int block = 0; left < end - 0.15f; ++block) {
          const int i = 64 * (course + 8) + 8 * block + (side < 0.0f ? 1 : 0);
          const float right =
              std::min(end, left + 0.55f + 0.5f * Roll(seed, i, 12));
          const float deep = 0.4f + 0.05f * Roll(seed, i, 13);
          const float low = kCourse * static_cast<float>(course);
          Color own = Stone(stone, seed, i);
          if (course + 1 >= courses || right >= end - 0.05f ||
              Roll(seed, i, 14) < 0.12f) {
            own = ColorLerp(own, moss, 0.55f);
          }
          const float from = std::min(side * left, side * right);
          const float to = std::max(side * left, side * right);
          AddBox(parts.solid, at, {from + 0.015f, low + 0.015f, -deep},
                 {to - 0.015f, low + kCourse - 0.015f, deep}, Shade(own, 0.94f),
                 own);
          left = right;
        }
      }
    }
    // Blocks that fell off it.
    for (int k = 0; k < 7; ++k) {
      const auto dice = [&](int die) { return Roll(seed, k, die); };
      const float across =
          (k % 2 == 0 ? 1.0f : -1.0f) * (2.2f + 2.6f * dice(20));
      const float out =
          k < 4 ? 1.0f + 1.4f * dice(21) : -1.0f - 0.5f * dice(21);
      const Frame lies = [&] {
        const Vector3 spot = at.At(across, 0.0f, out);
        return FrameAt({spot.x, terrain_.Height(spot.x, spot.z), spot.z},
                       6.0f * dice(22));
      }();
      const float size = 0.2f + 0.14f * dice(23);
      AddBox(parts.solid, lies, {-1.4f * size, -0.3f, -size},
             {1.4f * size, 1.1f * size, size},
             ColorLerp(Stone(stone, seed, 90 + k), moss, 0.3f),
             ColorLerp(stone, moss, 0.6f * dice(24)));
    }
    // A lantern on a chain from the keystone.
    const Color light = ColorOf(ruin.light(), kLamplit);
    const float hook = arch.top() + 0.05f;
    const Vector3 lamp = at.At(0.0f, hook - 1.35f, 0.0f);
    AddBar(parts.trim, at.At(0.0f, hook, 0.0f), at.At(0.0f, hook - 1.0f, 0.0f),
           0.02f, kIron);
    const Frame hung{.origin = lamp};
    AddCone(parts.solid, hung, {0.0f, 0.24f, 0.0f}, 0.26f, 0.18f, 6, 0.0f,
            kIron, kIron);
    AddSolid(parts.solid, Around(hung, {0.0f, -0.22f, 0.0f}, 0.13f, 6, 0.0f),
             Around(hung, {0.0f, 0.24f, 0.0f}, 0.2f, 6, 0.0f), light, kIron);
    AddSolid(parts.solid, Around(hung, {0.0f, -0.3f, 0.0f}, 0.17f, 6, 0.0f),
             Around(hung, {0.0f, -0.22f, 0.0f}, 0.17f, 6, 0.0f), kIron, kIron);
    for (const float side : {-1.0f, 1.0f}) {
      const Vector3 wick = at.At(side * 1.55f, 0.0f, -1.15f);
      const float ground = std::max(terrain_.Height(wick.x, wick.z),
                                    crossing_.height() - kCrossingRise);
      const Frame stub{.origin = {wick.x, ground, wick.z}};
      AddSolid(parts.solid, Around(stub, {0.0f, -0.4f, 0.0f}, 0.3f, 6, 0.4f),
               Around(stub, {0.0f, 0.85f, 0.0f}, 0.2f, 6, 0.4f),
               Shade(stone, 0.9f), stone);
      scene_.flames.push_back({.at = {wick.x, ground + 0.86f, wick.z},
                               .tall = 0.4f,
                               .color = ColorOf(ruin.light())});
    }
  }

  void Raise(const world::Banners& banners, const auto& frame,
             const GateAxes& axes, uint32_t seed) {
    const Frame at = frame(0.0f, kMarkOut);
    BuiltParts& parts = Standing(at.origin);
    const Color stone = ColorOf(banners.stone());
    const Stones stones{.color = stone,
                        .top = ColorLerp(stone, moss_, 0.7f),
                        .top_share = 0.35f,
                        .foot = Shade(stone, 0.7f),
                        .foot_share = 0.3f};
    struct Boulder {
      float across, out, size;
    };
    // An outcrop with the tallest pole behind it.
    int k = 0;
    for (const Boulder& boulder : {Boulder{0.1f, 0.0f, 3.6f},
                                   {-1.75f, 0.15f, 2.5f},
                                   {1.8f, 0.3f, 2.1f},
                                   {-0.75f, -1.25f, 1.5f},
                                   {1.0f, -1.2f, 1.1f},
                                   {-2.7f, -0.7f, 0.9f},
                                   {2.8f, -0.4f, 1.0f}}) {
      AddPlaced(parts.solid,
                GrowRock(seed + static_cast<uint32_t>(k), boulder.size, stones),
                FrameAt(at.At(boulder.across, -0.1f, boulder.out),
                        6.0f * Roll(seed, k, 0)));
      ++k;
    }
    struct Pole {
      float across, out, share, wide;
    };
    for (const Pole& pole : {Pole{0.0f, 1.9f, 1.0f, 1.9f},
                             {-3.0f, -0.5f, 0.78f, 1.4f},
                             {3.0f, -0.5f, 0.78f, 1.4f}}) {
      const Place place = axes.At(pole.across, kMarkOut + pole.out);
      Hang(banners,
           FrameAt({place.x, terrain_.Height(place.x, place.z), place.z},
                   axes.yaw),
           pole.share * banners.height(), pole.wide, parts);
    }
  }

  // A post with a cross-arm, and the banner that hangs from it on the side of
  // the platform.
  void Hang(const world::Banners& banners, const Frame& foot, float tall,
            float wide, BuiltParts& parts) {
    // Meters from the post's middle to the cloth, which swings up to 0.27.
    constexpr float kOut = 0.38f;
    const Color wood = ColorOf(banners.wood(), 254);
    const Color cloth = ColorOf(banners.cloth());
    const Color band = ColorOf(banners.band());
    AddBox(parts.solid, foot, {-0.09f, -0.5f, -0.09f}, {0.09f, tall, 0.09f},
           wood);
    AddKnob(parts.solid, foot.At(0.0f, tall + 0.12f, 0.0f), 0.18f, band);
    const float arm = tall - 0.35f;
    const float half = wide / 2.0f;
    AddBox(parts.solid, foot, {-half - 0.2f, arm - 0.06f, -kOut - 0.06f},
           {half + 0.2f, arm + 0.06f, -kOut + 0.06f}, Shade(wood, 0.9f));
    AddBox(parts.solid, foot, {-0.06f, arm - 0.05f, -kOut},
           {0.06f, arm + 0.05f, -0.08f}, Shade(wood, 0.9f));
    for (const float side : {-1.0f, 1.0f}) {
      AddKnob(parts.solid, foot.At(side * (half + 0.24f), arm, -kOut), 0.1f,
              band);
    }
    for (int rock = 0; rock < 6; ++rock) {
      const float turn = 1.05f * static_cast<float>(rock);
      AddKnob(parts.solid,
              foot.At(0.27f * std::cos(turn), 0.04f, 0.27f * std::sin(turn)),
              0.2f, Stone(ColorOf(banners.stone()), 31, rock));
    }
    const float drop = 0.48f * tall;
    // Down to a point in the middle.
    const auto hem = [&](float across) {
      return drop - 0.16f * drop * std::abs(across) / half;
    };
    std::vector<Face> faces;
    const auto panel = [&](float left, float right, const auto& top,
                           const auto& bottom, float over, Color color) {
      constexpr int kRows = 7;
      for (const float side : {-1.0f, 1.0f}) {
        for (int row = 0; row < kRows; ++row) {
          const auto on = [&](float across, float share) {
            return foot.At(across,
                           arm - std::lerp(top(across), bottom(across), share),
                           -kOut + side * over);
          };
          const float from = static_cast<float>(row) / kRows;
          const float to = static_cast<float>(row + 1) / kRows;
          AddPanel(faces, on(left, from), on(right, from), on(right, to),
                   on(left, to), Vector3Scale(foot.ahead, side), color);
        }
      }
    };
    const auto level = [](float y) { return [y](float) { return y; }; };
    const auto over_hem = [&](float y) {
      return [&hem, y](float across) { return hem(across) - y; };
    };
    for (const float side : {-1.0f, 1.0f}) {
      const float edge = side * half;
      const auto strip = [&](float a, float b, const auto& top,
                             const auto& bottom, float over, Color color) {
        panel(std::min(side * a, side * b), std::max(side * a, side * b), top,
              bottom, over, color);
      };
      panel(std::min(0.0f, edge), std::max(0.0f, edge), level(0.05f),
            over_hem(0.0f), 0.01f, cloth);
      strip(half - 0.14f, half - 0.06f, level(0.05f), over_hem(0.1f), 0.022f,
            band);
      strip(0.0f, half - 0.06f, over_hem(0.22f), over_hem(0.1f), 0.024f, band);
    }
    // A lit candle.
    const float wax = 0.09f * wide;
    panel(-wax, wax, level(0.46f * drop), level(0.72f * drop), 0.022f,
          {240, 228, 200, 255});
    for (const float side : {-1.0f, 1.0f}) {
      const auto flame = [&](float way) {
        return [=](float across) {
          const float share = std::abs(across) / (1.5f * wax);
          return drop * (0.33f + 0.1f * way * (1.0f - share));
        };
      };
      panel(std::min(0.0f, side * 1.5f * wax),
            std::max(0.0f, side * 1.5f * wax), flame(-1.3f), flame(1.0f),
            0.022f, band);
    }
    // HangLine sways across a line, by its share of the way along. The arm is
    // at 0 and the hem at a half.
    const Vector3 from = foot.At(0.0f, arm, -kOut);
    parts.lines.push_back(
        {.from = from,
         .to = Vector3Add(from, Vector3Add(Vector3Scale(foot.right, 0.01f),
                                           {0.0f, -2.0f * drop, 0.0f})),
         .slack = 0.12f,
         .faces = std::move(faces)});
  }

  void Raise(const world::Signpost& post) {
    const float yaw = post.facing() * DEG2RAD;
    const Vector3 foot{post.x(), terrain_.Height(post.x(), post.z()), post.z()};
    BuiltParts& parts = Standing(foot);
    // The arm runs along x.
    const Frame frame = FrameAt(foot, yaw - 0.5f * kPi);
    const Color wood = ColorOf(post.wood(), 254);
    AddBox(parts.solid, frame, {-0.09f, -0.4f, -0.09f}, {0.09f, 2.95f, 0.09f},
           wood);
    AddCone(parts.solid, frame, {0.0f, 2.95f, 0.0f}, 0.2f, 0.22f, 4,
            0.25f * kPi, Shade(wood, 0.8f), Shade(wood, 0.7f));
    const auto board = [&](float z) {
      return std::vector<Vector3>{
          frame.At(-0.35f, 2.32f, z), frame.At(1.35f, 2.32f, z),
          frame.At(1.68f, 2.53f, z), frame.At(1.35f, 2.74f, z),
          frame.At(-0.35f, 2.74f, z)};
    };
    AddSolid(parts.solid, board(0.1f), board(0.16f), Shade(wood, 1.15f),
             Shade(wood, 1.35f));
    // A taper, on both faces of the board.
    for (const float z : {0.095f, 0.165f}) {
      const float thick = z > 0.13f ? 0.012f : -0.012f;
      for (const float x : {0.35f, 0.7f, 1.05f}) {
        AddBox(parts.trim, frame, {x - 0.04f, 2.38f, std::min(z, z + thick)},
               {x + 0.04f, 2.56f, std::max(z, z + thick)},
               {236, 226, 200, 255});
        AddKnob(parts.trim, frame.At(x, 2.64f, z), 0.065f,
                {255, 168, 56, kLamplit});
      }
    }
    for (int rock = 0; rock < 5; ++rock) {
      const float turn = 1.26f * static_cast<float>(rock);
      AddKnob(parts.solid,
              frame.At(0.2f * std::cos(turn), 0.03f, 0.2f * std::sin(turn)),
              0.14f, Stone(stone_, 77, rock));
    }
  }

  const Terrain& terrain_;
  const world::Land& own_;
  const world::Crossing& crossing_;
  Vector2 middle_;
  float half_;
  uint32_t seed_;
  Color stone_;
  Color joint_;
  Color moss_;
  std::vector<const world::Gate*> gates_;
  std::vector<std::vector<Edge>> yards_;
  std::vector<std::vector<Edge>> paths_;
  std::map<std::pair<int, int>, Raised> ground_;
  int slabs_ = 1000;
  CrossingScene scene_;
};

}  // namespace

CrossingScene RaiseCrossing(const Terrain& terrain, const world::Land& own) {
  return own.has_crossing() ? Builder(terrain, own).Build() : CrossingScene();
}

std::vector<PointLight> FlameLights(const std::vector<TaperFlame>& flames) {
  std::vector<PointLight> lights;
  for (const TaperFlame& flame : flames) {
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

void DrawFlames(const std::vector<TaperFlame>& flames, const Camera3D& camera,
                const Atmosphere& atmosphere, float clock) {
  if (flames.empty()) {
    return;
  }
  constexpr int kRows = 7;
  const Vector3 ahead = Vector3Subtract(camera.target, camera.position);
  const Vector3 right = Vector3Normalize({-ahead.z, 0.0f, ahead.x});
  rlDisableBackfaceCulling();
  rlBegin(RL_TRIANGLES);
  for (std::size_t k = 0; k < flames.size(); ++k) {
    const TaperFlame& flame = flames[k];
    const float away = Vector3Distance(flame.at, camera.position);
    if (away > atmosphere.fog_far) {
      continue;
    }
    const float phase = 2.4f * static_cast<float>(k);
    // The outer flame, then the core a little nearer to the camera.
    for (int layer = 0; layer < 2; ++layer) {
      const float size = layer == 0 ? 1.0f : 0.58f;
      const float tall = flame.tall * size *
                         (1.0f + 0.06f * std::sin(7.0f * clock + phase) +
                          0.04f * std::sin(13.0f * clock + 2.0f * phase));
      const Color tip = layer == 0
                            ? ColorLerp(flame.color, {255, 90, 40, 255},
                                        flame.color.b > 160 ? 0.0f : 0.4f)
                            : ColorLerp(flame.color, WHITE, 0.45f);
      const Color base =
          layer == 0 ? flame.color : ColorLerp(flame.color, WHITE, 0.8f);
      const Vector3 near = Vector3Scale(
          Vector3Normalize(Vector3Subtract(camera.position, flame.at)),
          0.04f * static_cast<float>(layer));
      const auto edge = [&](int row, float side) {
        const float up = static_cast<float>(row) / kRows;
        const float half = 0.62f * tall * std::pow(up + 0.06f, 0.55f) *
                           std::pow(1.0f - up, 0.9f) * 0.62f;
        const float sway = 0.11f * tall * up * up *
                           (std::sin(3.1f * clock + phase - 3.0f * up) +
                            0.5f * std::sin(5.7f * clock + 1.7f * phase));
        const Color color = ColorLerp(base, tip, up);
        rlColor4ub(color.r, color.g, color.b, 255);
        rlVertex3f(flame.at.x + near.x + right.x * (side * half + sway),
                   flame.at.y + near.y + up * tall,
                   flame.at.z + near.z + right.z * (side * half + sway));
      };
      for (int row = 0; row < kRows; ++row) {
        edge(row, -1.0f);
        edge(row, 1.0f);
        edge(row + 1, 1.0f);
        edge(row, -1.0f);
        edge(row + 1, 1.0f);
        edge(row + 1, -1.0f);
      }
    }
  }
  rlEnd();
  rlDrawRenderBatchActive();
  rlEnableBackfaceCulling();
}

}  // namespace nanommo
