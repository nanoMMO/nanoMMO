#include "client/scenery/creepers.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/steps.h"
#include "client/scenery/rolls.h"
#include "client/scenery/shapes.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// Side of a square of leaves. Meters.
constexpr float kPlot = 0.3f;

// Meters a stem grows between two bends.
constexpr float kStep = 0.24f;

// Meters it keeps away from a gate.
constexpr float kClear = 1.0f;

// Meters of sway at the tip of a leaf that lies on the wall, and at the end of
// a stem that hangs.
constexpr float kFlutter = 0.012f;
constexpr float kSwing = 0.045f;

float Smooth(float from, float to, float value) {
  const float t = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

struct Spot {
  float along = 0.0f;
  float up = 0.0f;
};

// The plants on one side of a wall.
class Climber {
 public:
  Climber(const WallLine& line, const WallShape& shape,
          const world::StoneWall& wall, float side, const LeafSink& sink)
      : line_(line),
        shape_(shape),
        creeper_(wall.creeper()),
        side_(side),
        seed_(wall.seed() + (side > 0.0f ? 2001 : 3001)),
        footing_(wall.footing()),
        stem_(ColorOf(wall.creeper().stem())),
        sink_(sink) {
    for (const uint32_t color : creeper_.leaves()) {
      colors_.push_back(ColorOf(color, kCreeping));
    }
    if (colors_.empty()) {
      colors_.push_back({63, 115, 54, kCreeping});
    }
    FindStretches();
  }

  void Grow() {
    int nth = 0;
    for (const WallLine::Run& run : line_.runs()) {
      const float to = run.to - kClear;
      float next = run.from + kClear;
      for (int row = 0; next < to; ++row) {
        const float along = next;
        next += kPlot;
        Rolls rolls(seed_ + 2, nth++);
        if (!line_.Stands(along)) {
          continue;
        }
        Cover(rolls, along, row);
        const float over = Reach(along);
        if (over <= 0.0f) {
          continue;
        }
        const float top = shape_.Top(along);
        if (over > top - 0.15f) {
          Crest(rolls, along, run);
        } else if (rolls.Chance(0.6f)) {
          Climb(rolls, {along, std::max(0.65f * over, -0.05f)},
                rolls.Between(-0.8f, 0.8f),
                0.4f * over + rolls.Between(0.3f, 1.3f),
                rolls.Between(0.16f, 0.4f), run, 0);
        }
        // Rooted in the top.
        if (rolls.Chance(0.09f)) {
          Crest(rolls, along, run);
        }
      }
    }
  }

 private:
  static float NoiseAt(uint32_t seed, float along) {
    return Fractal(seed, along / 6.5f, 1.5f, 2);
  }

  // The noise that `share` of the wall is over.
  void FindStretches() {
    std::vector<float> values;
    for (const float along : Steps(0.0f, line_.length(), 0.5f)) {
      values.push_back(NoiseAt(seed_, along));
    }
    const float share = std::clamp(
        creeper_.share() * (side_ > 0.0f ? 1.0f : 0.45f), 0.0f, 1.0f);
    const auto place = static_cast<std::ptrdiff_t>(
        (1.0f - share) * static_cast<float>(values.size() - 1));
    std::ranges::nth_element(values, values.begin() + place);
    over_ = values[place];
  }

  // From 0, bare, to 1 in the middle of a stretch.
  float Vigor(float along) const {
    const float in = NoiseAt(seed_, along) - over_;
    return in <= 0.0f ? 0.0f : 0.25f + 0.75f * Smooth(0.0f, 0.3f, in);
  }

  // The height that the leaves cover without a gap.
  float Reach(float along) const {
    const float vigor = Vigor(along);
    if (vigor <= 0.0f) {
      return 0.0f;
    }
    // A few old plants reach the top.
    const float old =
        Smooth(0.12f, 0.4f, Noise(seed_ + 31, along / 5.0f, 3.5f));
    const float tongues = Noise(seed_ + 32, along / 1.5f, 4.5f) +
                          0.45f * Noise(seed_ + 33, along / 0.5f, 5.5f);
    return creeper_.height() * (side_ > 0.0f ? 1.0f : 0.7f) * vigor *
           (0.62f + 1.15f * old) * (1.0f + 0.62f * tongues);
  }

  // The leaves of one column of plots, in clumps that overlap from the top
  // down.
  void Cover(Rolls& rolls, float along, int row) {
    const float middle = along + 0.5f * kPlot;
    const float reach = std::min(Reach(middle), shape_.Top(middle) + 0.05f);
    if (reach <= 0.0f) {
      return;
    }
    const float foot = -0.08f + 0.5f * kPlot * static_cast<float>(row % 2);
    for (const float up : Steps(foot, reach, kPlot)) {
      const float left = reach - up;
      const float full = Smooth(-0.1f, 0.9f, left);
      if (left > 0.75f * kPlot) {
        AddPlot(along, up);
      }
      const auto count = static_cast<int>(creeper_.density() * kPlot * kPlot *
                                              std::lerp(0.55f, 1.0f, full) +
                                          rolls.Between(0.0f, 1.0f));
      for (int k = 0; k < count; ++k) {
        const Spot at{along + kPlot * rolls.Between(-0.1f, 1.1f),
                      up + kPlot * rolls.Between(0.0f, 1.0f)};
        AddClumped(rolls, at, full);
      }
    }
  }

  // A leaf of the clump that it's nearest to.
  void AddClumped(Rolls& rolls, Spot at, float full) {
    constexpr float kClump = 0.62f;
    const int i = static_cast<int>(std::floor(at.along / kClump));
    const int j = static_cast<int>(std::floor(at.up / kClump));
    Spot from;
    float nearest = 10.0f;
    for (int di = -1; di <= 1; ++di) {
      for (int dj = -1; dj <= 1; ++dj) {
        const uint32_t clump = Hash(seed_ + 41, i + di, j + dj);
        const Spot off{
            (static_cast<float>(i + di) + Roll(clump, 1, 1)) * kClump -
                at.along,
            (static_cast<float>(j + dj) + Roll(clump, 2, 1)) * kClump - at.up};
        const float away = std::hypot(off.along, off.up);
        if (away < nearest) {
          nearest = away;
          from = {-off.along / kClump, -off.up / kClump};
        }
      }
    }
    const float round = std::clamp(
        1.0f - 1.6f * nearest * nearest / (kClump * kClump), 0.0f, 1.0f);
    const Vector3 out = Outward(at.along);
    const Vector3 along = Along(at.along);
    const Vector3 normal = Vector3Normalize(
        Vector3Add(Vector3Add(out, Vector3Scale(along, 1.5f * from.along)),
                   {0.0f, 0.25f + 1.6f * from.up, 0.0f}));
    AddLeaf(rolls, at,
            full * (0.02f + 0.13f * round) + rolls.Between(0.0f, 0.03f),
            creeper_.leaf() * rolls.Between(0.75f, 1.3f),
            1.2f * from.along + rolls.Between(-0.7f, 0.7f), normal,
            Pick(rolls, 0.42f + 0.75f * from.up + 0.12f * round), kFlutter);
  }

  // The shade behind the leaves.
  void AddPlot(float along, float up) const {
    const auto corner = [&](int right, int over) {
      const float x = along + kPlot * static_cast<float>(right);
      const float y = up + kPlot * static_cast<float>(over);
      return On({x + 0.05f * Noise(seed_ + 43, 5.0f * x, 5.0f * y),
                 y + 0.05f * Noise(seed_ + 44, 5.0f * x, 5.0f * y)},
                0.02f);
    };
    const Color color = Dark();
    const Vector3 out = Outward(along);
    const std::array<Vector3, 4> at = {corner(0, 0), corner(1, 0), corner(1, 1),
                                       corner(0, 1)};
    Emit(along, {at[0], at[1], at[2]}, out, out, color, {});
    Emit(along, {at[0], at[2], at[3]}, out, out, color, {});
  }

  Color Dark() const { return Shade(colors_.front(), 0.72f); }

  // Over the blocks, and over the boulders at the foot.
  float Skin(float up) const {
    return 0.05f + 0.13f * Smooth(1.15f * footing_, 0.35f * footing_, up);
  }

  Vector3 On(Spot at, float deep) const {
    const float relief =
        side_ > 0.0f ? 1.1f * shape_.Relief(at.along, at.up) : 0.0f;
    return line_.At(at.along,
                    side_ * (shape_.Face(at.up) +
                             std::max(Skin(at.up), relief + 0.04f) + deep),
                    at.up);
  }

  // Unit vector toward higher values of `along`.
  Vector3 Along(float along) const {
    const Vector3 out = line_.Outward(along);
    return {-out.z, 0.0f, out.x};
  }

  Vector3 Outward(float along) const {
    return Vector3Scale(line_.Outward(along), side_);
  }

  void Emit(float along, std::array<Vector3, 3> at, Vector3 facing,
            Vector3 normal, Color color, std::array<float, 3> sway) const {
    if (Vector3DotProduct(FaceNormal(at[0], at[1], at[2]), facing) < 0.0f) {
      std::swap(at[1], at[2]);
      std::swap(sway[1], sway[2]);
    }
    sink_(
        along,
        {.face = {at[0], at[1], at[2], color}, .normal = normal, .sway = sway});
  }

  Color Pick(Rolls& rolls, float light) const {
    const float place =
        std::clamp(light + rolls.Between(-0.35f, 0.35f), 0.0f, 0.999f) *
        static_cast<float>(colors_.size());
    return Shade(colors_[static_cast<std::size_t>(place)],
                 rolls.Between(0.9f, 1.1f));
  }

  // A leaf from its stalk's end, `down` its way on the wall in radians from
  // straight down.
  void AddLeaf(Rolls& rolls, Spot at, float deep, float size, float down,
               Vector3 normal, Color color, float sway) const {
    const Vector3 out = Outward(at.along);
    const float lift = rolls.Between(0.1f, 0.5f) * size;
    const float roll = rolls.Between(-0.16f, 0.16f) * size;
    const auto point = [&](float across, float along, float off) {
      const Spot place{
          at.along + size * (along * std::sin(down) + across * std::cos(down)),
          at.up + size * (across * std::sin(down) - along * std::cos(down))};
      return On(place,
                deep + off + lift * along * along + 2.0f * roll * across);
    };
    const Vector3 root = point(0.0f, 0.0f, 0.0f);
    const Vector3 tip = point(0.0f, 1.0f, 0.0f);
    const float edge = 0.1f * size;
    const auto add = [&](const Vector3& a, const Vector3& b, float shade) {
      Emit(at.along, {root, a, b}, out, normal, Shade(color, shade),
           {0.3f * sway, 0.7f * sway, sway});
    };
    if (at.up > 2.4f || rolls.Chance(0.4f)) {
      add(point(-0.42f, 0.36f, edge), tip, 0.93f);
      add(tip, point(0.42f, 0.36f, edge), 1.05f);
      return;
    }
    const Vector3 left = point(-0.2f, 0.46f, 0.6f * edge);
    const Vector3 right = point(0.2f, 0.46f, 0.6f * edge);
    add(point(-0.5f, 0.24f, edge), left, 0.93f);
    add(left, tip, 0.96f);
    add(tip, right, 1.05f);
    add(right, point(0.5f, 0.24f, edge), 1.02f);
  }

  // A strip of dark leaves behind the drawn ones.
  void AddShade(Spot from, Spot to, float half_from, float half_to,
                float deep) const {
    const Color color = Dark();
    const Vector3 out = Outward(from.along);
    const float along = to.along - from.along;
    const float up = to.up - from.up;
    const float length = std::max(std::hypot(along, up), 1e-3f);
    const Spot side{up / length, -along / length};
    const auto beside = [&](Spot at, float half) {
      return On({at.along + side.along * half, at.up + side.up * half}, deep);
    };
    const Vector3 a = beside(from, -half_from);
    const Vector3 b = beside(from, half_from);
    const Vector3 c = beside(to, half_to);
    const Vector3 d = beside(to, -half_to);
    Emit(from.along, {a, b, c}, out, out, color, {});
    Emit(from.along, {a, c, d}, out, out, color, {});
  }

  // Grows from a root, or from another stem at a level over 0.
  void Climb(Rolls& rolls, Spot at, float heading, float tall, float wide,
             const WallLine::Run& run, int level) {
    const float deep = rolls.Between(0.0f, 0.018f);
    float grown = 0.0f;
    float owed = 0.0f;
    float before = 0.24f * wide;
    while (grown < tall) {
      const float t = grown / tall;
      heading += rolls.Between(-0.42f, 0.42f);
      heading *= level == 0 ? 0.86f : 0.93f;
      if (at.along < run.from + kClear) {
        heading = std::max(heading, 0.35f);
      } else if (at.along > run.to - kClear) {
        heading = std::min(heading, -0.35f);
      }
      const Spot next{at.along + kStep * std::sin(heading),
                      at.up + kStep * std::cos(heading)};
      const float width =
          wide * std::pow(1.0f - t, 0.6f) * rolls.Between(0.7f, 1.35f) *
              (level == 0 ? 1.0f + 0.7f * std::exp(-at.up / 0.5f) : 1.0f) +
          0.06f;
      if (next.up > shape_.Top(next.along) - 0.05f) {
        if (level == 0 || rolls.Chance(0.5f)) {
          Crest(rolls, next.along, run);
        }
        return;
      }
      const float half = 0.24f * width * (1.0f - t);
      if (t < 0.85f) {
        AddShade(at, next, before, half, deep - 0.012f);
      }
      if (level == 0 && t < 0.75f) {
        AddStem(at, next, std::lerp(0.022f, 0.009f, t), deep);
      }
      before = half;
      owed += creeper_.density() * width * kStep * std::lerp(1.0f, 0.75f, t);
      const int due = static_cast<int>(owed);
      owed -= static_cast<float>(due);
      for (int k = 0; k < due; ++k) {
        const float off =
            rolls.Between(-0.5f, 0.5f) + rolls.Between(-0.5f, 0.5f);
        const float share = rolls.Between(0.0f, 1.0f);
        const Spot place{
            std::lerp(at.along, next.along, share) + 0.55f * width * off,
            std::lerp(at.up, next.up, share) -
                0.25f * width * off * std::sin(heading)};
        const Vector3 normal = Vector3Normalize(
            Vector3Add(Vector3Add(Outward(place.along),
                                  Vector3Scale(Along(place.along), 0.8f * off)),
                       {0.0f, 0.35f + rolls.Between(-0.2f, 0.2f), 0.0f}));
        AddLeaf(rolls, place, deep + rolls.Between(0.0f, 0.05f),
                creeper_.leaf() * rolls.Between(0.7f, 1.3f) *
                    std::lerp(1.0f, 0.72f, t),
                rolls.Between(-1.1f, 1.1f) + 0.8f * off, normal,
                Pick(rolls, 0.36f + 0.3f * t + 0.2f * std::abs(off)), kFlutter);
      }
      if (level < 2 && grown > 0.4f &&
          rolls.Chance(level == 0 ? 0.2f : 0.08f)) {
        const float way = rolls.Chance(0.5f) ? 1.0f : -1.0f;
        Climb(rolls, next, heading + way * rolls.Between(0.8f, 1.35f),
              std::min(tall - grown, 2.2f) * rolls.Between(0.3f, 0.8f),
              0.62f * wide, run, level + 1);
      }
      at = next;
      grown += kStep;
    }
  }

  void AddStem(Spot from, Spot to, float half, float deep) const {
    const Vector3 out = Outward(from.along);
    const Vector3 a = On({from.along - half, from.up}, deep);
    const Vector3 b = On({from.along + half, from.up}, deep);
    const Vector3 c = On({to.along + 0.8f * half, to.up}, deep);
    const Vector3 d = On({to.along - 0.8f * half, to.up}, deep);
    Emit(from.along, {a, b, c}, out, out, stem_, {});
    Emit(from.along, {a, c, d}, out, out, stem_, {});
  }

  // Leaves over the edge of the top, with a few stems that hang from it.
  void Crest(Rolls& rolls, float along, const WallLine::Run& run) {
    along = std::clamp(along, run.from + kClear, run.to - kClear);
    const float half = rolls.Between(0.25f, 0.6f);
    const int leaves =
        static_cast<int>(creeper_.density() * half * rolls.Between(0.5f, 0.8f));
    for (int k = 0; k < leaves; ++k) {
      const float right = half * (rolls.Between(-1.0f, 1.0f));
      const float place = along + right;
      const float top = shape_.Top(place) + 0.16f;
      const float in = rolls.Between(-0.12f, 0.5f);
      const float size = creeper_.leaf() * rolls.Between(0.8f, 1.35f);
      const float turn = rolls.Between(-1.3f, 1.3f);
      const float face = shape_.Face(top);
      const auto point = [&](float across, float ahead, float up) {
        const float x = across * std::cos(turn) + ahead * std::sin(turn);
        const float out = ahead * std::cos(turn) - across * std::sin(turn);
        return line_.At(place + size * x, side_ * (face - in + size * out),
                        top + size * up + 0.06f - 0.25f * std::max(0.0f, -in));
      };
      const float tilt = rolls.Between(-0.35f, 0.1f);
      const Vector3 up{0.0f, 1.0f, 0.0f};
      const Vector3 normal =
          Vector3Normalize(Vector3Add(Vector3Scale(Outward(place), 0.6f), up));
      const Vector3 root = point(0.0f, 0.0f, 0.0f);
      const Vector3 tip = point(0.0f, 1.0f, tilt);
      const Color color = Pick(rolls, 0.7f);
      Emit(place, {root, point(-0.42f, 0.36f, 0.1f), tip}, up, normal, color,
           {0.0f, kFlutter, kFlutter});
      Emit(place, {root, tip, point(0.42f, 0.36f, 0.1f)}, up, normal,
           Shade(color, 1.05f), {0.0f, kFlutter, kFlutter});
    }
    const int stems = static_cast<int>(rolls.Between(1.0f, 4.6f));
    for (int k = 0; k < stems; ++k) {
      Hang(rolls, along + half * rolls.Between(-1.1f, 1.1f),
           rolls.Between(0.35f, 1.0f) * rolls.Between(0.6f, 2.1f));
    }
  }

  void Hang(Rolls& rolls, float along, float length) {
    constexpr float kEach = 0.1f;
    const float top = shape_.Top(along) + 0.08f;
    const float deep = rolls.Between(0.05f, 0.1f);
    Spot at{along, top};
    float wander = 0.0f;
    for (const float down : Steps(0.0f, length, kEach)) {
      const float t = down / length;
      wander = 0.8f * wander + rolls.Between(-0.022f, 0.022f);
      const Spot next{at.along + wander, at.up - kEach};
      if (next.up < 0.4f) {
        return;
      }
      if (t < 0.8f) {
        AddShade(at, next, 0.05f * (1.0f - t) + 0.02f,
                 0.05f * (1.0f - t) + 0.02f, deep - 0.02f);
      }
      const int leaves = t < 0.55f ? 3 : 2;
      for (int k = 0; k < leaves; ++k) {
        const float off = (k % 2 == 0 ? 1.0f : -1.0f) *
                          rolls.Between(0.1f, 1.0f) *
                          std::lerp(0.13f, 0.03f, t);
        AddLeaf(rolls,
                {at.along + off, at.up - kEach * rolls.Between(0.0f, 1.0f)},
                deep + rolls.Between(0.0f, 0.04f),
                creeper_.leaf() * rolls.Between(0.75f, 1.15f) *
                    std::lerp(1.0f, 0.55f, t),
                3.0f * off + rolls.Between(-0.5f, 0.5f),
                Vector3Normalize(Vector3Add(
                    Vector3Add(Outward(at.along),
                               Vector3Scale(Along(at.along), 4.0f * off)),
                    {0.0f, 0.3f, 0.0f})),
                Pick(rolls, 0.62f), kFlutter + kSwing * t * t);
      }
      at = next;
    }
  }

  const WallLine& line_;
  const WallShape& shape_;
  const world::Creeper& creeper_;
  float side_;
  uint32_t seed_;
  float footing_;
  Color stem_;
  const LeafSink& sink_;
  std::vector<Color> colors_;
  float over_ = 0.0f;
};

}  // namespace

