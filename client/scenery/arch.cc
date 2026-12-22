#include "client/scenery/arch.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <vector>

#include <raylib.h>

#include "client/scenery/shapes.h"

namespace nanommo {

namespace {

// In meters.
constexpr float kGap = 0.035f;
constexpr float kCourse = 0.62f;
constexpr float kInside = 0.09f;

constexpr int kVoussoirs = 6;
static_assert(kArchRuneSteps == kVoussoirs + 2);

struct Side {
  float middle;
  float last;
};

// For the right side, whose curve's middle is left of the arch's.
Side SideOf(const Arch& arch) {
  const float middle = arch.half - arch.curve;
  return {.middle = middle, .last = std::acos(-middle / arch.curve)};
}

Vector2 On(const Arch& arch, float turn, float out) {
  const float radius = arch.curve + out;
  return {arch.half - arch.curve + radius * std::cos(turn),
          kArchSteps + arch.straight + radius * std::sin(turn)};
}

// A block from one turn to the next round the curve.
void AddVoussoir(std::vector<Face>& faces, const Arch& arch, float mirror,
                 float from, float to, float inner, float outer, float deep,
                 Color color) {
  const auto ring = [&](float turn) {
    const Vector2 near = On(arch, turn, inner);
    const Vector2 far = On(arch, turn, outer);
    return std::vector<Vector3>{{mirror * near.x, near.y, -deep},
                                {mirror * far.x, far.y, -deep},
                                {mirror * far.x, far.y, deep},
                                {mirror * near.x, near.y, deep}};
  };
  AddSolid(faces, ring(from), ring(to), color, color);
}

}  // namespace

float Arch::top() const {
  return kArchSteps + straight +
         std::sqrt(curve * curve - (curve - half) * (curve - half));
}

std::vector<Face> ArchStones(const Arch& arch, Color color, uint32_t seed) {
  std::vector<Face> faces;
  const Frame frame{.ahead = {0.0f, 0.0f, 1.0f}};
  const float wide = arch.half + arch.thick;
  int stone = 0;
  const auto shade = [&] { return Stone(color, seed, stone++); };
  // Two steps, down into the lava.
  AddBox(faces, frame, {-wide - 1.1f, -3.0f, -2.1f}, {wide + 1.1f, 0.2f, 2.1f},
         shade());
  AddBox(faces, frame, {-wide - 0.55f, 0.2f, -1.5f},
         {wide + 0.55f, kArchSteps, 1.5f}, shade());
  const float half_deep = arch.deep / 2.0f;
  for (const float mirror : {-1.0f, 1.0f}) {
    const auto block = [&](float low, float high, float inner, float outer,
                           float deep) {
      const Color own = shade();
      AddBox(faces, frame,
             {mirror < 0.0f ? -outer : inner, low + kGap / 2.0f, -deep},
             {mirror < 0.0f ? -inner : outer, high - kGap / 2.0f, deep}, own);
    };
    block(kArchSteps, kArchSteps + 0.5f, arch.half - 0.12f, wide + 0.16f,
          half_deep + 0.16f);
    const int courses =
        static_cast<int>(std::round((arch.straight - 0.5f) / kCourse));
    const float tall = (arch.straight - 0.5f) / static_cast<float>(courses);
    for (int k = 0; k < courses; ++k) {
      const float low = kArchSteps + 0.5f + static_cast<float>(k) * tall;
      const float in = 0.05f * Roll(seed, stone, 1);
      const float out = 0.09f * Roll(seed, stone, 2);
      const float deep = half_deep - 0.06f * Roll(seed, stone, 3);
      if (k + 1 == courses) {
        block(low, low + tall, arch.half - 0.1f, wide + 0.14f,
              half_deep + 0.12f);
      } else if (k % 2 == 0) {
        block(low, low + tall, arch.half + in, wide - out, deep);
      } else {
        const float split = arch.half + arch.thick * 0.5f;
        block(low, low + tall, arch.half + in, split - kGap / 2.0f, deep);
        block(low, low + tall, split + kGap / 2.0f, wide - out, deep);
      }
    }
    const Side side = SideOf(arch);
    const float step = side.last / kVoussoirs;
    const float gap = kGap / arch.curve;
    for (int k = 0; k < kVoussoirs; ++k) {
      const float from = static_cast<float>(k) * step;
      // The last ones meet the keystone short of the top.
      const float to = from + (k + 1 == kVoussoirs ? 0.72f * step : step) - gap;
      AddVoussoir(faces, arch, mirror, from + gap, to,
                  0.05f * Roll(seed, stone, 1),
                  arch.thick - 0.1f * Roll(seed, stone, 2),
                  half_deep - 0.06f * Roll(seed, stone, 3), shade());
    }
  }
  // The keystone.
  const float top = arch.top();
  const auto wedge = [&](float y, float half, float deep) {
    return std::vector<Vector3>{
        {-half, y, -deep}, {half, y, -deep}, {half, y, deep}, {-half, y, deep}};
  };
  AddSolid(faces, wedge(top - 0.14f, 0.2f, half_deep + 0.12f),
           wedge(top + arch.thick + 0.32f, 0.44f, half_deep + 0.12f), shade(),
           shade());
  return faces;
}

std::vector<Face> ArchCore(const Arch& arch) {
  std::vector<Face> faces;
  const Frame frame{.ahead = {0.0f, 0.0f, 1.0f}};
  const float deep = arch.deep / 2.0f - kInside;
  const float inner = arch.half + kInside;
  const float outer = arch.half + arch.thick - kInside - 0.05f;
  for (const float mirror : {-1.0f, 1.0f}) {
    AddBox(faces, frame, {mirror < 0.0f ? -outer : inner, kArchSteps, -deep},
           {mirror < 0.0f ? -inner : outer, kArchSteps + arch.straight, deep},
           WHITE);
    const Side side = SideOf(arch);
    const float step = side.last / kVoussoirs;
    for (int k = 0; k < kVoussoirs; ++k) {
      AddVoussoir(faces, arch, mirror, static_cast<float>(k) * step,
                  static_cast<float>(k + 1) * step, kInside,
                  arch.thick - kInside - 0.05f, deep, WHITE);
    }
  }
  return faces;
}

std::vector<Vector2> ArchRim(const Arch& arch, int sides) {
  std::vector<Vector2> rim = {{-arch.half, kArchSteps}};
  const float last = SideOf(arch).last;
  for (int k = 0; k < sides; ++k) {
    const Vector2 at = On(
        arch, last * static_cast<float>(k) / static_cast<float>(sides), 0.0f);
    rim.push_back({-at.x, at.y});
  }
  rim.push_back({0.0f, arch.top()});
  for (int k = sides - 1; k >= 0; --k) {
    rim.push_back(On(
        arch, last * static_cast<float>(k) / static_cast<float>(sides), 0.0f));
  }
  rim.push_back({arch.half, kArchSteps});
  return rim;
}

std::vector<ArchRune> ArchRunes(const Arch& arch) {
  // In meters, just off the face of the stones that stand out the most.
  constexpr float kOff = 0.012f;
  const float half_deep = arch.deep / 2.0f;
  const int courses =
      static_cast<int>(std::round((arch.straight - 0.5f) / kCourse));
  const float tall = (arch.straight - 0.5f) / static_cast<float>(courses);
  const Side side = SideOf(arch);
  std::vector<ArchRune> runes;
  for (const float mirror : {-1.0f, 1.0f}) {
    runes.push_back({.at = {mirror * (arch.half + 0.5f * arch.thick),
                            kArchSteps + arch.straight - 0.5f * tall,
                            half_deep + 0.12f + kOff},
                     .step = 0});
    for (int k = 0; k < kVoussoirs; ++k) {
      const float into = k + 1 == kVoussoirs ? 0.36f : 0.5f;
      const float turn =
          (static_cast<float>(k) + into) * side.last / kVoussoirs;
      const Vector2 at = On(arch, turn, 0.48f * arch.thick);
      runes.push_back(
          {.at = {mirror * at.x, at.y, half_deep + kOff},
           .lean = mirror * (std::numbers::pi_v<float> / 2.0f - turn),
           .step = k + 1});
    }
  }
  runes.push_back({.at = {0.0f, arch.top() + 0.5f * arch.thick + 0.08f,
                          half_deep + 0.12f + kOff},
                   .step = kArchRuneSteps - 1});
  return runes;
}

std::vector<Face> BrazierStones(Color color, uint32_t seed) {
  constexpr int kSides = 8;
  std::vector<Face> faces;
  const Frame frame;
  const auto ring = [&](float y, float radius) {
    return Around(frame, {0.0f, y, 0.0f}, radius, kSides, 0.2f);
  };
  struct Step {
    float y;
    float radius;
  };
  const std::vector<Step> steps = {
      {-0.4f, 0.46f}, {0.14f, 0.42f}, {0.14f, 0.24f}, {0.62f, 0.17f},
      {0.7f, 0.27f},  {1.0f, 0.56f},  {1.08f, 0.56f}};
  for (std::size_t k = 0; k + 1 < steps.size(); ++k) {
    if (steps[k].y == steps[k + 1].y) {
      continue;
    }
    const Color own = Stone(color, seed, static_cast<int>(k));
    AddSolid(faces, ring(steps[k].y, steps[k].radius),
             ring(steps[k + 1].y, steps[k + 1].radius), own, own);
  }
  return faces;
}

}  // namespace nanommo
