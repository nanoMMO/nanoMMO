#include "client/figures/spiders.h"

#include <gtest/gtest.h>
#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <vector>

#include "common/content/world.h"
#include "common/terrain/terrain.h"

namespace nanommo {
namespace {

constexpr float kFrame = 1.0f / 60;

Vector3 CentreOf(const SpiderPart& part) {
  return {part.transform.m12, part.transform.m13, part.transform.m14};
}

// After the thorax, the abdomen and the eyes, each leg is a ball at its hip,
// then the femur and the tibia, each a limb and a ball at both ends, and the
// tibia's last ball is the foot.
std::size_t Foot(int leg) { return 4 + 7 * leg + 6; }

// How high a part is over the figure's ground.
float Height(const std::vector<SpiderPart>& parts, std::size_t i,
             const Figure& figure) {
  return parts[i].transform.m13 - figure.position.y;
}

float Facing(const std::vector<SpiderPart>& parts) {
  const Vector3 thorax = CentreOf(parts[0]);
  const Vector3 abdomen = CentreOf(parts[1]);
  return std::atan2(thorax.x - abdomen.x, thorax.z - abdomen.z);
}

float Across(Vector3 a, Vector3 b) { return std::hypot(a.x - b.x, a.z - b.z); }

// A foot's ball rests on the ground, its middle the tibia's radius up.
constexpr float kDown = 0.04f + 1e-3f;

Figure SpiderFigure(uint32_t id = 3) {
  Figure figure;
  figure.id = id;
  figure.spider = true;
  return figure;
}

// The thorax is the body's first part, and the abdomen its second.
TEST(Spiders, StandsOnTheGroundAtItsFigureFacingItsWay) {
  const Spiders spiders;
  Figure figure = SpiderFigure();
  figure.position = {10.0f, 3.0f, -4.0f};
  for (const float yaw : {0.0f, std::numbers::pi_v<float> / 2}) {
    figure.yaw = yaw;
    const std::vector<SpiderPart> parts = spiders.Parts(figure);
    ASSERT_EQ(parts.size(), 4u + 7 * 8);
    const Vector3 thorax = CentreOf(parts[0]);
    const Vector3 abdomen = CentreOf(parts[1]);
    // About 13 cm up at the model's size, and five times that in the game.
    EXPECT_NEAR(thorax.y - figure.position.y, 0.65f, 0.05f);
    EXPECT_NEAR(thorax.x, figure.position.x, 1e-4f);
    EXPECT_NEAR(thorax.z, figure.position.z, 1e-4f);
    // The abdomen trails behind it, against the way it faces.
    const Vector3 ahead = {std::sin(yaw), 0.0f, std::cos(yaw)};
    const float behind =
        (abdomen.x - thorax.x) * ahead.x + (abdomen.z - thorax.z) * ahead.z;
    EXPECT_NEAR(behind, -0.17f * Spiders::kScale, 0.01f);
    float lowest = thorax.y;
    float widest = 0.0f;
    for (const SpiderPart& part : parts) {
      const Vector3 at = CentreOf(part);
      lowest = std::min(lowest, at.y);
      widest = std::max(widest, Across(at, figure.position));
    }
    // The feet touch the ground, and reach out about 1.3 m.
    EXPECT_NEAR(lowest, figure.position.y + 0.04f, 0.01f);
    EXPECT_NEAR(widest, 1.3f, 0.05f);
  }
}

// A limb's cylinder runs from the ball at one end to the ball at the other,
// and isn't mirrored, which would turn its faces inside out.
TEST(Spiders, DrawsEachLimbBetweenItsEnds) {
  const Spiders spiders;
  Figure figure = SpiderFigure();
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
  for (const SpiderPart& part : parts) {
    EXPECT_GT(MatrixDeterminant(part.transform), 0.0f);
  }
  // A femur and a tibia on each leg.
  EXPECT_EQ(limbs, 16);
}

// Walking at the monsters' 1.8 m/s and then running at 3.1, the body stays
// on its figure at its height, at least four feet hold it up, a foot that's
// down stays where it was put, and all eight step, faster when it runs.
TEST(Spiders, WalksAndRunsWhereItsFigureGoesOnAllEightLegs) {
  Spiders spiders;
  Figure figure = SpiderFigure();
  figure.to = protocol::MOTION_WALK;
  std::array<int, 8> walked{};
  std::array<int, 8> ran{};
  std::vector<SpiderPart> before;
  for (int frame = 0; frame < 6 * 60; ++frame) {
    const bool running = frame >= 3 * 60;
    figure.position.z += (running ? 3.1f : 1.8f) * kFrame;
    spiders.Update({figure}, kFrame);
    const std::vector<SpiderPart> parts = spiders.Parts(figure);
    const Vector3 thorax = CentreOf(parts[0]);
    EXPECT_LT(Across(thorax, figure.position), 1e-3f);
    EXPECT_NEAR(Height(parts, 0, figure), 0.63f, 0.07f) << "frame " << frame;
    int down = 0;
    for (int leg = 0; leg < 8; ++leg) {
      const Vector3 foot = CentreOf(parts[Foot(leg)]);
      EXPECT_LT(Across(foot, figure.position), 2.0f);
      const bool is_down = Height(parts, Foot(leg), figure) < kDown;
      down += is_down;
      if (before.empty()) continue;
      const bool was_down = Height(before, Foot(leg), figure) < kDown;
      if (is_down && was_down) {
        EXPECT_LT(Vector3Distance(foot, CentreOf(before[Foot(leg)])), 1e-3f)
            << "leg " << leg << " slid at frame " << frame;
      }
      if (!is_down && was_down) ++(running ? ran : walked)[leg];
    }
    EXPECT_GE(down, 4) << "frame " << frame;
    before = parts;
  }
  for (int leg = 0; leg < 8; ++leg) {
    // A foot lifts about one and a half times a second walking, with a
    // half's swing of 0.3 s, and nearly three times running.
    EXPECT_GE(walked[leg], 3) << "leg " << leg;
    EXPECT_GT(ran[leg], walked[leg]) << "leg " << leg;
  }
}

// Its figure turns to face along x without moving, and the spider turns on
// the spot after it, stepping round, then stands on all eight.
TEST(Spiders, TurnsOnTheSpotAndSettles) {
  Spiders spiders;
  Figure figure = SpiderFigure();
  spiders.Update({figure}, kFrame);
  figure.yaw = std::numbers::pi_v<float> / 2;
  std::array<bool, 8> lifted{};
  for (int frame = 0; frame < 3 * 60; ++frame) {
    spiders.Update({figure}, kFrame);
    const std::vector<SpiderPart> parts = spiders.Parts(figure);
    for (int leg = 0; leg < 8; ++leg) {
      lifted[leg] = lifted[leg] || Height(parts, Foot(leg), figure) > 0.1f;
    }
  }
  const std::vector<SpiderPart> parts = spiders.Parts(figure);
  EXPECT_NEAR(Facing(parts), figure.yaw, 0.02f);
  for (int leg = 0; leg < 8; ++leg) {
    EXPECT_TRUE(lifted[leg]) << "leg " << leg;
    EXPECT_LT(Height(parts, Foot(leg), figure), kDown) << "leg " << leg;
  }
}

// Stopped after walking, it takes its last steps and stands still.
TEST(Spiders, StopsAndStandsStill) {
  Spiders spiders;
  Figure figure = SpiderFigure();
  for (int frame = 0; frame < 2 * 60; ++frame) {
    figure.position.x += 1.8f * kFrame;
    spiders.Update({figure}, kFrame);
  }
  for (int frame = 0; frame < 2 * 60; ++frame) {
    spiders.Update({figure}, kFrame);
  }
  const std::vector<SpiderPart> settled = spiders.Parts(figure);
  for (int frame = 0; frame < 60; ++frame) {
    spiders.Update({figure}, kFrame);
  }
  const std::vector<SpiderPart> still = spiders.Parts(figure);
  for (int leg = 0; leg < 8; ++leg) {
    EXPECT_LT(Height(still, Foot(leg), figure), kDown);
    EXPECT_LT(Vector3Distance(CentreOf(still[Foot(leg)]),
                              CentreOf(settled[Foot(leg)])),
              1e-3f);
  }
}

// On a hillside, each foot stands on the terrain under it, the body stands
// over them, and it leans with the slope, its up tipped downhill.
TEST(Spiders, StandsOnTheSlopeOfTheGround) {
  const Terrain island(1, PlainShape(*ReadWorld(NANOMMO_CONTENT)));
  Vector3 at{};
  Vector3 uphill{};
  bool found = false;
  for (float x = -120.0f; x <= 120.0f && !found; x += 3.0f) {
    for (float z = -120.0f; z <= 120.0f && !found; z += 3.0f) {
      const float dx = island.Height(x + 1.0f, z) - island.Height(x - 1.0f, z);
      const float dz = island.Height(x, z + 1.0f) - island.Height(x, z - 1.0f);
      if (std::hypot(dx, dz) > 0.4f && std::hypot(dx, dz) < 1.0f &&
          island.Height(x, z) > 1.0f) {
        at = {x, island.Height(x, z), z};
        uphill = Vector3Normalize({dx, 0.0f, dz});
        found = true;
      }
    }
  }
  ASSERT_TRUE(found);
  Spiders spiders;
  Figure figure = SpiderFigure();
  figure.position = at;
  figure.yaw = 0.4f;
  for (int frame = 0; frame < 60; ++frame) {
    spiders.Update({figure}, kFrame, &island);
  }
  const std::vector<SpiderPart> parts = spiders.Parts(figure);
  float feet = 0.0f;
  for (int leg = 0; leg < 8; ++leg) {
    const Vector3 foot = CentreOf(parts[Foot(leg)]);
    EXPECT_NEAR(foot.y, island.Height(foot.x, foot.z) + 0.04f, 0.01f)
        << "leg " << leg;
    feet += foot.y / 8;
  }
  const Matrix& thorax = parts[0].transform;
  EXPECT_NEAR(thorax.m13 - feet, 0.61f, 0.05f);
  // The thorax's third column is its up, scaled by its half height.
  const Vector3 up = Vector3Normalize({thorax.m8, thorax.m9, thorax.m10});
  EXPECT_LT(Vector3DotProduct(up, uphill), -0.05f);
}

// Attacking, it rears up with its front legs raised, then stabs them down
// ahead as the blow lands, 0.6 s into the swing.
TEST(Spiders, StrikesWithItsFrontLegs) {
  Spiders spiders;
  Figure figure = SpiderFigure();
  spiders.Update({figure}, kFrame);
  const std::vector<SpiderPart> standing = spiders.Parts(figure);
  figure.to = protocol::MOTION_ATTACK;
  figure.to_time = 0.0f;
  std::vector<SpiderPart> reared;
  std::vector<SpiderPart> stabbed;
  for (int frame = 0; frame < 40; ++frame) {
    figure.to_time += kFrame;
    spiders.Update({figure}, kFrame);
    if (frame == 27) reared = spiders.Parts(figure);
    if (frame == 37) stabbed = spiders.Parts(figure);
  }
  ASSERT_FALSE(reared.empty());
  EXPECT_GT(Height(reared, 0, figure), Height(standing, 0, figure) + 0.1f);
  for (const int leg : {0, 4}) {
    EXPECT_GT(Height(reared, Foot(leg), figure), 0.8f) << "leg " << leg;
    EXPECT_LT(Height(stabbed, Foot(leg), figure), 0.4f) << "leg " << leg;
    // Ahead is along z.
    EXPECT_GT(CentreOf(stabbed[Foot(leg)]).z,
              CentreOf(standing[Foot(leg)]).z + 0.3f)
        << "leg " << leg;
  }
  // The other six stay down.
  for (const int leg : {1, 2, 3, 5, 6, 7}) {
    EXPECT_LT(Height(stabbed, Foot(leg), figure), kDown) << "leg " << leg;
  }
}

// Dead, it sinks onto the ground with its legs folded in, and stands again
// when its figure is back.
TEST(Spiders, CollapsesWhenItDies) {
  Spiders spiders;
  Figure figure = SpiderFigure();
  spiders.Update({figure}, kFrame);
  figure.to = protocol::MOTION_DEAD;
  for (int frame = 0; frame < 90; ++frame) {
    spiders.Update({figure}, kFrame);
  }
  const std::vector<SpiderPart> dead = spiders.Parts(figure);
  EXPECT_LT(Height(dead, 0, figure), 0.35f);
  for (int leg = 0; leg < 8; ++leg) {
    EXPECT_LT(Across(CentreOf(dead[Foot(leg)]), figure.position), 0.9f)
        << "leg " << leg;
    EXPECT_GT(Height(dead, Foot(leg), figure), -0.05f) << "leg " << leg;
  }
  figure.to = protocol::MOTION_IDLE;
  spiders.Update({figure}, kFrame);
  EXPECT_NEAR(Height(spiders.Parts(figure), 0, figure), 0.65f, 0.05f);
}

// A spider of height 3.2, as the Brood Mother is, stands 3.2 times as high
// and as wide as the Spider, and walks on slower, longer steps, its feet
// planted while they're down.
TEST(Spiders, GrowsWithItsFiguresHeight) {
  constexpr float kSize = 3.2f;
  const float down = 0.04f * kSize + 1e-3f;
  Spiders spiders;
  Figure big = SpiderFigure(5);
  big.height = kSize;
  Figure small = SpiderFigure(6);
  small.position.x = 20.0f;
  const std::vector<SpiderPart> standing = spiders.Parts(big);
  EXPECT_NEAR(Height(standing, 0, big), 0.65f * kSize, 0.15f);
  float widest = 0.0f;
  for (const SpiderPart& part : standing) {
    widest = std::max(widest, Across(CentreOf(part), big.position));
  }
  EXPECT_NEAR(widest, 1.3f * kSize, 0.15f);
  big.to = protocol::MOTION_WALK;
  small.to = protocol::MOTION_WALK;
  std::array<int, 8> big_steps{};
  std::array<int, 8> small_steps{};
  std::vector<SpiderPart> big_before;
  std::vector<SpiderPart> small_before;
  for (int frame = 0; frame < 6 * 60; ++frame) {
    big.position.z += 1.8f * kFrame;
    small.position.z += 1.8f * kFrame;
    spiders.Update({big, small}, kFrame);
    const std::vector<SpiderPart> parts = spiders.Parts(big);
    const std::vector<SpiderPart> others = spiders.Parts(small);
    EXPECT_NEAR(Height(parts, 0, big), 0.63f * kSize, 0.2f);
    int planted = 0;
    for (int leg = 0; leg < 8; ++leg) {
      const bool is_down = Height(parts, Foot(leg), big) < down;
      planted += is_down;
      if (big_before.empty()) continue;
      const bool was_down = Height(big_before, Foot(leg), big) < down;
      if (is_down && was_down) {
        EXPECT_LT(Vector3Distance(CentreOf(parts[Foot(leg)]),
                                  CentreOf(big_before[Foot(leg)])),
                  1e-3f)
            << "leg " << leg << " slid at frame " << frame;
      }
      if (!is_down && was_down) ++big_steps[leg];
      if (Height(others, Foot(leg), small) >= kDown &&
          Height(small_before, Foot(leg), small) < kDown) {
        ++small_steps[leg];
      }
    }
    EXPECT_GE(planted, 4) << "frame " << frame;
    big_before = parts;
    small_before = others;
  }
  for (int leg = 0; leg < 8; ++leg) {
    EXPECT_GE(big_steps[leg], 2) << "leg " << leg;
    EXPECT_LT(big_steps[leg], small_steps[leg]) << "leg " << leg;
  }
}

// A strike follows its kind's swing. The Brood Mother's blow lands 1 s into
// a swing of 1.6 s, and at 0.75 s it's reared up with its front legs high,
// where the Spider's swing would have it stabbing already.
TEST(Spiders, StrikesInTimeWithItsKindsSwing) {
  Spiders spiders;
  Figure big = SpiderFigure();
  big.height = 3.2f;
  big.swing = 1.6f;
  big.hit = 1.0f;
  spiders.Update({big}, kFrame);
  big.to = protocol::MOTION_ATTACK;
  big.to_time = 0.0f;
  for (int frame = 0; frame < 45; ++frame) {
    big.to_time += kFrame;
    spiders.Update({big}, kFrame);
  }
  const std::vector<SpiderPart> reared = spiders.Parts(big);
  for (const int leg : {0, 4}) {
    EXPECT_GT(Height(reared, Foot(leg), big), 3.0f) << "leg " << leg;
  }
}

// All its spiders walk, and one whose figure has gone is forgotten.
TEST(Spiders, WalksAllItsSpidersAndForgetsTheOnesThatGo) {
  Spiders spiders;
  std::vector<Figure> figures;
  for (uint32_t id = 1; id <= 12; ++id) {
    Figure figure = SpiderFigure(id);
    figure.position = {0.0f, 0.0f, 5.0f * static_cast<float>(id)};
    figures.push_back(figure);
  }
  Figure skeleton;
  skeleton.id = 40;
  figures.push_back(skeleton);
  for (int frame = 0; frame < 30; ++frame) {
    for (Figure& figure : figures) figure.position.x += 1.8f * kFrame;
    spiders.Update(figures, kFrame);
  }
  EXPECT_EQ(spiders.walking(), 12);
  figures.resize(4);
  spiders.Update(figures, kFrame);
  EXPECT_EQ(spiders.walking(), 4);
}

}  // namespace
}  // namespace nanommo