void GrowCreepers(const WallLine& line, const WallShape& shape,
                  const world::StoneWall& wall, const LeafSink& sink) {
  for (const float side : {1.0f, -1.0f}) {
    Climber(line, shape, wall, side, sink).Grow();
  }
}

void GrowTuft(const WallLine& line, const WallShape& shape, uint32_t seed,
              float along, float up, const LeafSink& sink) {
  constexpr std::array<Color, 3> kGreens = {Color{92, 134, 62, kCreeping},
                                            Color{72, 116, 58, kCreeping},
                                            Color{120, 150, 72, kCreeping}};
  constexpr std::array<Color, 4> kPetals = {
      Color{250, 244, 236, 255}, Color{244, 204, 74, 255},
      Color{214, 122, 176, 255}, Color{150, 120, 214, 255}};
  Rolls rolls(seed, 5);
  const Vector3 out = line.Outward(along);
  const float size = rolls.Between(0.12f, 0.27f);
  const bool droops = rolls.Chance(0.45f);
  const Color green = kGreens.at(static_cast<int>(rolls.Between(0.0f, 2.99f)));
  const Color petal = kPetals.at(static_cast<int>(rolls.Between(0.0f, 3.99f)));
  const bool blooms = !droops && rolls.Chance(0.6f);
  const Vector3 normal = Vector3Normalize(Vector3Add(out, {0.0f, 0.55f, 0.0f}));
  const auto at = [&](float right, float rise, float deep) {
    return line.At(along + right, shape.Face(up + rise) + deep, up + rise);
  };
  const auto add = [&](std::array<Vector3, 3> corners, Color color,
                       std::array<float, 3> sway) {
    if (Vector3DotProduct(FaceNormal(corners[0], corners[1], corners[2]), out) <
        0.0f) {
      std::swap(corners[1], corners[2]);
      std::swap(sway[1], sway[2]);
    }
    sink(along, {.face = {corners[0], corners[1], corners[2], color},
                 .normal = normal,
                 .sway = sway});
  };
  const int blades = static_cast<int>(rolls.Between(6.0f, 10.9f));
  for (int k = 0; k < blades; ++k) {
    const float way = (static_cast<float>(k) + rolls.Between(0.1f, 0.9f)) /
                          static_cast<float>(blades) * 2.4f -
                      1.2f;
    const float length = size * rolls.Between(0.7f, 1.25f);
    const float right = length * std::sin(way);
    const float rise = length * std::cos(way) * (droops ? 0.35f : 1.0f);
    const float deep = 0.05f + length * rolls.Between(0.2f, 0.7f);
    const float half = (droops ? 0.17f : 0.09f) * length + 0.004f;
    const Color color = Shade(green, rolls.Between(0.82f, 1.14f));
    if (droops) {
      // A frond that arches out and down.
      const Vector3 low = at(0.0f, -0.02f, 0.0f);
      const Vector3 tip =
          at(1.15f * right, rise - 0.55f * length, 1.15f * deep);
      const Vector3 left =
          at(0.5f * right - half, 0.8f * rise + half, 0.7f * deep);
      const Vector3 over =
          at(0.5f * right + half, 0.8f * rise - half, 0.7f * deep);
      add({low, left, tip}, color, {0.0f, 0.004f, 0.012f});
      add({low, tip, over}, Shade(color, 0.88f), {0.0f, 0.012f, 0.004f});
      continue;
    }
    add({at(-half, -0.02f, 0.0f), at(half, -0.02f, 0.02f),
         at(right, rise, deep)},
        color, {0.0f, 0.0f, 0.012f});
    if (blooms && k % 2 == 0) {
      const float wide = 0.022f + 0.012f * rolls.Between(0.0f, 1.0f);
      const Vector3 bottom = at(right, rise - wide, deep + 0.01f);
      const Vector3 head = at(right, rise + wide, deep + 0.03f);
      add({bottom, at(right - wide, rise, deep + 0.02f), head}, petal,
          {0.012f, 0.012f, 0.012f});
      add({bottom, head, at(right + wide, rise, deep + 0.02f)},
          Shade(petal, 0.92f), {0.012f, 0.012f, 0.012f});
    }
  }
}

}  // namespace nanommo
