#include "client/figures/spiders.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <utility>
#include <vector>

#include <gtest/gtest.h>
#include <raymath.h>

#include "common/content/world.h"
#include "common/terrain/terrain.h"
#include "server/world/walking.h"

namespace nanommo {
namespace {
constexpr float kFrame = 1.0f / 60;

Vector3 CentreOf(const SpiderPart& part) {
  return {part.transform.m12, part.transform.m13, part.transform.m14};
}

// The legs come last, each a ball at the hip, then a thigh, a shin and a foot
// with a ball at the end of each.
constexpr std::size_t kBody = 26;
std::size_t Hip(int leg) { return kBody + 7 * leg; }
std::size_t Foot(int leg) { return Hip(leg) + 6; }

// Those of bones have a femur and a tibia, with a knuckle at both ends.
Vector3 BoneFoot(const std::vector<SpiderPart>& parts, int leg) {
  return CentreOf(parts[parts.size() - 6 * (10 - leg) + 5]);
}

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

constexpr float kDown = 0.04f + 1e-3f;

Figure SpiderFigure(uint32_t id = 3) {
  Figure figure;
  figure.id = id;
  figure.spider = true;
  return figure;
}

TEST(Spiders, StandsOnTheGroundAtItsFigureFacingItsWay) {
  const Spiders spiders;
  Figure figure = SpiderFigure();
  figure.position = {10.0f, 3.0f, -4.0f};
  for (const float yaw : {0.0f, std::numbers::pi_v<float> / 2}) {
    figure.yaw = yaw;
    const std::vector<SpiderPart> parts = spiders.Parts(figure);
    ASSERT_EQ(parts.size(), kBody + 7 * 8);
    const Vector3 thorax = CentreOf(parts[0]);
    const Vector3 abdomen = CentreOf(parts[1]);
    EXPECT_NEAR(thorax.y - figure.position.y, 0.65f, 0.05f);
    EXPECT_NEAR(thorax.x, figure.position.x, 1e-4f);
    EXPECT_NEAR(thorax.z, figure.position.z, 1e-4f);
    const Vector3 ahead = {std::sin(yaw), 0.0f, std::cos(yaw)};
    const float behind =
        (abdomen.x - thorax.x) * ahead.x + (abdomen.z - thorax.z) * ahead.z;
    EXPECT_NEAR(behind, -0.17f * Spiders::kScale, 0.01f);
    float lowest = thorax.y;
    float widest = 0.0f;
    for (int leg = 0; leg < 8; ++leg) {
      const Vector3 at = CentreOf(parts[Foot(leg)]);
      lowest = std::min(lowest, at.y);
      widest = std::max(widest, Across(at, figure.position));
    }
    EXPECT_NEAR(lowest, figure.position.y + 0.04f, 0.01f);
    EXPECT_NEAR(widest, 1.3f, 0.05f);
  }
}

TEST(Spiders, FidgetsWithItsForelegsWhileItStands) {
  const Spiders spiders;
  int still = 0;
  int lifted = 0;
  for (uint32_t id = 1; id <= 20; ++id) {
    Figure figure = SpiderFigure(id);
    const std::vector<SpiderPart> stands = spiders.Parts(figure);
    for (float seconds = 0.0f; seconds < 40.0f; seconds += 0.5f) {
      figure.to_time = seconds;
      const std::vector<SpiderPart> parts = spiders.Parts(figure);
      const std::vector<SpiderPart> again = spiders.Parts(figure);
      int moved = 0;
      for (int leg = 0; leg < 8; ++leg) {
        const Vector3 foot = CentreOf(parts[Foot(leg)]);
        EXPECT_EQ(Vector3Distance(foot, CentreOf(again[Foot(leg)])), 0.0f);
        const Vector3 stood = CentreOf(stands[Foot(leg)]);
        moved += Vector3Distance(foot, stood) > 0.02f ? 1 : 0;
      }
      EXPECT_LE(moved, 2) << id << " at " << seconds;
      (moved > 0 ? lifted : still) += 1;

      Figure runs = figure;
      runs.to = protocol::MOTION_RUN;
      const std::vector<SpiderPart> running = spiders.Parts(runs);
      for (int leg = 0; leg < 8; ++leg) {
        EXPECT_LT(Vector3Distance(CentreOf(running[Foot(leg)]),
                                  CentreOf(stands[Foot(leg)])),
                  1e-3f);
      }
    }
  }
  EXPECT_GT(lifted, 150);
  EXPECT_GT(still, 600);
}

TEST(Spiders, DrawsEachLimbBetweenItsEnds) {
  const Spiders spiders;
  Figure figure = SpiderFigure();
  figure.yaw = 0.7f;
  const auto ends = [](const SpiderPart& part) {
    return std::pair(Vector3Transform({0, 0, 0}, part.transform),
                     Vector3Transform({0, 1, 0}, part.transform));
  };
  const std::vector<SpiderPart> parts = spiders.Parts(figure);
  for (int leg = 0; leg < 8; ++leg) {
    for (std::size_t bone = Hip(leg) + 1; bone < Foot(leg); bone += 2) {
      ASSERT_EQ(parts[bone].shape, SpiderPart::Shape::kTaper);
      const auto [from, to] = ends(parts[bone]);
      EXPECT_LT(Vector3Distance(from, CentreOf(parts[bone - 1])), 1e-4f);
      EXPECT_LT(Vector3Distance(to, CentreOf(parts[bone + 1])), 1e-4f);
    }
    // The ankle stands further out than a straight shin would have it.
    const Vector3 straight = Vector3Lerp(CentreOf(parts[Hip(leg) + 2]),
                                         CentreOf(parts[Foot(leg)]), 0.56f);
    EXPECT_GT(Across(CentreOf(parts[Hip(leg) + 4]), figure.position),
              Across(straight, figure.position) + 0.05f);
  }
  figure.bones = true;
  const std::vector<SpiderPart> bones = spiders.Parts(figure);
  for (std::size_t i = bones.size() - 60; i < bones.size(); i += 3) {
    ASSERT_EQ(bones[i].shape, SpiderPart::Shape::kLimb);
    const auto [from, to] = ends(bones[i]);
    EXPECT_LT(Vector3Distance(from, CentreOf(bones[i + 1])), 1e-4f);
    EXPECT_LT(Vector3Distance(to, CentreOf(bones[i + 2])), 1e-4f);
  }
  for (const std::vector<SpiderPart>& all : {parts, bones}) {
    for (const SpiderPart& part : all) {
      EXPECT_GT(MatrixDeterminant(part.transform), 0.0f);
    }
  }
}

TEST(Spiders, WalksAndRunsWhereItsFigureGoesOnAllEightLegs) {
  Spiders spiders;
  Figure figure = SpiderFigure();
  figure.to = protocol::MOTION_WALK;
  std::array<int, 8> walked{};
  std::array<int, 8> ran{};
  std::vector<SpiderPart> before;
  for (int frame = 0; frame < 6 * 60; ++frame) {
    const bool running = frame >= 3 * 60;
    figure.position.z += (running ? kRunSpeed : kWalkSpeed) * kFrame;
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
    EXPECT_GE(walked[leg], 3) << "leg " << leg;
    EXPECT_GT(ran[leg], walked[leg]) << "leg " << leg;
  }
}

TEST(Spiders, OfBonesWalkOnTenLegs) {
  Spiders spiders;
  Figure figure = SpiderFigure();
  figure.bones = true;
  figure.to = protocol::MOTION_WALK;
  const auto feet = [](const std::vector<SpiderPart>& parts) {
    std::array<Vector3, 10> at{};
    for (int leg = 0; leg < 10; ++leg) at[leg] = BoneFoot(parts, leg);
    return at;
  };
  spiders.Update({figure}, kFrame);
  std::array<int, 10> steps{};
  std::array<Vector3, 10> before = feet(spiders.Parts(figure));
  for (int left = 0; left < 10; ++left) {
    for (int right = 0; right < left; ++right) {
      EXPECT_GT(Across(before[left], before[right]), 0.3f);
    }
  }
  for (int frame = 0; frame < 4 * 60; ++frame) {
    figure.position.z += kWalkSpeed * kFrame;
    spiders.Update({figure}, kFrame);
    const std::array<Vector3, 10> now = feet(spiders.Parts(figure));
    int down = 0;
    for (std::size_t leg = 0; leg < now.size(); ++leg) {
      const bool is_down = now[leg].y < kDown;
      const bool was_down = before[leg].y < kDown;
      down += is_down;
      steps[leg] += !is_down && was_down;
      if (is_down && was_down) {
        EXPECT_LT(Vector3Distance(now[leg], before[leg]), 1e-3f)
            << "leg " << leg << " slid at frame " << frame;
      }
    }
    EXPECT_GE(down, 5) << "frame " << frame;
    before = now;
  }
  for (std::size_t leg = 0; leg < steps.size(); ++leg) {
    EXPECT_GE(steps[leg], 3) << "leg " << leg;
  }
}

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

TEST(Spiders, StopsAndStandsStill) {
  Spiders spiders;
  Figure figure = SpiderFigure();
  for (int frame = 0; frame < 2 * 60; ++frame) {
    figure.position.x += kWalkSpeed * kFrame;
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
  const Vector3 up = Vector3Normalize({thorax.m8, thorax.m9, thorax.m10});
  EXPECT_LT(Vector3DotProduct(up, uphill), -0.05f);
}

TEST(Spiders, BitesOverItsPlantedFeet) {
  Spiders spiders;
  Figure figure = SpiderFigure();
  spiders.Update({figure}, kFrame);
  const std::vector<SpiderPart> standing = spiders.Parts(figure);
  figure.to = protocol::MOTION_ATTACK;
  figure.to_time = 0.0f;
  std::vector<SpiderPart> bared;
  std::vector<SpiderPart> bitten;
  for (int frame = 0; frame < 40; ++frame) {
    figure.to_time += kFrame;
    spiders.Update({figure}, kFrame);
    if (frame == 27) bared = spiders.Parts(figure);
    if (frame == 37) bitten = spiders.Parts(figure);
    const std::vector<SpiderPart> now = spiders.Parts(figure);
    for (int leg = 0; leg < 8; ++leg) {
      EXPECT_LT(Vector3Distance(CentreOf(now[Foot(leg)]),
                                CentreOf(standing[Foot(leg)])),
                1e-3f)
          << "leg " << leg << " at frame " << frame;
    }
  }
  // The fangs are the parts of the body in their color, the palest.
  const auto fangs = [](const std::vector<SpiderPart>& parts) {
    std::vector<Vector3> at;
    for (std::size_t i = 0; i < kBody; ++i) {
      if (parts[i].color.b > 150) at.push_back(CentreOf(parts[i]));
    }
    return at;
  };
  ASSERT_FALSE(bared.empty());
  ASSERT_EQ(fangs(standing).size(), 2u);
  const auto apart = [&fangs](const std::vector<SpiderPart>& parts) {
    return Vector3Distance(fangs(parts)[0], fangs(parts)[1]);
  };
  EXPECT_GT(apart(bared), apart(standing) + 0.1f);
  EXPECT_LT(apart(bitten), apart(bared) - 0.05f);
  EXPECT_GT(fangs(bared)[0].y, fangs(standing)[0].y + 0.3f);
  EXPECT_LT(CentreOf(bared[0]).z, CentreOf(standing[0]).z - 0.05f);
  EXPECT_GT(CentreOf(bitten[0]).z, CentreOf(standing[0]).z + 0.3f);
}

TEST(Spiders, OfBonesStrikeWithTheirFrontLegs) {
  Spiders spiders;
  Figure figure = SpiderFigure();
  figure.bones = true;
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
  for (int leg = 0; leg < 10; ++leg) {
    if (leg != 0 && leg != 4) {
      EXPECT_LT(BoneFoot(stabbed, leg).y, kDown) << "leg " << leg;
      continue;
    }
    EXPECT_GT(BoneFoot(reared, leg).y, 0.8f) << "leg " << leg;
    EXPECT_LT(BoneFoot(stabbed, leg).y, 0.4f) << "leg " << leg;
    EXPECT_GT(BoneFoot(stabbed, leg).z, BoneFoot(standing, leg).z + 0.3f)
        << "leg " << leg;
  }
}

TEST(Spiders, SkillsMoveTheBodyOverPlantedFeet) {
  constexpr float kCast = 2.0f;
  const float round = 2.0f * std::numbers::pi_v<float>;
  for (const float arc : {round, 2.1f, 0.5f}) {
    Spiders spiders;
    Figure figure = SpiderFigure();
    figure.bones = true;
    spiders.Update({figure}, kFrame);
    const std::vector<SpiderPart> standing = spiders.Parts(figure);
    figure.cast = kCast;
    figure.cast_arc = arc;
    figure.to = protocol::MOTION_SKILL;
    figure.to_time = 0.0f;
    const auto until = [&](float time) {
      while (figure.to_time < time) {
        figure.to_time += kFrame;
        spiders.Update({figure}, kFrame);
        const std::vector<SpiderPart> now = spiders.Parts(figure);
        for (int leg = 0; leg < 10; ++leg) {
          if (leg == 0 || leg == 4) continue;
          EXPECT_LT(Across(BoneFoot(now, leg), BoneFoot(standing, leg)), 0.02f)
              << "leg " << leg << " at " << figure.to_time << " s, arc " << arc;
        }
      }
      return spiders.Parts(figure);
    };
    const std::vector<SpiderPart> gathered = until(kCast - 0.25f);
    const std::vector<SpiderPart> landed = until(kCast);
    EXPECT_GT(Height(gathered, 0, figure), Height(standing, 0, figure) + 0.25f)
        << "arc " << arc;
    EXPECT_LT(Height(landed, 0, figure), Height(gathered, 0, figure) - 0.2f)
        << "arc " << arc;
    for (const int leg : {0, 4}) {
      EXPECT_GT(BoneFoot(gathered, leg).y, 0.8f) << "leg " << leg;
      EXPECT_LT(BoneFoot(landed, leg).y, 0.4f) << "leg " << leg;
    }
    // A sweep carries the forelegs from one side to the other.
    const auto side = [](const std::vector<SpiderPart>& parts) {
      return BoneFoot(parts, 0).x + BoneFoot(parts, 4).x;
    };
    if (arc == 2.1f) {
      EXPECT_LT(side(gathered), -0.3f);
      EXPECT_GT(side(landed), 0.3f);
    }

    figure.from = protocol::MOTION_SKILL;
    figure.to = protocol::MOTION_IDLE;
    figure.blend = 0.0f;
    for (int frame = 0; frame < 60; ++frame) {
      figure.blend = std::min(figure.blend + kFrame / 0.6f, 1.0f);
      spiders.Update({figure}, kFrame);
    }
    EXPECT_NEAR(Height(spiders.Parts(figure), 0, figure),
                Height(standing, 0, figure), 0.02f);
  }
}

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
  for (int leg = 0; leg < 8; ++leg) {
    widest =
        std::max(widest, Across(CentreOf(standing[Foot(leg)]), big.position));
  }
  EXPECT_NEAR(widest, 1.3f * kSize, 0.15f);
  big.to = protocol::MOTION_WALK;
  small.to = protocol::MOTION_WALK;
  std::array<int, 8> big_steps{};
  std::array<int, 8> small_steps{};
  std::vector<SpiderPart> big_before;
  std::vector<SpiderPart> small_before;
  for (int frame = 0; frame < 6 * 60; ++frame) {
    big.position.z += kWalkSpeed * kFrame;
    small.position.z += kWalkSpeed * kFrame;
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

TEST(Spiders, StrikesInTimeWithItsKindsSwing) {
  Spiders spiders;
  Figure big = SpiderFigure();
  big.bones = true;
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
    EXPECT_GT(BoneFoot(reared, leg).y, 3.0f) << "leg " << leg;
  }
}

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
    for (Figure& figure : figures) figure.position.x += kWalkSpeed * kFrame;
    spiders.Update(figures, kFrame);
  }
  EXPECT_EQ(spiders.walking(), 12);
  figures.resize(4);
  spiders.Update(figures, kFrame);
  EXPECT_EQ(spiders.walking(), 4);
}

}  // namespace
}  // namespace nanommo
