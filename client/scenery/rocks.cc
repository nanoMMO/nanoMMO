#include "client/scenery/rocks.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// As a share of a rock's width, where the ground is looked at for its foot.
constexpr float kFoot = 0.25f;

// The same numbers from a seed on each computer.
class Dice {
 public:
  explicit Dice(uint32_t seed) : seed_(seed) {}

  float Between(float low, float high) {
    const uint32_t hash = Hash(seed_, next_++, 7);
    return low + (high - low) * static_cast<float>(hash >> 8) / 16777216.0f;
  }

 private:
  uint32_t seed_;
  int32_t next_ = 0;
};

float Smooth(float t) {
  const float clamped = std::clamp(t, 0.0f, 1.0f);
  return clamped * clamped * (3.0f - 2.0f * clamped);
}

float Lattice(uint32_t seed, int32_t x, int32_t y, int32_t z) {
  return static_cast<float>(Hash(Hash(seed, x, y), z, 0) >> 8) *
             (2.0f / 16777215.0f) -
         1.0f;
}

// Value noise, from -1 to 1.
float Noise3(uint32_t seed, Vector3 at) {
  const Vector3 low{std::floor(at.x), std::floor(at.y), std::floor(at.z)};
  const auto x = static_cast<int32_t>(low.x);
  const auto y = static_cast<int32_t>(low.y);
  const auto z = static_cast<int32_t>(low.z);
  const float u = Smooth(at.x - low.x);
  const float v = Smooth(at.y - low.y);
  const float w = Smooth(at.z - low.z);
  const auto along = [&](int32_t up, int32_t back) {
    return Lerp(Lattice(seed, x, y + up, z + back),
                Lattice(seed, x + 1, y + up, z + back), u);
  };
  return Lerp(Lerp(along(0, 0), along(1, 0), v),
              Lerp(along(0, 1), along(1, 1), v), w);
}

// On a sphere of radius 1, with triangles anticlockwise from outside.
struct Ball {
  std::vector<Vector3> corners;
  std::vector<std::array<int, 3>> faces;
};

