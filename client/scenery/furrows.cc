#include "client/scenery/furrows.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include <raymath.h>

#include "client/scenery/shapes.h"
#include "common/content/plowed_fields.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr Color kIron{74, 76, 84, 255};
constexpr Color kEdge{150, 152, 158, 255};

// Meters from the ground up to the floor of the line.
constexpr float kFloor = 0.03f;

/// Shapes the earth of one field in the coordinates of the field's plan.
class Earth {
 public:
  Earth(const Terrain& terrain, const world::PlowedField& field,
        std::vector<Face>& faces)
      : terrain_(terrain),
        plan_(field),
        field_(field),
        soil_(ColorOf(field.soil())),
        seed_(Hash(5113, static_cast<int32_t>(field.across() * 10.0f),
                   static_cast<int32_t>(field.furrows() * 10.0f))),
        faces_(faces) {}

  void Turn() {
    const int count = FurrowsIn(field_);
    for (int k = 0; k < count; ++k) {
      AddRidge(k, count);
    }
  }

  /// Dark and level, without a wave in the edges.
  void DrawLine() {
    constexpr float kStep = 1.0f;
    const float half = 0.5f * field_.across();
    const int steps = static_cast<int>(std::ceil(field_.across() / kStep));
    const float step = field_.across() / static_cast<float>(steps);
    for (int k = 0; k < steps; ++k) {
      const float left = -half + step * static_cast<float>(k);
      AddPanel(faces_, On(left, 0.0f, kFloor), On(left + step, 0.0f, kFloor),
               On(left + step, FieldPlan::kLine, kFloor),
               On(left, FieldPlan::kLine, kFloor), {0.0f, 1.0f, 0.0f},
               Shade(soil_, 0.34f));
    }
  }

  /// Lumps that broke off the ridges.
  void Break(std::vector<Face>& faces) const {
    constexpr float kPerMeter = 1.2f;
    const int count =
        static_cast<int>(kPerMeter * field_.across() * field_.furrows());
    for (int k = 0; k < count; ++k) {
      const float right = field_.across() * (Roll(seed_, k, 41) - 0.5f);
      const float past = -0.3f - (field_.furrows() - 1.2f) * Roll(seed_, k, 42);
      const float size = 0.05f + 0.08f * Roll(seed_, k, 43);
      AddOval(faces, On(right, past, 0.05f + 0.08f * Roll(seed_, k, 44)),
              {size, 0.6f * size, 0.8f * size}, 5,
              Shade(soil_, 0.7f + 0.4f * Roll(seed_, k, 45)));
    }
  }

 private:
  static constexpr int kColumns = 5;

  Vector3 On(float right, float past, float up) const {
    const Place at = plan_.Of({.right = right, .past = past});
    return {at.x, terrain_.Height(at.x, at.z) + up, at.z};
  }

  /// Of the furrows from a straight course, which they come back to at the
  /// line.
  float Bend(float past) const {
    return 0.45f * std::sin(0.3f * past + 0.5f) * std::min(1.0f, -past / 4.0f);
  }

  void AddRidge(int k, int count) {
    constexpr float kStep = 0.5f;
    const float wide = field_.furrow();
    const float left =
        wide * (static_cast<float>(k) - 0.5f * static_cast<float>(count));
    // The plow goes in sooner or later each time, and late at the sides.
    const bool side = k == 0 || k == count - 1;
    const float length =
        field_.furrows() * (1.0f - (side ? 0.45f : 0.16f) * Roll(seed_, k, 31));
    const int steps = static_cast<int>(std::ceil(length / kStep));
    using Cut = std::array<Vector3, kColumns + 1>;
    const auto cut = [&](int step) {
      const float past = -length * (1.0f - static_cast<float>(step) /
                                               static_cast<float>(steps));
      // The slice of earth falls over to the right.
      constexpr std::array<float, kColumns + 1> kOut = {0.0f,  0.24f, 0.44f,
                                                        0.66f, 0.84f, 1.0f};
      // Low enough for the boots of who stands on it, as feet follow the
      // ground.
      constexpr std::array<float, kColumns + 1> kUp = {0.02f, 0.09f, 0.15f,
                                                       0.14f, 0.07f, 0.02f};
      const float start = std::min(1.0f, (past + length) / 0.8f);
      Cut points;
      for (int column = 0; column <= kColumns; ++column) {
        // Neighbors share the bottom of a furrow.
        const int line = kColumns * k + column;
        const bool bottom = column % kColumns == 0;
        const float aside = bottom ? 0.03f : 0.08f;
        const float dice = Roll(Hash(seed_, line, step), step, 32);
        const float high = Roll(Hash(seed_, line, step), step, 33);
        const float up = kUp[column] * (bottom ? 1.0f : 0.6f + 0.6f * high);
        points[column] = On(left + Bend(past) + wide * kOut[column] +
                                aside * (2.0f * dice - 1.0f),
                            past, std::lerp(-0.05f, up, start));
      }
      return points;
    };
    constexpr std::array<float, kColumns> kShades = {0.72f, 1.05f, 1.16f, 0.98f,
                                                     0.62f};
    Cut last = cut(0);
    for (int step = 1; step <= steps; ++step) {
      const Cut next = cut(step);
      for (int column = 0; column < kColumns; ++column) {
        const float dice = Roll(Hash(seed_, k, column), step, 34);
        AddPanel(faces_, last[column], last[column + 1], next[column + 1],
                 next[column], {0.0f, 1.0f, 0.0f},
                 Shade(soil_, kShades[column] * (0.88f + 0.24f * dice)));
      }
      last = next;
    }
    // Where it was cut off.
    const Place ahead = plan_.Of({.past = 1.0f});
    const Vector3 out{ahead.x - field_.x(), 0.0f, ahead.z - field_.z()};
    for (int column = 0; column < kColumns; ++column) {
      const auto foot = [&](Vector3 at) {
        return Vector3{at.x, terrain_.Height(at.x, at.z), at.z};
      };
      AddPanel(faces_, foot(last[column]), foot(last[column + 1]),
               last[column + 1], last[column], out, Shade(soil_, 0.5f));
    }
  }

