#include "client/spiders.h"

#include <gtest/gtest.h>
#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <fstream>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

namespace nanommo {
namespace {

Vector3 CentreOf(const SpiderPart& part) {
  return {part.transform.m12, part.transform.m13, part.transform.m14};
}

// The thorax is the body's first part, and the abdomen its second.
TEST(Spiders, StandsOnTheGroundAtItsFigureFacingItsWay) {
  const Spiders spiders;
  Figure figure;
  figure.spider = true;
  figure.position = {10.0f, 3.0f, -4.0f};
  for (const float yaw : {0.0f, std::numbers::pi_v<float> / 2}) {
    figure.yaw = yaw;
    const std::vector<SpiderPart> parts = spiders.Parts(figure);
    ASSERT_GT(parts.size(), 2u);
    const Vector3 thorax = CentreOf(parts[0]);
    const Vector3 abdomen = CentreOf(parts[1]);
    // About 12 cm up when it was trained, and five times that in the game.
    EXPECT_NEAR(thorax.y - figure.position.y, 0.6f, 0.15f);
    EXPECT_NEAR(thorax.x, figure.position.x, 0.1f);
    EXPECT_NEAR(thorax.z, figure.position.z, 0.1f);
    // The abdomen trails behind it, against the way it faces.
    const Vector3 ahead = {std::sin(yaw), 0.0f, std::cos(yaw)};
    const float behind =
        (abdomen.x - thorax.x) * ahead.x + (abdomen.z - thorax.z) * ahead.z;
    EXPECT_NEAR(behind, -0.17f * Spiders::kScale, 0.1f);
    float lowest = thorax.y;
    float widest = 0.0f;
    for (const SpiderPart& part : parts) {
      const Vector3 at = CentreOf(part);
      lowest = std::min(lowest, at.y);
      widest = std::max(widest, std::hypot(at.x - figure.position.x,
                                           at.z - figure.position.z));
    }
    // The feet touch the ground, and reach out about 1.3 m.
    EXPECT_NEAR(lowest, figure.position.y, 0.08f);
    EXPECT_NEAR(widest, 1.3f, 0.2f);
  }
}

// A limb's cylinder runs from the ball at one end to the ball at the other,
// and isn't mirrored, which would turn its faces inside out.
TEST(Spiders, DrawsEachLimbBetweenItsEnds) {
  const Spiders spiders;
  Figure figure;
  figure.spider = true;
  figure.yaw = 0.7f;
  const std::vector<SpiderPart> parts = spiders.Parts(figure);
  int limbs = 0;
  for (std::size_t i = 0; i + 2 < parts.size(); ++i) {
    if (parts[i].ball) continue;
    ++limbs;
    const Matrix& m = parts[i].transform;
    const Vector3 from = Vector3Transform({0, 0, 0}, m);
    const Vector3 to = Vector3Transform({0, 1, 0}, m);
    EXPECT_LT(Vector3Distance(from, CentreOf(parts[i + 1])), 1e-4f);
    EXPECT_LT(Vector3Distance(to, CentreOf(parts[i + 2])), 1e-4f);
    EXPECT_GT(MatrixDeterminant(m), 0.0f);
  }
  // A femur and a tibia on each leg.
  EXPECT_EQ(limbs, 16);
}

// A figure walking ahead at the monsters' walk, 1.8 m/s, asks a spider five
// times smaller for 0.36, and running, at 3.1 m/s, for the most it learned.
TEST(Spiders, FollowsItsFiguresSpeedAndTurnsToItsWay) {
  const SpiderCommand walk = Follow({0.0f, 0.0f, 1.8f}, 0.0f, 0.0f);
  EXPECT_NEAR(walk.forward, 0.36, 1e-6);
  EXPECT_NEAR(walk.left, 0.0, 1e-6);
  EXPECT_NEAR(walk.turn, 0.0, 1e-6);
  EXPECT_NEAR(Follow({0.0f, 0.0f, 3.1f}, 0.0f, 0.0f).forward, 0.6, 1e-6);
  // Facing along x while its figure walks along z, the spider walks to its
  // right, as far as it learned to, and turns towards z.
  const float x = std::numbers::pi_v<float> / 2;
  const SpiderCommand crab = Follow({0.0f, 0.0f, 1.8f}, x, 0.0f);
  EXPECT_NEAR(crab.forward, 0.0, 1e-6);
  EXPECT_NEAR(crab.left, -0.3, 1e-6);
  EXPECT_NEAR(crab.turn, -1.0, 1e-6);
  // The short way round, past a whole turn.
  EXPECT_GT(Follow({}, 3.0f, -3.0f).turn, 0.0);
}

std::string Policy() {
  std::ifstream file(NANOMMO_SPIDER_POLICY);
  std::stringstream json;
  json << file.rdbuf();
  return json.str();
}

// Where a part is, against the figure.
float Height(const std::vector<SpiderPart>& parts, std::size_t i,
             const Figure& figure) {
  return parts[i].transform.m13 - figure.position.y;
}

float Facing(const std::vector<SpiderPart>& parts) {
  const Vector3 thorax = CentreOf(parts[0]);
  const Vector3 abdomen = CentreOf(parts[1]);
  return std::atan2(thorax.x - abdomen.x, thorax.z - abdomen.z);
}

// After the thorax, the abdomen and the eyes, each leg is a ball at its hip,
// then the femur and the tibia, each a limb and a ball at both ends, and the
// tibia's last ball is the foot.
std::size_t Foot(int leg) { return 4 + 7 * leg + 6; }

TEST(Spiders, WalkWhereTheirFiguresGoOnTheirLegs) {
  Spiders spiders(Policy());
  Figure figure;
  figure.id = 3;
  figure.spider = true;
  figure.to = protocol::MOTION_WALK;
  std::vector<bool> lifted(8, false);
  // Twelve seconds of walking along z at 60 frames a second, which takes the
  // spider past the middle of its ground's half, where it's moved back.
  for (int frame = 0; frame < 720; ++frame) {
    figure.position.z += 1.8f / 60;
    spiders.Update({figure}, 1.0f / 60);
    const std::vector<SpiderPart> parts = spiders.Parts(figure);
    if (frame < 60) continue;
    for (int leg = 0; leg < 8; ++leg) {
      if (Height(parts, Foot(leg), figure) > 0.15f) lifted[leg] = true;
    }
    EXPECT_GT(Height(parts, 0, figure), 0.3f) << "fell at frame " << frame;
  }
  EXPECT_GE(std::count(lifted.begin(), lifted.end(), true), 6);
  // Its figure turns to face along x, and the spider turns after it.
  figure.yaw = std::numbers::pi_v<float> / 2;
  for (int frame = 0; frame < 180; ++frame) {
    spiders.Update({figure}, 1.0f / 60);
  }
  EXPECT_NEAR(Facing(spiders.Parts(figure)), figure.yaw, 0.25f);
}

// Of twelve spiders, the eight nearest the camera walk, and the four further
// away stand as a spider does without a policy.
TEST(Spiders, WalkNoMoreThanEightNearestTheCamera) {
  Spiders spiders(Policy());
  std::vector<Figure> figures;
  for (uint32_t id = 1; id <= 12; ++id) {
    Figure figure;
    figure.id = id;
    figure.spider = true;
    figure.position = {0.0f, 0.0f, 5.0f * static_cast<float>(id)};
    figures.push_back(figure);
  }
  for (int frame = 0; frame < 30; ++frame) {
    for (Figure& figure : figures) figure.position.x += 1.8f / 60;
    spiders.Update(figures, 1.0f / 60, {0.0f, 0.0f, 0.0f});
  }
  EXPECT_EQ(spiders.walking(), 8);
  const Spiders standing;
  const auto same = [&](const Figure& figure) {
    const std::vector<SpiderPart> parts = spiders.Parts(figure);
    const std::vector<SpiderPart> still = standing.Parts(figure);
    return Vector3Distance(CentreOf(parts[Foot(0)]), CentreOf(still[Foot(0)])) <
           1e-4f;
  };
  EXPECT_FALSE(same(figures[0]));
  EXPECT_TRUE(same(figures[11]));
}

}  // namespace
}  // namespace nanommo
