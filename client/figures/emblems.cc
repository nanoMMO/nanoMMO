#include "client/figures/emblems.h"

#include <array>
#include <cmath>
#include <functional>
#include <utility>

#include <raylib.h>
#include <raymath.h>

namespace nanommo {

namespace {

using Fill = std::function<void(Vector2, Vector2, Vector2, Vector2)>;

Vector2 On(float radius, float angle) {
  return {radius * std::cos(angle), radius * std::sin(angle)};
}

void Hoop(float radius, float wide, int steps, const Fill& fill) {
  const float turn = 2.0f * PI / static_cast<float>(steps);
  for (int k = 0; k < steps; ++k) {
    const float from = turn * static_cast<float>(k);
    const float to = turn * static_cast<float>(k + 1);
    fill(On(radius - wide / 2.0f, from), On(radius - wide / 2.0f, to),
         On(radius + wide / 2.0f, to), On(radius + wide / 2.0f, from));
  }
}

void Stroke(Vector2 from, Vector2 to, float wide, int pieces,
            const Fill& fill) {
  const Vector2 along = Vector2Normalize(Vector2Subtract(to, from));
  const Vector2 aside{-0.5f * wide * along.y, 0.5f * wide * along.x};
  for (int k = 0; k < pieces; ++k) {
    const auto at = [&](int step) {
      return Vector2Lerp(from, to,
                         static_cast<float>(step) / static_cast<float>(pieces));
    };
    fill(Vector2Subtract(at(k), aside), Vector2Subtract(at(k + 1), aside),
         Vector2Add(at(k + 1), aside), Vector2Add(at(k), aside));
  }
}

void Leaf(Vector2 from, float way, float length, float wide, const Fill& fill) {
  const Vector2 along = On(length, way);
  const Vector2 across = On(wide / 2.0f, way + PI / 2.0f);
  const Vector2 waist = Vector2Add(from, Vector2Scale(along, 0.45f));
  fill(from, Vector2Subtract(waist, across), Vector2Add(from, along),
       Vector2Add(waist, across));
}

// Twice the signed area, below 0 for the quads of the cloth.
float Turn(const std::array<Vector2, 4>& quad) {
  const Vector2 across = Vector2Subtract(quad[2], quad[0]);
  const Vector2 down = Vector2Subtract(quad[3], quad[1]);
  return across.x * down.y - across.y * down.x;
}

}  // namespace

void TraceEmblem(factions::Emblem emblem, const Fill& fill) {
  switch (emblem) {
    case factions::EMBLEM_OLIVE: {
      constexpr int kPairs = 4;
      Stroke({0.0f, -1.0f}, {0.0f, 0.55f}, 0.1f, 5, fill);
      for (int k = 0; k < kPairs; ++k) {
        const float up = -0.72f + 0.36f * static_cast<float>(k);
        for (const float side : {-1.0f, 1.0f}) {
          Leaf({0.0f, up}, PI / 2.0f - side * 0.85f, 0.68f, 0.26f, fill);
        }
      }
      Leaf({0.0f, 0.45f}, PI / 2.0f, 0.6f, 0.26f, fill);
      break;
    }
    case factions::EMBLEM_WHEEL: {
      constexpr int kSpokes = 8;
      Hoop(0.9f, 0.18f, 28, fill);
      Hoop(0.2f, 0.15f, 12, fill);
      for (int k = 0; k < kSpokes; ++k) {
        const float angle = 2.0f * PI * static_cast<float>(k) / kSpokes;
        Stroke(On(0.24f, angle), On(0.85f, angle), 0.11f, 3, fill);
      }
      break;
    }
    case factions::EMBLEM_LAUREL: {
      constexpr int kLeaves = 7;
      constexpr int kPoints = 5;
      for (const float side : {-1.0f, 1.0f}) {
        for (int k = 0; k < kLeaves; ++k) {
          const float angle =
              -PI / 2.0f + side * (0.2f + 0.36f * static_cast<float>(k));
          for (const float lean : {-0.5f, 0.5f}) {
            Leaf(On(0.84f, angle), angle + side * (PI / 2.0f + lean), 0.42f,
                 0.2f, fill);
          }
        }
      }
      for (int k = 0; k < kPoints; ++k) {
        const float angle =
            PI / 2.0f + 2.0f * PI * static_cast<float>(k) / kPoints;
        fill({0.0f, 0.0f}, On(0.18f, angle - PI / kPoints), On(0.45f, angle),
             On(0.18f, angle + PI / kPoints));
      }
      break;
    }
    default:
      break;
  }
}

Color EmblemInk(Color cloth) {
  const float luma = (0.299f * static_cast<float>(cloth.r) +
                      0.587f * static_cast<float>(cloth.g) +
                      0.114f * static_cast<float>(cloth.b)) /
                     255.0f;
  return luma > 0.55f ? Color{74, 42, 26, 255} : Color{240, 214, 140, 255};
}

void TraceFlag(
    factions::Emblem emblem, int across, int down,
    const std::function<void(const std::array<Vector2, 4>&, Thread)>& fill) {
  constexpr float kHem = 0.055f;
  constexpr float kEmblem = 0.7f;
  constexpr float kMiddle = 0.41f;
  const auto corner = [&](int column, int row) {
    const float x =
        2.0f * static_cast<float>(column) / static_cast<float>(across) - 1.0f;
    const float foot = 1.0f - kFlagNotch * (1.0f - std::abs(x));
    return Vector2{x, row > down ? foot
                                 : (foot - kHem) * static_cast<float>(row) /
                                       static_cast<float>(down)};
  };
  for (int column = 0; column < across; ++column) {
    for (int row = 0; row <= down; ++row) {
      fill({corner(column, row + 1), corner(column + 1, row + 1),
            corner(column + 1, row), corner(column, row)},
           row == down ? Thread::kHem : Thread::kCloth);
    }
  }
  const auto sewn = [](Vector2 point) {
    return Vector2{kEmblem * point.x, kMiddle - kEmblem * kFlagHalf * point.y};
  };
  TraceEmblem(emblem, [&](Vector2 a, Vector2 b, Vector2 c, Vector2 d) {
    std::array<Vector2, 4> quad = {sewn(a), sewn(b), sewn(c), sewn(d)};
    if (Turn(quad) > 0.0f) {
      std::swap(quad[1], quad[3]);
    }
    fill(quad, Thread::kEmblem);
  });
}

}  // namespace nanommo
