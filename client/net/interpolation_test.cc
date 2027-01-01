#include "client/net/interpolation.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <random>
#include <utility>

#include "gtest/gtest.h"

namespace {
nanommo::protocol::World At(double sent, float x) {
  nanommo::protocol::World world;
  world.set_sent(static_cast<int64_t>(sent * 1e6));
  world.set_you(2);
  for (const uint32_t id : {1u, 2u}) {
    nanommo::protocol::Player* player = world.add_players();
    player->set_id(id);
    player->set_x_cm(static_cast<int32_t>(std::lround(x * 100.0f)));
    player->set_drawn_x(x);
  }
  return world;
}

}  // namespace

TEST(Interpolation, DrawsOthersBetweenTheWorldsAMomentAgo) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.08);
  const nanommo::protocol::World newest = At(5.10, 2.0f);
  interpolation.Add(newest, 1005.13);

  const nanommo::protocol::World shown = interpolation.Shown(newest, 1005.155);
  EXPECT_NEAR(shown.players(0).drawn_x(), 0.5f, 1e-4f);
  EXPECT_FLOAT_EQ(shown.players(1).drawn_x(), 2.0f);
}

TEST(Interpolation, DrawsADiverBetweenTheHeightsOfTwoWorlds) {
  const auto dived = [](double sent, int32_t height) {
    nanommo::protocol::World world = At(sent, 0.0f);
    world.mutable_players(0)->set_height_cm(height);
    return world;
  };
  nanommo::Interpolation interpolation;
  interpolation.Add(dived(5.00, -100), 1005.03);
  interpolation.Add(dived(5.05, -110), 1005.08);
  const nanommo::protocol::World newest = dived(5.10, -120);
  interpolation.Add(newest, 1005.13);
  EXPECT_NEAR(interpolation.Shown(newest, 1005.155).players(0).drawn_height(),
              -1.05f, 1e-3f);
}

TEST(Interpolation, SaysWhenItDrawsOnTheServersClock) {
  nanommo::Interpolation interpolation;
  EXPECT_EQ(interpolation.Drawn(1005.0), 0);
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.08);

  EXPECT_EQ(interpolation.Drawn(1005.155), 5'025'000);
}

TEST(Interpolation, LearnsTheClocksFromTheQuickestWorld) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.12);
  const nanommo::protocol::World newest = At(5.10, 2.0f);
  interpolation.Add(newest, 1005.13);

  EXPECT_NEAR(interpolation.Shown(newest, 1005.155).players(0).drawn_x(), 0.5f,
              1e-4f);
}

TEST(Interpolation, FillsInAWorldAsItsPartsCome) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  nanommo::protocol::World first_part = At(5.05, 1.0f);
  first_part.clear_players();
  interpolation.Add(first_part, 1005.08);
  const nanommo::protocol::World whole = At(5.05, 1.0f);
  interpolation.Add(whole, 1005.10);

  EXPECT_NEAR(interpolation.Shown(whole, 1005.155).players(0).drawn_x(), 0.5f,
              1e-4f);
}

TEST(Interpolation, CarriesThemOnAWhileWhenAWorldIsLost) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 0.5f), 1005.08);
  const nanommo::protocol::World newest = At(5.10, 1.0f);
  interpolation.Add(newest, 1005.13);

  EXPECT_NEAR(interpolation.Shown(newest, 1005.28).players(0).drawn_x(), 1.5f,
              1e-4f);
  EXPECT_NEAR(interpolation.Shown(newest, 1005.43).players(0).drawn_x(), 2.0f,
              1e-4f);
}

nanommo::protocol::World Held(double sent, float x) {
  nanommo::protocol::World world = At(sent, x);
  world.add_held_players(1);
  return world;
}

TEST(Interpolation, DrawsOneHeldBackBetweenTheWorldsItCameIn) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(Held(5.05, 0.0f), 1005.08);
  interpolation.Add(Held(5.10, 0.0f), 1005.13);
  const nanommo::protocol::World newest = At(5.15, 3.0f);
  interpolation.Add(newest, 1005.18);

  EXPECT_NEAR(interpolation.Shown(newest, 1005.205).players(0).drawn_x(), 1.5f,
              1e-4f);
}

TEST(Interpolation, CarriesOnOneHeldBackForUpToHalfASecond) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 0.5f), 1005.08);
  nanommo::protocol::World newest;
  for (int world = 2; world <= 12; ++world) {
    newest = Held(5.00 + 0.05 * world, 0.5f);
    interpolation.Add(newest, 1005.03 + 0.05 * world);
  }

  EXPECT_NEAR(interpolation.Shown(newest, 1005.43).players(0).drawn_x(), 3.0f,
              1e-3f);
  EXPECT_NEAR(interpolation.Shown(newest, 1005.73).players(0).drawn_x(), 5.5f,
              1e-3f);
}