  const Terrain& terrain_;
  FieldPlan plan_;
  const world::PlowedField& field_;
  Color soil_;
  uint32_t seed_ = 0;
  std::vector<Face>& faces_;
};

/// Stuck in the ground where it hit the line, leaning to the right.
void AddPlow(const Terrain& terrain, const world::PlowedField& field,
             BuiltParts& parts) {
  const FieldPlan plan(field);
  const Place foot = plan.Of(plan.plow());
  const Frame frame =
      FrameAt({foot.x, terrain.Height(foot.x, foot.z), foot.z}, plan.yaw());
  constexpr float kLean = 9.0f * DEG2RAD;
  constexpr float kUp = 0.05f;
  // Of a light plow, which is 2.5 m from the hands to the bar.
  constexpr float kSize = 1.2f;
  const auto at = [&](float x, float y, float z) {
    return frame.At(kSize * (x * std::cos(kLean) + y * std::sin(kLean)),
                    kUp + kSize * (y * std::cos(kLean) - x * std::sin(kLean)),
                    kSize * z);
  };
  const Color wood = ColorOf(field.wood());
  const Color worn = Shade(wood, 1.16f);

  AddBar(parts.solid, at(0.0f, 0.44f, -0.5f), at(0.0f, 0.52f, 0.5f), 0.055f,
         wood);
  AddBar(parts.solid, at(0.0f, 0.52f, 0.5f), at(0.0f, 0.44f, 1.15f), 0.045f,
         wood);
  AddBar(parts.solid, at(0.0f, 0.02f, -0.06f), at(0.0f, 0.48f, -0.2f), 0.05f,
         Shade(wood, 0.85f));
  AddBar(parts.solid, at(0.0f, 0.03f, -0.5f), at(0.0f, 0.03f, 0.1f), 0.045f,
         Shade(wood, 0.8f));
  for (const float hand : {-1.0f, 1.0f}) {
    const Vector3 low = at(0.05f * hand, 0.08f, -0.4f);
    const Vector3 knee = at(0.15f * hand, 0.5f, -0.72f);
    const Vector3 high = at(0.27f * hand, 0.86f, -1.02f);
    AddBar(parts.solid, low, knee, 0.035f, wood);
    AddBar(parts.solid, knee, high, 0.032f, wood);
    AddBar(parts.trim, high, at(0.3f * hand, 0.9f, -1.22f), 0.036f, worn);
  }
  AddBar(parts.trim, at(-0.16f, 0.54f, -0.75f), at(0.16f, 0.54f, -0.75f),
         0.022f, Shade(wood, 0.9f));

  // The share, a wedge that points ahead.
  AddSolid(parts.solid,
           {at(-0.06f, -0.06f, -0.3f), at(0.2f, -0.06f, -0.3f),
            at(0.0f, -0.08f, 0.42f)},
           {at(-0.05f, 0.05f, -0.3f), at(0.17f, 0.04f, -0.3f),
            at(0.0f, -0.05f, 0.42f)},
           kIron, kEdge);
  // The board that turns the earth over, in three bent plates.
  constexpr int kPlates = 3;
  const auto board = [&](int k, float up) {
    const float t = static_cast<float>(k) / kPlates;
    return at(0.05f + 0.34f * t * t + 0.1f * up * t, 0.03f + up,
              0.26f - 0.75f * t);
  };
  for (int k = 0; k < kPlates; ++k) {
    const float low = 0.24f + 0.05f * static_cast<float>(k);
    const auto plate = [&](float off) {
      std::vector<Vector3> corners = {board(k, 0.0f), board(k + 1, 0.04f),
                                      board(k + 1, low + 0.05f), board(k, low)};
      for (Vector3& corner : corners) {
        corner = Vector3Add(corner, Vector3Scale(frame.right, off));
      }
      return corners;
    };
    AddSolid(parts.solid, plate(-0.012f), plate(0.012f), kIron,
             Shade(kIron, 1.15f + 0.1f * static_cast<float>(k)));
  }
  // The knife before the share, and the bar that the horse pulls.
  AddSolid(parts.trim,
           {at(-0.012f, 0.0f, 0.52f), at(0.012f, 0.0f, 0.52f),
            at(0.012f, 0.0f, 0.6f), at(-0.012f, 0.0f, 0.6f)},
           {at(-0.012f, 0.66f, 0.4f), at(0.012f, 0.66f, 0.4f),
            at(0.012f, 0.66f, 0.47f), at(-0.012f, 0.66f, 0.47f)},
           kIron, kEdge);
  AddBar(parts.trim, at(0.0f, 0.44f, 1.15f), at(0.05f, 0.12f, 1.32f), 0.02f,
         kIron);
  AddBar(parts.trim, at(-0.36f, 0.05f, 1.28f), at(0.44f, 0.1f, 1.38f), 0.03f,
         worn);
}

}  // namespace

BuiltParts BuildPlowedField(const Terrain& terrain,
                            const world::PlowedField& field) {
  BuiltParts parts;
  Earth earth(terrain, field, parts.solid);
  earth.Turn();
  earth.DrawLine();
  earth.Break(parts.fine);
  AddPlow(terrain, field, parts);
  return parts;
}

}  // namespace nanommo