Ball Icosphere(int levels) {
  constexpr float kPhi = std::numbers::phi_v<float>;
  Ball ball;
  for (const Vector3& corner : std::array<Vector3, 12>{{
           {-1.0f, kPhi, 0.0f},
           {1.0f, kPhi, 0.0f},
           {-1.0f, -kPhi, 0.0f},
           {1.0f, -kPhi, 0.0f},
           {0.0f, -1.0f, kPhi},
           {0.0f, 1.0f, kPhi},
           {0.0f, -1.0f, -kPhi},
           {0.0f, 1.0f, -kPhi},
           {kPhi, 0.0f, -1.0f},
           {kPhi, 0.0f, 1.0f},
           {-kPhi, 0.0f, -1.0f},
           {-kPhi, 0.0f, 1.0f},
       }}) {
    ball.corners.push_back(Vector3Normalize(corner));
  }
  ball.faces = {
      {0, 11, 5}, {0, 5, 1},  {0, 1, 7},   {0, 7, 10}, {0, 10, 11},
      {1, 5, 9},  {5, 11, 4}, {11, 10, 2}, {10, 7, 6}, {7, 1, 8},
      {3, 9, 4},  {3, 4, 2},  {3, 2, 6},   {3, 6, 8},  {3, 8, 9},
      {4, 9, 5},  {2, 4, 11}, {6, 2, 10},  {8, 6, 7},  {9, 8, 1},
  };
  for (int level = 0; level < levels; ++level) {
    std::map<std::pair<int, int>, int> middles;
    const auto middle = [&](int a, int b) {
      const std::pair<int, int> edge = std::minmax(a, b);
      const auto found = middles.find(edge);
      if (found != middles.end()) {
        return found->second;
      }
      const Vector3 between =
          Vector3Normalize(Vector3Lerp(ball.corners[a], ball.corners[b], 0.5f));
      ball.corners.push_back(between);
      const int added = static_cast<int>(ball.corners.size()) - 1;
      middles.emplace(edge, added);
      return added;
    };
    std::vector<std::array<int, 3>> split;
    for (const auto& [a, b, c] : ball.faces) {
      const int ab = middle(a, b);
      const int bc = middle(b, c);
      const int ca = middle(c, a);
      split.push_back({a, ab, ca});
      split.push_back({b, bc, ab});
      split.push_back({c, ca, bc});
      split.push_back({ab, bc, ca});
    }
    ball.faces = std::move(split);
  }
  return ball;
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
  Dice dice(seed);
  const bool boulder = metres >= Terrain::kBoulder;
  Ball ball = Icosphere(boulder ? 2 : 1);

  const Vector3 offset{dice.Between(0.0f, 64.0f), dice.Between(0.0f, 64.0f),
                       dice.Between(0.0f, 64.0f)};
  const float lumpy = dice.Between(0.18f, 0.3f);
  for (Vector3& corner : ball.corners) {
    const Vector3 at = Vector3Add(Vector3Scale(corner, 1.1f), offset);
    const float bump = lumpy * Noise3(seed, at) +
                       0.35f * lumpy * Noise3(seed + 1, Vector3Scale(at, 2.6f));
    corner = Vector3Scale(corner, 1.0f + bump);
  }

  const int cuts = 4 + static_cast<int>(dice.Between(0.0f, 3.99f));
  std::vector<std::pair<Vector3, float>> planes;
  for (int cut = 0; cut < cuts; ++cut) {
    const float around = dice.Between(0.0f, kTurn);
    const float rise =
        cut == 0 ? dice.Between(0.75f, 1.0f) : dice.Between(-0.3f, 0.6f);
    const float level = std::sqrt(1.0f - rise * rise);
    const Vector3 out{level * std::cos(around), rise, level * std::sin(around)};
    const float depth =
        cut == 0 ? dice.Between(0.45f, 0.65f) : dice.Between(0.5f, 0.78f);
    for (Vector3& corner : ball.corners) {
      const float past = Vector3DotProduct(corner, out) - depth;
      if (past > 0.0f) {
        corner = Vector3Subtract(corner, Vector3Scale(out, past));
      }
    }
    planes.push_back({out, depth});
  }
  // The faces of one cut share a shade.
  std::vector<uint32_t> on(ball.corners.size(), 0);
  for (std::size_t k = 0; k < ball.corners.size(); ++k) {
    for (std::size_t cut = 0; cut < planes.size(); ++cut) {
      const auto& [out, depth] = planes[cut];
      if (std::abs(Vector3DotProduct(ball.corners[k], out) - depth) < 1e-4f) {
        on[k] |= 1u << cut;
      }
    }
  }
  std::vector<float> cut_shades;
  cut_shades.reserve(planes.size());
  for (std::size_t cut = 0; cut < planes.size(); ++cut) {
    cut_shades.push_back(dice.Between(0.84f, 1.14f));
  }
  for (Vector3& corner : ball.corners) {
    corner.y = std::max(corner.y, -0.6f);
  }

  const float tall =
      boulder ? dice.Between(0.55f, 0.8f) : dice.Between(0.45f, 0.7f);
  const float wide = dice.Between(0.75f, 0.95f);
  const float lean = dice.Between(-0.12f, 0.12f);
  float reach = 0.0f;
  float lowest = std::numeric_limits<float>::max();
  float highest = std::numeric_limits<float>::lowest();
  for (Vector3& corner : ball.corners) {
    corner = Vector3RotateByAxisAngle(
        {corner.x, corner.y * tall, corner.z * wide}, {0.0f, 0.0f, 1.0f}, lean);
    reach =
        std::max(reach, std::sqrt(corner.x * corner.x + corner.z * corner.z));
    lowest = std::min(lowest, corner.y);
    highest = std::max(highest, corner.y);
  }
  const float scale = metres / (2.0f * reach);
  const float height = (highest - lowest) * scale;
  const float lift = -kRockSunk * height - lowest * scale;
  for (Vector3& corner : ball.corners) {
    corner = {corner.x * scale, corner.y * scale + lift, corner.z * scale};
  }

  const Vector3 patches{dice.Between(0.0f, 64.0f), dice.Between(0.0f, 64.0f),
                        dice.Between(0.0f, 64.0f)};
  std::vector<Face> faces;
  faces.reserve(ball.faces.size());
  for (const auto& [a, b, c] : ball.faces) {
    const Vector3 pa = ball.corners[a];
    const Vector3 pb = ball.corners[b];
    const Vector3 pc = ball.corners[c];
    const Vector3 normal = FaceNormal(pa, pb, pc);
    const Vector3 middle =
        Vector3Scale(Vector3Add(Vector3Add(pa, pb), pc), 1.0f / 3.0f);
    const uint32_t cut = on[a] & on[b] & on[c];
    const float shade = cut != 0 ? cut_shades[std::countr_zero(cut)] *
                                       dice.Between(0.97f, 1.03f)
                                 : dice.Between(0.86f, 1.1f);
    const float warm = dice.Between(-0.03f, 0.03f);
    Color color = Shaded(stones.color, shade * (1.0f + warm), shade,
                         shade * (1.0f - warm));
    const float low = 1.0f - Smooth(middle.y / (0.3f * height));
    color = ColorLerp(color, stones.foot, stones.foot_share * low);
    const float up = Smooth((normal.y - 0.35f) / 0.5f);
    const float patch =
        Smooth((Noise3(seed + 2, Vector3Add(Vector3Scale(middle, 3.0f / metres),
                                            patches)) +
                0.3f) /
               0.5f);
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
