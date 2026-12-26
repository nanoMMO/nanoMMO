#include "client/figures/head.h"

#include <cmath>

#include <raymath.h>
#include "gtest/gtest.h"

#include "common/content/content.h"

namespace {

using nanommo::HeadShape;

HeadShape Shape() {
  return {nanommo::ReadContent(NANOMMO_CONTENT)->figures.head(),
          {.middle = {0.0f, 2.0f, 0.0f}, .radius = 0.5f}};
}

}  // namespace

TEST(HeadShape, MovesNothingWithoutAHeadInTheContent) {
  const HeadShape shape({}, {.middle = {}, .radius = 0.5f});
  const Vector3 at = shape.At({0.0f, 0.5f, 0.0f});
  EXPECT_FLOAT_EQ(at.y, 0.5f);
  EXPECT_FALSE(shape.Shapes({}));
}

TEST(HeadShape, IsTallerThanWideAndNarrowerAtTheJaw) {
  const HeadShape shape = Shape();
  const float top = shape.At({0.0f, 2.5f, 0.0f}).y - 2.0f;
  const float side = shape.At({0.5f, 2.0f, 0.0f}).x;
  EXPECT_GT(top, 1.2f * side);
  const Vector3 cheek = shape.At({0.3f, 1.6f, 0.0f});
  const Vector3 temple = shape.At({0.3f, 2.4f, 0.0f});
  EXPECT_LT(cheek.x, 0.9f * temple.x);
}

TEST(HeadShape, FlattensTheChinAndLeavesTheTop) {
  nanommo::figures::Head head =
      nanommo::ReadContent(NANOMMO_CONTENT)->figures.head();
  ASSERT_GT(head.flat_chin(), 2.0f);
  const nanommo::HeadBall ball{.middle = {0.0f, 2.0f, 0.0f}, .radius = 0.5f};
  const HeadShape flat(head, ball);
  head.clear_flat_chin();
  const HeadShape round(head, ball);
  const Vector3 under = Vector3Add(
      ball.middle,
      Vector3Scale(Vector3Normalize({0.35f, -1.0f, 0.35f}), ball.radius));
  EXPECT_LT(flat.At(under).y, round.At(under).y - 0.01f);
  const Vector3 lowest{0.0f, 1.5f, 0.0f};
  EXPECT_NEAR(flat.At(lowest).y, round.At(lowest).y, 1e-3f);
  const Vector3 over{0.2f, 2.4f, 0.2f};
  EXPECT_FLOAT_EQ(flat.At(over).y, round.At(over).y);
}

TEST(HeadShape, KeepsTheOrderOfPointsAlongARayAndLeavesTheShouldersAlone) {
  const HeadShape shape = Shape();
  for (int i = 0; i < 40; ++i) {
    const float turn = 0.157f * static_cast<float>(i);
    const Vector3 way = Vector3Normalize(
        {std::cos(turn), std::sin(3.0f * turn), std::sin(turn)});
    float before = 0.0f;
    for (float away = 0.05f; away < 2.2f; away += 0.05f) {
      const Vector3 p =
          Vector3Add({0.0f, 2.0f, 0.0f}, Vector3Scale(way, 0.5f * away));
      const Vector3 at = shape.At(p);
      const float now = Vector3Distance(at, {0.0f, 2.0f, 0.0f});
      EXPECT_GT(now, before);
      before = now;
      if (away > HeadShape::kEnd) {
        EXPECT_FLOAT_EQ(Vector3Distance(at, p), 0.0f);
      }
    }
  }
}

TEST(HeadShape, TurnsNormalsWithTheSurface) {
  const HeadShape shape = Shape();
  const auto on_ball = [](float up, float round) {
    return Vector3{std::cos(up) * std::cos(round), std::sin(up),
                   std::cos(up) * std::sin(round)};
  };
  const auto place = [](Vector3 way) {
    return Vector3Add({0.0f, 2.0f, 0.0f}, Vector3Scale(way, 0.5f));
  };
  for (const float up : {-0.6f, 0.3f, 1.1f}) {
    for (float round = 0.2f; round < 6.0f; round += 0.7f) {
      const Vector3 way = on_ball(up, round);
      const Vector3 normal = shape.NormalAt(place(way), way);
      EXPECT_GT(Vector3DotProduct(normal, way), 0.5f);
      const Vector3 at = shape.At(place(way));
      for (const Vector3& beside :
           {on_ball(up + 0.01f, round), on_ball(up, round + 0.01f)}) {
        const Vector3 along =
            Vector3Normalize(Vector3Subtract(shape.At(place(beside)), at));
        EXPECT_NEAR(Vector3DotProduct(normal, along), 0.0f, 0.03f);
      }
    }
  }
}
