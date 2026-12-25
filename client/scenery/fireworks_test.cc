#include "client/scenery/fireworks.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <raymath.h>
#include "gtest/gtest.h"

#include "common/content/content.h"

namespace {

using nanommo::Fireworks;

const nanommo::Content& Data() {
  static const nanommo::Content content =
      nanommo::ReadContent(NANOMMO_CONTENT).value();
  return content;
}

nanommo::fireworks::Layer LayerOf(nanommo::fireworks::Layer::Shape shape,
                                  uint32_t stars) {
  nanommo::fireworks::Layer layer;
  layer.set_shape(shape);
  layer.set_stars(stars);
  return layer;
}

}  // namespace

TEST(Fireworks, StarsSlowDownAndThenSink) {
  const Vector3 way{10.0f, 0.0f, 0.0f};
  const Vector3 early = nanommo::StarAt(way, 3.0f, 0.2f);
  const Vector3 middle = nanommo::StarAt(way, 3.0f, 0.4f);
  const Vector3 late = nanommo::StarAt(way, 3.0f, 3.0f);
  EXPECT_FLOAT_EQ(Vector3Length(nanommo::StarAt(way, 3.0f, 0.0f)), 0.0f);
  EXPECT_GT(early.x, middle.x - early.x);
  EXPECT_NEAR(late.x, 10.0f, 0.1f);
  EXPECT_LT(late.y, -5.0f);
  const Vector3 later = nanommo::StarAt(way, 3.0f, 4.0f);
  EXPECT_NEAR(late.y - later.y, 3.0f, 0.05f);
}

TEST(Fireworks, SpreadsABallEvenly) {
  const std::vector<Vector3> ways =
      nanommo::WaysOf(LayerOf(nanommo::fireworks::Layer::BALL, 80), 3);
  ASSERT_EQ(ways.size(), 80u);
  Vector3 sum{};
  for (const Vector3& way : ways) {
    EXPECT_GT(Vector3Length(way), 0.85f);
    EXPECT_LT(Vector3Length(way), 1.1f);
    sum = Vector3Add(sum, way);
  }
  EXPECT_LT(Vector3Length(sum) / 80.0f, 0.05f);
}

TEST(Fireworks, KeepsARingFlatAndAPalmUpright) {
  const std::vector<Vector3> ring =
      nanommo::WaysOf(LayerOf(nanommo::fireworks::Layer::RING, 24), 3);
  const Vector3 axis = Vector3Normalize(Vector3CrossProduct(ring[0], ring[5]));
  for (const Vector3& way : ring) {
    EXPECT_NEAR(Vector3DotProduct(way, axis), 0.0f, 1e-3f);
    EXPECT_NEAR(Vector3Length(way), 1.0f, 1e-3f);
  }
  for (const Vector3& way :
       nanommo::WaysOf(LayerOf(nanommo::fireworks::Layer::PALM, 13), 3)) {
    EXPECT_GT(way.y, -0.2f);
  }
}

TEST(Fireworks, SpacesADrawingAlongItsLines) {
  nanommo::fireworks::Layer layer =
      LayerOf(nanommo::fireworks::Layer::DRAWING, 8);
  nanommo::fireworks::Line& square = *layer.add_lines();
  square.set_closed(true);
  for (const auto& [x, y] :
       {std::pair{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}}) {
    nanommo::fireworks::Point& point = *square.add_points();
    point.set_x(x);
    point.set_y(y);
  }
  const std::vector<Vector3> ways = nanommo::WaysOf(layer, 1);
  ASSERT_EQ(ways.size(), 8u);
  for (std::size_t i = 0; i < ways.size(); ++i) {
    EXPECT_NEAR(std::max(std::abs(ways[i].x), std::abs(ways[i].y)), 1.0f,
                1e-4f);
    if (i % 2 == 1) {
      EXPECT_NEAR(Vector3Distance(ways[i], ways[i - 1]), 1.0f, 1e-4f);
    }
  }
}

TEST(Fireworks, ReportALaunchAndABurstOnce) {
  Fireworks fireworks(Data().fireworks);
  EXPECT_FALSE(fireworks.Launch({.kind = "no such kind"}));
  ASSERT_TRUE(fireworks.Launch({.kind = "crackle", .burst = {0, 40, 0}}));
  std::vector<Fireworks::Report> reports = fireworks.TakeReports();
  ASSERT_EQ(reports.size(), 1u);
  EXPECT_FALSE(reports[0].bursts);
  int bursts = 0;
  for (int i = 0; i < 600; ++i) {
    fireworks.Update(1.0f / 60.0f);
    for (const Fireworks::Report& report : fireworks.TakeReports()) {
      ++bursts;
      EXPECT_TRUE(report.bursts);
      EXPECT_TRUE(report.crackles);
      EXPECT_FLOAT_EQ(report.at.y, 40.0f);
    }
  }
  EXPECT_EQ(bursts, 1);
  EXPECT_TRUE(fireworks.empty());
}

TEST(Fireworks, LightTheAirNearTheBurstAlone) {
  Fireworks fireworks(Data().fireworks);
  ASSERT_TRUE(fireworks.Launch({.kind = "peony", .burst = {0, 40, 0}}));
  const auto shone = [&](Vector3 eye) {
    nanommo::Atmosphere atmosphere;
    fireworks.Shine(eye, atmosphere);
    return atmosphere.ambient[0];
  };
  EXPECT_FLOAT_EQ(shone({}), 0.0f);
  fireworks.Update(fireworks.Find("peony")->climbs() + 0.05f);
  EXPECT_GT(shone({}), 0.05f);
  EXPECT_GT(shone({}), 4.0f * shone({400, 0, 0}));
}

TEST(Fireworks, FadeAfterTheFlash) {
  EXPECT_FLOAT_EQ(nanommo::Afterglow(-0.1f, 3.0f), 0.0f);
  EXPECT_GT(nanommo::Afterglow(0.04f, 3.0f), 0.6f);
  EXPECT_GT(nanommo::Afterglow(1.0f, 3.0f), nanommo::Afterglow(2.0f, 3.0f));
  EXPECT_FLOAT_EQ(nanommo::Afterglow(3.0f, 3.0f), 0.0f);
}