TEST(Interpolation, ClosesOnTheirPlaceAfterAWrongGuess) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.00);
  interpolation.Add(At(5.05, 0.2f), 1005.05);
  nanommo::protocol::World newest;
  float before = 0.0f;
  float most = 0.0f;
  for (int frame = 7; frame <= 40; ++frame) {
    if (frame == 14) {
      newest = At(5.20, 0.2f);
      interpolation.Add(newest, 1005.20);
    } else if (frame < 14) {
      newest = Held(5.05, 0.2f);
    }
    const float x =
        interpolation.Shown(newest, 1005.0 + frame / 60.0).players(0).drawn_x();
    if (frame > 7) {
      most = std::max(most, std::abs(x - before));
    }
    before = x;
  }
  EXPECT_LT(most, 0.09f);
  EXPECT_NEAR(before, 0.2f, 0.01f);
}

TEST(Interpolation, KeepsOneHeldForLongWhereItWasCarriedTo) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.00);
  interpolation.Add(At(5.05, 0.1f), 1005.05);
  float before = 0.0f;
  float least = 1.0f;
  for (int world = 2; world <= 40; ++world) {
    const nanommo::protocol::World newest = Held(5.00 + 0.05 * world, 0.1f);
    interpolation.Add(newest, 1005.00 + 0.05 * world);
    const float x = interpolation.Shown(newest, 1005.00 + 0.05 * world)
                        .players(0)
                        .drawn_x();
    least = std::min(least, x - before);
    before = x;
  }
  EXPECT_NEAR(before, 1.1f, 0.01f);
  EXPECT_GT(least, -1e-3f);
}

TEST(Interpolation, WaitsWhereOneComesInUntilItDoes) {
  nanommo::Interpolation interpolation;
  nanommo::protocol::World empty;
  for (const double sent : {4.90, 4.95}) {
    empty.set_sent(static_cast<int64_t>(sent * 1e6));
    interpolation.Add(empty, 1000.0 + sent);
  }
  interpolation.Add(At(5.00, 2.0f), 1005.00);
  const nanommo::protocol::World newest = At(5.05, 3.0f);
  interpolation.Add(newest, 1005.05);
  EXPECT_NEAR(interpolation.Shown(newest, 1005.06).players(0).drawn_x(), 2.0f,
              1e-4f);
}

TEST(Interpolation, LeapsAtOnce) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.00);
  const nanommo::protocol::World newest = At(5.05, 50.0f);
  interpolation.Add(newest, 1005.05);
  EXPECT_NEAR(interpolation.Shown(newest, 1005.13).players(0).drawn_x(), 0.0f,
              1e-4f);
  EXPECT_NEAR(interpolation.Shown(newest, 1005.16).players(0).drawn_x(), 50.0f,
              1e-4f);
}

TEST(Interpolation, FollowsADashAndCarriesItOnForAShortWay) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.00);
  interpolation.Add(At(5.05, 0.0f), 1005.05);
  const nanommo::protocol::World newest = At(5.10, 2.3f);
  interpolation.Add(newest, 1005.10);
  const auto shown = [&](double now) {
    return interpolation.Shown(newest, now).players(0).drawn_x();
  };
  EXPECT_NEAR(shown(1005.175), 1.15f, 0.01f);
  EXPECT_NEAR(shown(1005.20), 2.3f, 0.01f);
  EXPECT_NEAR(shown(1005.30), 3.8f, 0.01f);
}

TEST(Interpolation, LeavesOneStandingStillWhereItStands) {
  nanommo::Interpolation interpolation;
  interpolation.Add(At(5.00, 0.0f), 1005.03);
  interpolation.Add(At(5.05, 1.0f), 1005.08);
  interpolation.Add(At(5.10, 1.0f), 1005.13);
  const nanommo::protocol::World newest = At(5.15, 1.0f);
  interpolation.Add(newest, 1005.18);

  EXPECT_NEAR(interpolation.Shown(newest, 1005.255).players(0).drawn_x(), 1.0f,
              1e-4f);
}

