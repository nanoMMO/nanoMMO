#include "client/figures/corruption.h"

#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include "gtest/gtest.h"

#include "client/render/cells.h"

namespace {

using nanommo::Cuboid;

constexpr float kPitch = 0.05f;

struct Body {
  std::vector<Vector3> corners;
  std::vector<Vector3> normals;
  Mesh mesh{};
};

Body Ellipsoid(Vector3 half) {
  Body body;
  constexpr int kRound = 24;
  constexpr int kUp = 12;
  const auto normal = [](int i, int j) {
    const float turn = 2.0f * PI * static_cast<float>(i) / kRound;
    const float up = PI * (static_cast<float>(j) / kUp - 0.5f);
    return Vector3{std::cos(up) * std::cos(turn), std::sin(up),
                   std::cos(up) * std::sin(turn)};
  };
  for (int j = 0; j < kUp; ++j) {
    for (int i = 0; i < kRound; ++i) {
      for (const auto& [di, dj] :
           {std::pair{0, 0}, {1, 1}, {1, 0}, {0, 0}, {0, 1}, {1, 1}}) {
        body.normals.push_back(normal(i + di, j + dj));
        body.corners.push_back(Vector3Multiply(body.normals.back(), half));
      }
    }
  }
  body.mesh.vertexCount = static_cast<int>(body.corners.size());
  body.mesh.triangleCount = body.mesh.vertexCount / 3;
  body.mesh.vertices = &body.corners[0].x;
  body.mesh.normals = &body.normals[0].x;
  return body;
}

TEST(Infest, CoversAPartOfABodyAroundOnePlace) {
  constexpr Vector3 kHalf{0.5f, 0.9f, 0.5f};
  const Body body = Ellipsoid(kHalf);
  const float surface = 4.0f * PI * 0.55f;
  for (uint32_t seed = 1; seed < 7; ++seed) {
    float covered = 0.0f;
    Vector3 middle{};
    float cells = 0.0f;
    for (const Cuboid& cell : nanommo::Infest(body.mesh, kPitch, seed)) {
      if (cell.kind != Cuboid::Kind::kBlack) {
        continue;
      }
      covered += 4.0f * nanommo::Axis(cell.half, (cell.axis + 1) % 3) *
                 nanommo::Axis(cell.half, (cell.axis + 2) % 3);
      middle = Vector3Add(middle, Vector3Divide(cell.middle, kHalf));
      cells += 1.0f;
    }
    EXPECT_GT(covered, 0.06f * surface) << seed;
    EXPECT_LT(covered, 0.36f * surface) << seed;
    EXPECT_GT(Vector3Length(middle) / cells, 0.45f) << seed;
  }
}

TEST(Infest, KeepsTheCellsCloseToTheBody) {
  const Body body = Ellipsoid({0.6f, 0.6f, 0.6f});
  for (uint32_t seed = 1; seed < 7; ++seed) {
    for (const Cuboid& cell : nanommo::Infest(body.mesh, kPitch, seed)) {
      const float out = std::abs(nanommo::Axis(cell.middle, cell.axis)) +
                        nanommo::Axis(cell.half, cell.axis);
      EXPECT_LT(out, 0.6f + 4.0f * kPitch) << seed;
    }
  }
}

TEST(Infest, HasBandsNoWiderThanAThinBody) {
  const Body body = Ellipsoid({0.03f, 0.8f, 0.03f});
  int cells = 0;
  for (uint32_t seed = 1; seed < 7; ++seed) {
    for (const Cuboid& cell : nanommo::Infest(body.mesh, kPitch, seed)) {
      if (cell.axis == 1) {
        continue;
      }
      ++cells;
      EXPECT_LT(nanommo::Axis(cell.half, 2 - cell.axis), 0.04f);
    }
  }
  EXPECT_GT(cells, 0);
}

}  // namespace
