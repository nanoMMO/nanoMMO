#include "client/figures/shields.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/arts.h"
#include "client/figures/swords.h"
#include "common/content/weapons.h"

namespace nanommo {

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

constexpr int kRows = 11;
constexpr int kColumns = 8;
constexpr float kBoard = 0.02f;

// Horizontal rise and sideways reach of a horn, in lengths of it.
constexpr float kHornRises = 0.86f;
constexpr float kHornReaches = 0.42f;

enum Die : uint8_t { kPlank, kPatch, kNick, kTurn, kFork, kKnob };

class Forge {
 public:
  Forge(const items::Shield& shield, float length)
      : shield_(Filled(shield)),
        tall_(length - kHornRises * shield_.horns()),
        half_(0.5f * shield_.width() - 0.5f * shield_.rim()) {}

  std::vector<Face> Whole() {
    Board();
    Rim();
    if (shield_.ribs() > 0) {
      Ribs();
    }
    Cracks();
    Boss();
    Horns();
    Grip();
    return std::move(faces_);
  }

 private:
  bool tower() const { return shield_.shape() == items::Shield::SHAPE_TOWER; }

  float Dice(uint32_t i, Die die) const { return Random(kSeed, 0, i, die); }

  // Half the width, as a share of the whole shield's.
  float WideAt(float v) const {
    if (tower()) {
      const float foot = std::min(v / 0.3f, 1.0f);
      return (0.42f + 0.58f * std::sin(0.5f * kPi * foot)) *
             (0.93f + 0.07f * std::cos(2.0f * kPi * (v - 0.95f)));
    }
    const float foot = std::min(v / 0.62f, 1.0f);
    const float ear = std::max((v - 0.7f) / 0.3f, 0.0f);
    return std::pow(std::sin(0.5f * kPi * foot), 0.9f) *
           (0.94f + 0.06f * ear * ear);
  }

  // Of a column, as a share of the whole shield's.
  float TopAt(float s) const {
    if (tower()) {
      return 1.0f - 0.05f * s * s;
    }
    const float dip = std::sin(kPi * s);
    return 1.0f - 0.075f * dip * dip;
  }

  // `s` goes from -1 to 1 across and `v` from 0 to 1 up.
  Vector3 At(float s, float v, float out = 0.0f) const {
    const float round =
        0.45f + 0.55f * std::sin(kPi * std::min(v + 0.1f, 1.0f));
    const float bulge =
        shield_.bulge() * (1.0f - std::pow(std::abs(s), 1.35f)) * round;
    return {s * half_ * WideAt(v), tall_ * v * TopAt(s), bulge + out};
  }

  void Quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 inside,
            Color color) {
    for (const auto& [p, q, r] :
         {std::array<Vector3, 3>{a, b, c}, std::array<Vector3, 3>{a, c, d}}) {
      if (Vector3Length(Vector3CrossProduct(Vector3Subtract(q, p),
                                            Vector3Subtract(r, p))) > 1e-7f) {
        AddFacing(faces_, p, q, r, inside, color);
      }
    }
  }

  void Board() {
    const Color face = GetColor(shield_.face());
    for (int column = 0; column < kColumns; ++column) {
      const float left = -1.0f + 2.0f * static_cast<float>(column) / kColumns;
      const float right = left + 2.0f / kColumns;
      const float plank = 0.3f * (Dice(column, kPlank) - 0.5f);
      for (int row = 0; row < kRows; ++row) {
        const float low = static_cast<float>(row) / kRows;
        const float high = low + 1.0f / kRows;
        const float patch =
            0.16f * (Dice(row * kColumns + column, kPatch) - 0.5f);
        const std::array<Vector3, 4> front = {At(left, low), At(right, low),
                                              At(right, high), At(left, high)};
        std::array<Vector3, 4> back = front;
        for (Vector3& corner : back) {
          corner.z -= kBoard;
        }
        const Vector3 inside = Vector3Lerp(front[0], back[2], 0.5f);
        Quad(front[0], front[1], front[2], front[3], inside,
             ColorBrightness(face, plank + patch));
        Quad(back[0], back[1], back[2], back[3], inside,
             ColorBrightness(GetColor(shield_.back()), plank + patch));
      }
    }
  }

  // Up the left side, over the top and down the right one.
  std::vector<Vector3> Outline() const {
    std::vector<Vector3> path;
    constexpr int kSide = 9;
    constexpr int kTop = 8;
    for (int k = 0; k <= kSide; ++k) {
      path.push_back(At(-1.0f, static_cast<float>(k) / kSide));
    }
    for (int k = 1; k < kTop; ++k) {
      path.push_back(At(-1.0f + 2.0f * static_cast<float>(k) / kTop, 1.0f));
    }
    for (int k = kSide; k >= 0; --k) {
      path.push_back(At(1.0f, static_cast<float>(k) / kSide));
    }
    if (tower()) {
      for (int k = 1; k <= 4; ++k) {
        path.push_back(At(1.0f - 0.5f * static_cast<float>(k), 0.0f));
      }
    }
    return path;
  }