namespace {

struct Link {
  double latency = 0.02;
  double jitter = 0.0;
  uint32_t lost = 0;
};

struct Drawing {
  double delay = 0.0;
  double told = 0.0;
  double slowest = 1.0;
  double quickest = 1.0;
};

Drawing Watch(nanommo::Interpolation& interpolation, std::mt19937& random,
              const Link& link, double from, double seconds) {
  std::uniform_real_distribution<double> jitter(0.0, link.jitter);
  std::deque<std::pair<double, double>> coming;
  double next = from;
  double newest = 0.0;
  Drawing drawing;
  double before = 0.0;
  for (double now = from; now < from + seconds; now += 1.0 / 60.0) {
    for (; next <= now; next += 0.05) {
      if (random() % 100 >= link.lost) {
        coming.emplace_back(next + link.latency + jitter(random), next);
      }
    }
    std::ranges::sort(coming);
    for (; !coming.empty() && coming.front().first <= now; coming.pop_front()) {
      if (coming.front().second > newest) {
        newest = coming.front().second;
        interpolation.Add(At(newest, 0.0f), 1000.0 + coming.front().first);
      }
    }
    const double drawn =
        static_cast<double>(interpolation.Drawn(1000.0 + now)) / 1e6;
    if (now > from + 1.5) {
      const double speed = (drawn - before) * 60.0;
      drawing.slowest = std::min(drawing.slowest, speed);
      drawing.quickest = std::max(drawing.quickest, speed);
    }
    before = drawn;
    drawing.delay = now - link.latency - drawn;
    drawing.told = interpolation.Delay(1000.0 + now);
  }
  return drawing;
}

}  // namespace

TEST(Interpolation, DrawsCloserBehindAGoodLinkAndFurtherBehindABadOne) {
  std::mt19937 random(103);
  nanommo::Interpolation good;
  EXPECT_NEAR(Watch(good, random, {}, 5.0, 10.0).delay, 0.06, 0.02);
  nanommo::Interpolation jittery;
  const double delay =
      Watch(jittery, random, {.jitter = 0.03}, 5.0, 10.0).delay;
  EXPECT_GT(delay, 0.07);
  EXPECT_LT(delay, 0.11);
  nanommo::Interpolation lossy;
  EXPECT_GT(Watch(lossy, random, {.jitter = 0.03, .lost = 10}, 5.0, 10.0).delay,
            0.11);
}

TEST(Interpolation, TellsItsDelayWithoutTheDistanceBetweenTheClocks) {
  std::mt19937 random(103);
  nanommo::Interpolation interpolation;
  EXPECT_EQ(interpolation.Delay(1000.0), 0.0);
  const Drawing drawing =
      Watch(interpolation, random, {.latency = 0.04}, 5.0, 10.0);
  EXPECT_NEAR(drawing.told, drawing.delay, 0.02);
  EXPECT_GE(drawing.told, nanommo::Interpolation::kLeastDelay - 0.001);
}

TEST(Interpolation, ItsDelayIsTheThirdLongestWaitAndAMargin) {
  nanommo::Interpolation interpolation;
  nanommo::protocol::World world;
  double now = 0.0;
  for (int i = 0; i < 80; ++i) {
    EXPECT_EQ(interpolation.Wait().has_value(), i >= 20);
    world.set_sent(1'000'000 + 50'000 * i);
    const double late = i == 30 ? 0.045 : i == 40 ? 0.04 : i == 50 ? 0.03 : 0.0;
    now = 1.0 + 0.05 * i + late;
    interpolation.Add(world, now);
  }
  ASSERT_TRUE(interpolation.Wait().has_value());
  EXPECT_NEAR(*interpolation.Wait(), 0.08, 1e-6);
  EXPECT_NEAR(interpolation.Delay(now + 2.0),
              0.08 + nanommo::Interpolation::kSpare, 1e-6);
}

TEST(Interpolation, WaitsNoLongerThanTheServerGoesBackForABlow) {
  std::mt19937 random(103);
  nanommo::Interpolation interpolation;
  EXPECT_LE(Watch(interpolation, random, {.jitter = 0.2, .lost = 30}, 5.0, 10.0)
                .delay,
            nanommo::Interpolation::kMostDelay + 0.1);
}

TEST(Interpolation, ItsClockGoesNoMoreThanATwentiethFasterOrSlower) {
  std::mt19937 random(103);
  nanommo::Interpolation interpolation;
  double from = 5.0;
  for (const Link& link :
       {Link{}, Link{.jitter = 0.05, .lost = 5}, Link{},
        Link{.latency = 0.09, .jitter = 0.02}, Link{.latency = 0.03}}) {
    const Drawing drawing = Watch(interpolation, random, link, from, 12.0);
    EXPECT_GT(drawing.slowest, 0.92) << from;
    EXPECT_LT(drawing.quickest, 1.08) << from;
    from += 12.0;
  }
}
