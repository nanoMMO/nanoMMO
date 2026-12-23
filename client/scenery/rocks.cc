#include "client/scenery/rocks.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

#include <raymath.h>

#include "common/terrain/rock_shape.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// As a share of a rock's width, where the ground is looked at for its foot.
constexpr float kFoot = 0.25f;

float Smooth(float t) {
  const float clamped = std::clamp(t, 0.0f, 1.0f);
  return clamped * clamped * (3.0f - 2.0f * clamped);
}

Color Shaded(Color color, float red, float green, float blue) {
  const auto scaled = [](unsigned char value, float share) {
    return static_cast<unsigned char>(
        std::clamp(static_cast<float>(value) * share, 0.0f, 255.0f));
  };
  return {scaled(color.r, red), scaled(color.g, green), scaled(color.b, blue),
          color.a};
}

}  // namespace

Stones StonesOf(const world::Stones& stones) {
  const auto color = [](uint32_t rgba) {
    return Color{static_cast<unsigned char>(rgba >> 24),
                 static_cast<unsigned char>(rgba >> 16),
                 static_cast<unsigned char>(rgba >> 8),
                 static_cast<unsigned char>(rgba)};
  };
  return {.color = color(stones.color()),
          .top = color(stones.top()),
          .top_share = stones.top_share(),
          .foot = color(stones.foot()),
          .foot_share = stones.foot_share()};
}

std::vector<Face> GrowRock(uint32_t seed, float metres, const Stones& stones) {
  RockDice dice(seed);
  const RockShape shape = ShapeOfRock(seed, metres, dice);
  const float height = shape.height;

  const Vector3 patches{dice.Between(0.0f, 64.0f), dice.Between(0.0f, 64.0f),
                        dice.Between(0.0f, 64.0f)};
  std::vector<Face> faces;
  faces.reserve(shape.faces.size());
  const auto corner = [&shape](int k) {
    const Point& at = shape.corners[k];
    return Vector3{at.x, at.y, at.z};
  };
  for (const auto& [a, b, c] : shape.faces) {
    const Vector3 pa = corner(a);
    const Vector3 pb = corner(b);
    const Vector3 pc = corner(c);
    const Vector3 normal = FaceNormal(pa, pb, pc);
    const Vector3 middle =
        Vector3Scale(Vector3Add(Vector3Add(pa, pb), pc), 1.0f / 3.0f);
    const uint32_t cut = shape.cuts[a] & shape.cuts[b] & shape.cuts[c];
    const float shade = cut != 0 ? shape.shades[std::countr_zero(cut)] *
                                       dice.Between(0.97f, 1.03f)
                                 : dice.Between(0.86f, 1.1f);
    const float warm = dice.Between(-0.03f, 0.03f);
    Color color = Shaded(stones.color, shade * (1.0f + warm), shade,
                         shade * (1.0f - warm));
    const float low = 1.0f - Smooth(middle.y / (0.3f * height));
    color = ColorLerp(color, stones.foot, stones.foot_share * low);
    const float up = Smooth((normal.y - 0.35f) / 0.5f);
    const Vector3 grain =
        Vector3Add(Vector3Scale(middle, 3.0f / metres), patches);
    const float patch =
        Smooth((Noise3(seed + 2, {grain.x, grain.y, grain.z}) + 0.3f) / 0.5f);
    color = ColorLerp(color, Shaded(stones.top, shade, shade, shade),
                      stones.top_share * up * patch);
    faces.push_back({.a = pa, .b = pb, .c = pc, .color = color});
  }
  return faces;
}

Matrix RockTransform(const Rock& rock, const Terrain& terrain) {
  float ground = terrain.Height(rock.x, rock.z);
  const float out = kFoot * rock.size;
  for (int k = 0; k < 6; ++k) {
    const float angle = kTurn * static_cast<float>(k) / 6.0f;
    ground = std::min(ground, terrain.Height(rock.x + out * std::cos(angle),
                                             rock.z + out * std::sin(angle)));
  }
  // Lodged in a cliff, its foot goes into the face and not straight down.
  constexpr float kCliff = 1.0f;
  constexpr float kSheer = 1.6f;
  constexpr float kLodged = 0.12f;
  const float middle = terrain.Height(rock.x, rock.z);
  const Vector2 rise{(terrain.Height(rock.x + out, rock.z) -
                      terrain.Height(rock.x - out, rock.z)) /
                         (2.0f * out),
                     (terrain.Height(rock.x, rock.z + out) -
                      terrain.Height(rock.x, rock.z - out)) /
                         (2.0f * out)};
  const float lean = Smooth((Vector2Length(rise) - kCliff) / (kSheer - kCliff));
  if (lean <= 0.0f) {
    return MatrixMultiply(MatrixRotateY(rock.yaw),
                          MatrixTranslate(rock.x, ground, rock.z));
  }
  const Vector3 up{0.0f, 1.0f, 0.0f};
  const Vector3 face = Vector3Normalize({-rise.x, 1.0f, -rise.y});
  const Vector3 on = Vector3Subtract({rock.x, middle, rock.z},
                                     Vector3Scale(face, kLodged * rock.size));
  const Vector3 at = Vector3Lerp({rock.x, ground, rock.z}, on, lean);
  return MatrixMultiply(
      MatrixMultiply(MatrixRotateY(rock.yaw),
                     QuaternionToMatrix(QuaternionFromVector3ToVector3(
                         up, Vector3Normalize(Vector3Lerp(up, face, lean))))),
      MatrixTranslate(at.x, at.y, at.z));
}

}  // namespace nanommo