  void Rim() {
    const Color steel = GetColor(shield_.steel());
    const std::vector<Vector3> path = Outline();
    std::vector<Vector2> radii;
    std::vector<Color> colors;
    for (std::size_t k = 0; k < path.size(); ++k) {
      const auto i = static_cast<uint32_t>(k);
      const float thick =
          0.5f * shield_.rim() * (0.86f + 0.34f * Dice(i, kNick));
      radii.push_back({thick, 0.62f * thick});
      if (k + 1 < path.size()) {
        colors.push_back(
            ColorBrightness(steel, 0.3f * (Dice(i, kPatch) - 0.5f)));
      }
    }
    AddBar(faces_, path, radii, 6, 0.0f, colors);
  }

  // A spine with ribs that hang from it on both sides.
  void Ribs() {
    const Color bone = GetColor(shield_.steel());
    std::vector<Vector3> path;
    std::vector<Vector2> radii;
    std::vector<Color> colors;
    constexpr int kKnobs = 9;
    for (int k = 0; k <= 2 * kKnobs; ++k) {
      const float v = 0.05f + 0.92f * static_cast<float>(k) / (2 * kKnobs);
      const float thick = shield_.rim() * (k % 2 == 0 ? 0.36f : 0.66f);
      path.push_back(At(0.0f, v, 0.55f * thick));
      radii.push_back({thick, thick});
      if (k > 0) {
        colors.push_back(ColorBrightness(bone, k % 2 == 0 ? -0.08f : 0.06f));
      }
    }
    AddBar(faces_, path, radii, 6, 0.0f, colors);
    const int pairs = static_cast<int>(shield_.ribs());
    for (int pair = 0; pair < pairs; ++pair) {
      const float at = 0.92f - 0.72f * static_cast<float>(pair) / pairs;
      for (const float side : {-1.0f, 1.0f}) {
        const auto i = static_cast<uint32_t>(4 * pair + (side > 0.0f ? 2 : 0));
        constexpr int kParts = 6;
        std::vector<Vector3> rib;
        std::vector<Vector2> thick;
        for (int k = 0; k <= kParts; ++k) {
          const float u = static_cast<float>(k) / kParts;
          const float v = at + 0.05f * std::sin(kPi * u) -
                          (0.13f + 0.05f * Dice(i, kTurn)) * u * u;
          const float wide = shield_.rim() * (0.52f - 0.2f * u) *
                             (0.9f + 0.2f * Dice(i + 1, kNick));
          rib.push_back(At(side * 0.96f * u, v, 0.45f * wide));
          thick.push_back({wide, 0.8f * wide});
        }
        AddBar(faces_, rib, thick, 5, 0.0f,
               std::vector<Color>(
                   kParts,
                   ColorBrightness(bone, 0.24f * (Dice(i, kPatch) - 0.6f))));
      }
    }
  }

  // One from an upper corner to the foot, and others that fork from it.
  void Cracks() {
    const Color edge = GetColor(shield_.edge());
    const auto forks = static_cast<uint32_t>(shield_.cracks());
    if (forks == 0) {
      return;
    }
    constexpr int kParts = 11;
    constexpr float kWide = 0.013f;
    std::vector<Vector2> main;
    for (uint32_t k = 0; k <= kParts; ++k) {
      const float u = static_cast<float>(k) / kParts;
      const float aside = k % 2 == 0 ? 0.13f : -0.13f;
      main.push_back({-0.62f + 0.9f * u + aside * (0.5f + Dice(k, kTurn)),
                      0.99f - 0.9f * u});
    }
    for (int k = 1; k <= kParts; ++k) {
      const auto wide = [&](int at) {
        return kWide * (1.0f - 0.7f * static_cast<float>(at) / kParts);
      };
      Ribbon(main[k - 1], main[k], wide(k - 1), wide(k), edge);
    }
    for (uint32_t fork = 1; fork < forks; ++fork) {
      const Vector2 from = main[1 + (fork * 3) % (kParts - 2)];
      const float side = fork % 2 == 0 ? -1.0f : 1.0f;
      const float reach = 0.3f + 0.4f * Dice(fork, kFork);
      Vector2 last = from;
      constexpr int kSteps = 3;
      for (int k = 1; k <= kSteps; ++k) {
        const float u = static_cast<float>(k) / kSteps;
        const float bend = 0.1f * (Dice(8 * fork + k, kPlank) - 0.3f);
        const Vector2 at{std::clamp(from.x + side * reach * u, -0.95f, 0.95f),
                         std::clamp(from.y - 0.16f * u + bend, 0.03f, 0.97f)};
        Ribbon(last, at, 0.6f * kWide * (1.0f - 0.8f * (u - 1.0f / kSteps)),
               0.6f * kWide * (1.0f - 0.8f * u), edge);
        last = at;
      }
    }
  }

  void Ribbon(Vector2 from, Vector2 to, float wide, float narrow, Color color) {
    const Vector3 a = At(from.x, from.y, 0.004f);
    const Vector3 b = At(to.x, to.y, 0.004f);
    const Vector3 along = Vector3Subtract(b, a);
    const Vector3 across =
        Vector3Normalize(Vector3CrossProduct({0.0f, 0.0f, 1.0f}, along));
    const Vector3 inside =
        Vector3Subtract(Vector3Lerp(a, b, 0.5f), {0.0f, 0.0f, 0.1f});
    Quad(Vector3Add(a, Vector3Scale(across, wide)),
         Vector3Subtract(a, Vector3Scale(across, wide)),
         Vector3Subtract(b, Vector3Scale(across, narrow)),
         Vector3Add(b, Vector3Scale(across, narrow)), inside, color);
  }

  void Boss() {
    const float spike = shield_.boss();
    if (spike <= 0.0f) {
      return;
    }
    const Color steel = GetColor(shield_.steel());
    const Vector3 at = At(0.0f, kMiddle);
    const float round = 0.26f * half_;
    AddBar(faces_,
           {{at.x, at.y, at.z - 0.03f},
            {at.x, at.y, at.z + 0.012f},
            {at.x, at.y, at.z + 0.03f},
            {at.x, at.y, at.z + 0.04f},
            {at.x, at.y, at.z + 0.04f + spike}},
           {{round, round},
            {round, round},
            {0.62f * round, 0.62f * round},
            {0.34f * round, 0.34f * round},
            {0.002f, 0.002f}},
           7, 0.3f,
           {steel, ColorBrightness(steel, 0.14f), ColorBrightness(steel, -0.1f),
            ColorBrightness(steel, 0.2f)});
  }

  void Horns() {
    const float length = shield_.horns();
    if (length <= 0.0f) {
      return;
    }
    const Color bone = GetColor(shield_.steel());
    for (const float side : {-1.0f, 1.0f}) {
      const Vector3 root = At(side * 0.86f, 0.93f);
      constexpr int kParts = 6;
      std::vector<Vector3> path;
      std::vector<Vector2> radii;
      std::vector<Color> colors;
      for (int k = 0; k <= kParts; ++k) {
        const float u = static_cast<float>(k) / kParts;
        path.push_back(
            {root.x + side * length * kHornReaches * std::sin(0.72f * kPi * u),
             root.y + (0.07f * tall_ + kHornRises * length) * u * u *
                          (1.6f - 0.6f * u),
             root.z + 0.1f * length * std::sin(kPi * u)});
        const float thick =
            shield_.rim() * (0.95f * std::pow(1.0f - u, 0.75f) + 0.02f);
        radii.push_back({thick, thick});
        if (k > 0) {
          colors.push_back(ColorBrightness(
              bone, 0.06f - 0.5f * u + 0.1f * (Dice(k, kKnob) - 0.5f)));
        }
      }
      AddBar(faces_, path, radii, 6, 0.0f, colors);
    }
  }

  // Across the back, behind the fist.
  void Grip() {
    const Color strap = ColorBrightness(GetColor(shield_.back()), -0.35f);
    const float back = At(0.0f, kMiddle).z - kBoard;
    for (const float v : {kMiddle - 0.12f, kMiddle + 0.1f}) {
      const float y = tall_ * v;
      const float wide = 0.34f * half_;
      AddBar(
          faces_,
          {{-wide, y, back + 0.004f},
           {-0.7f * wide, y, back - 0.03f},
           {0.7f * wide, y, back - 0.03f},
           {wide, y, back + 0.004f}},
          {{0.02f, 0.006f}, {0.02f, 0.006f}, {0.02f, 0.006f}, {0.02f, 0.006f}},
          4, 0.25f * kPi, {strap, strap, strap});
    }
  }

  static constexpr uint32_t kSeed = 5;
  // Of the height, where the arm is behind it.
  static constexpr float kMiddle = 0.6f;

  items::Shield shield_;
  float tall_;
  float half_;
  std::vector<Face> faces_;
};

}  // namespace

std::vector<Face> ForgeShield(const items::Shield& shield, float length) {
  return Forge(shield, length).Whole();
}

}  // namespace nanommo
