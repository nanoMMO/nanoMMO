#include "client/net/prediction.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <random>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <raymath.h>
#include "gtest/gtest.h"

#include "common/content/content.h"
#include "common/content/items.h"
#include "common/content/world.h"
#include "common/protocol/places.h"
#include "common/protocol/positions.h"
#include "common/terrain/lands.h"
#include "common/terrain/sky_islands.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"
#include "server/net/shown.h"
#include "server/world/inputs.h"
#include "server/world/inventory.h"
#include "server/world/walking.h"
#include "server/world/world.h"

namespace {
constexpr float kTick = 0.05f;

struct Corrections {
  float most = 0.0f;
  float total = 0.0f;
  int count = 0;
  int jumps = 0;
  int dashes = 0;
  int on_top = 0;
  int flown = 0;
  int landings = 0;
  int on_islands = 0;
};

constexpr uint32_t kGriffin = 1000;

std::shared_ptr<const nanommo::Content> WithAGriffin() {
  auto content = std::make_shared<nanommo::Content>(
      *nanommo::ReadContent(NANOMMO_CONTENT));
  nanommo::items::Item& griffin = content->items.by_id[kGriffin];
  griffin.set_id(kGriffin);
  griffin.set_name("Griffin");
  griffin.mutable_equip()->set_slot(nanommo::items::SLOT_MOUNT);
  nanommo::items::Mount& mount = *griffin.mutable_mount();
  mount.set_walk(1.8f);
  mount.set_run(5.4f);
  mount.set_jump(0.85f);
  mount.mutable_wings()->set_ahead(9.0f);
  mount.mutable_wings()->set_climb(4.0f);
  mount.mutable_wings()->set_sink(6.0f);
  return content;
}

const std::shared_ptr<const nanommo::Content>& Griffin() {
  static const auto kContent = WithAGriffin();
  return kContent;
}

Corrections Hop(const std::string& name, nanommo::Position from, int jitter,
                float lost, unsigned seed, bool flies = false) {
  const std::shared_ptr<const nanommo::Content>& content = Griffin();
  const int land = nanommo::LandNamed(name);
  const nanommo::Terrain terrain(1 + nanommo::Lands()[land].seed,
                                 nanommo::ShapeOf(content->world, land));
  nanommo::World world(1, terrain, content);
  world.Join(
      1, {.name = "alice", .x = from.x, .z = from.z, .storey = from.storey});
  world.Vanish(1);
  nanommo::Inputs inputs;
  nanommo::Prediction prediction;
  if (flies) {
    EXPECT_TRUE(world.GiveItem(1, "Griffin", 1).ok());
    bool worn = false;
    for (uint32_t slot = 0; !worn && slot < 20; ++slot) {
      worn = world.bags()
                 .Move(1, nanommo::InBag(slot),
                       nanommo::Worn(nanommo::items::SLOT_MOUNT), 0)
                 .ok();
    }
    EXPECT_TRUE(worn);
    EXPECT_TRUE(world.Ride(1).ok());
    prediction.set_pace(
        nanommo::PaceOf(content->items.by_id.at(kGriffin).mount()));
  }
  prediction.Correct(terrain, from, 0, kTick);
  std::deque<std::pair<int, nanommo::protocol::Input>> up;
  std::deque<std::pair<int, nanommo::protocol::World>> down;
  std::mt19937 random(seed);
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  Corrections corrections;
  nanommo::Keys keys;
  float turn = 0.0f;
  int held = 0;
  int due = 0;
  for (int tick = 1; tick <= 1500; ++tick) {
    turn += unit(random) - 0.5f;
    if (tick % 20 == 0) {
      turn += 3.0f * unit(random);
      keys.run = unit(random) < 0.8f;
      keys.x = keys.z = 0.0f;
    }
    if (tick % 100 < 80) {
      keys.x = std::sin(turn);
      keys.z = std::cos(turn);
    }
    if (!flies && --held < -3 && unit(random) < 0.2f) {
      held = static_cast<int>(8.0f * unit(random));
      ++keys.jumps;
      ++corrections.jumps;
    }
    if (flies && tick % 30 == 0) {
      const float pressed = unit(random);
      keys.rise = pressed < 0.35f ? 1.0f : pressed < 0.7f ? -1.0f : 0.0f;
      held = keys.rise > 0.0f ? 30 : -1;
      keys.jumps += keys.rise > 0.0f ? 1 : 0;
    }
    keys.jump = held >= 0;
    if (unit(random) < 0.05f) {
      ++keys.dashes;
      keys.dash_yaw = 6.0f * unit(random);
    }
    nanommo::protocol::Input input;
    input.set_sequence(static_cast<uint32_t>(tick));
    input.set_x(keys.x);
    input.set_z(keys.z);
    input.set_run(keys.run);
    input.set_jumps(keys.jumps);
    input.set_jump(keys.jump);
    input.set_rise(keys.rise);
    input.set_dashes(keys.dashes);
    input.set_dash_yaw(keys.dash_yaw);
    due = std::max(due, tick + 1 +
                            static_cast<int>(static_cast<float>(jitter + 1) *
                                             0.999f * unit(random)));
    up.emplace_back(due, std::move(input));
    prediction.Walk(terrain, static_cast<uint32_t>(tick), keys, kTick);
    while (!up.empty() && up.front().first <= tick) {
      inputs.Take(world, 1, up.front().second);
      up.pop_front();
    }
    inputs.Apply([&world](uint32_t) { return &world; });
    const bool flew = world.players().at(1).air.wings;
    world.Step(std::chrono::milliseconds(50));
    const nanommo::Player& player = world.players().at(1);
    corrections.flown += player.air.wings ? 1 : 0;
    if (flew && !player.air.wings) {
      ++corrections.landings;
      corrections.on_islands +=
          player.storey == nanommo::SkyIslands::kStorey ? 1 : 0;
    }
    if (flies && !player.riding) {
      break;
    }
    corrections.on_top +=
        nanommo::Terrain::Aloft(nanommo::At(player)) && !world.InTheAir(1) ? 1
                                                                           : 0;
    if (unit(random) >= lost) {
      down.emplace_back(tick + 1,
                        nanommo::YouIn(1, player, 1, land, inputs.acked(1)));
    }
    while (!down.empty() && down.front().first <= tick) {
      const nanommo::protocol::World snapshot = std::move(down.front().second);
      down.pop_front();
      const nanommo::Position was{.x = prediction.x(),
                                  .z = prediction.z(),
                                  .storey = prediction.storey(),
                                  .height = prediction.height()};
      const auto [at, air] = nanommo::OwnIn(snapshot, snapshot.players(0));
      prediction.Correct(terrain, at, snapshot.acked(), kTick, air);
      const nanommo::Position now{.x = prediction.x(),
                                  .z = prediction.z(),
                                  .storey = prediction.storey(),
                                  .height = prediction.height()};
      const float off = std::hypot(now.x - was.x, now.z - was.z,
                                   terrain.Level(now) - terrain.Level(was));
      corrections.most = std::max(corrections.most, off);
      corrections.total += off;
      ++corrections.count;
    }
  }
  corrections.dashes = static_cast<int>(world.players().at(1).air.dash.count);
  return corrections;
}

std::vector<float> DrawnDash(const nanommo::Terrain& terrain, int late,
                             bool runs) {
  constexpr float kFrame = 1.0f / 60.0f;
  nanommo::Prediction prediction;
  prediction.Correct(terrain, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  nanommo::Keys keys{.x = runs ? 1.0f : 0.0f, .run = true};
  std::vector<float> ways;
  uint32_t sequence = 0;
  int into = 0;
  float last = 0.0f;
  for (int frame = 0; frame < 60; ++frame) {
    if (frame == 30 + late) {
      ++keys.dashes;
      keys.dash_yaw = 1.5707963f;
    }
    if (++into == 3) {
      into = 0;
      prediction.Walk(terrain, ++sequence, keys, kTick);
    }
    prediction.Settle(kFrame);
    prediction.Lead(terrain, keys, static_cast<float>(into) * kFrame);
    ways.push_back(prediction.shown_x() - last);
    last = prediction.shown_x();
  }
  ways.erase(ways.begin(), ways.begin() + 30 + late);
  return ways;
}

}  // namespace

TEST(Prediction, WalksYouAtOnceOnceTheServerHasPlacedYou) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  prediction.Walk(flat, 1, {.x = 1.0f}, kTick);
  EXPECT_EQ(prediction.x(), nanommo::kWalkSpeed * kTick);
  EXPECT_EQ(prediction.pending(), 1u);
}

TEST(Prediction, WalksAgainThroughWhatTheServerHasntApplied) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  for (uint32_t sequence = 1; sequence <= 3; ++sequence) {
    prediction.Walk(flat, sequence, {.x = 1.0f}, kTick);
  }
  prediction.Correct(flat, {.x = nanommo::kWalkSpeed * kTick, .z = 0.0f}, 1,
                     kTick);
  EXPECT_EQ(prediction.x(), 3 * nanommo::kWalkSpeed * kTick);
  EXPECT_EQ(prediction.pending(), 2u);
  EXPECT_FLOAT_EQ(prediction.shown_x(), prediction.x().metres());
}

TEST(Prediction, WalksYouAtThePaceOfYourMount) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.set_pace({.walk = 2.0f, .run = 6.0f});
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  prediction.Walk(flat, 1, {.x = 1.0f, .run = true}, kTick);
  prediction.Walk(flat, 2, {.x = 1.0f}, kTick);
  EXPECT_NEAR(prediction.x().metres(), 8.0f * kTick, 0.002f);
  prediction.Correct(flat, {.x = 6.0f * kTick, .z = 0.0f}, 1, kTick);
  EXPECT_NEAR(prediction.x().metres(), 8.0f * kTick, 0.002f);
}

TEST(Prediction, TheServerWinsAndTheDifferenceFades) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  for (uint32_t sequence = 1; sequence <= 3; ++sequence) {
    prediction.Walk(flat, sequence, {.x = 1.0f}, kTick);
  }
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 1, kTick);
  EXPECT_EQ(prediction.x(), 2 * nanommo::kWalkSpeed * kTick);
  EXPECT_FLOAT_EQ(prediction.shown_x(), 3 * nanommo::kWalkSpeed * kTick);
  prediction.Settle(1.0f);
  EXPECT_NEAR(prediction.shown_x(), prediction.x().metres(), 1e-6f);
}

TEST(Prediction, TheDifferenceClosesAtAnEvenPace) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  prediction.Correct(flat, {.x = 1.0f, .z = 0.0f}, 0, kTick);
  EXPECT_FLOAT_EQ(prediction.shown_x(), 0.0f);
  prediction.Settle(0.05f);
  EXPECT_NEAR(prediction.shown_x(), 0.5f, 1e-5f);
  prediction.Settle(0.05f);
  EXPECT_FLOAT_EQ(prediction.shown_x(), 1.0f);
}

TEST(Prediction, WhileTheServerSteersYouYouMoveSteadily) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  constexpr float kStep = 0.25f;
  constexpr float kFrame = 1.0f / 60.0f;
  float drawn = prediction.shown_x();
  float least = 1.0f;
  float most = 0.0f;
  for (int tick = 1; tick <= 20; ++tick) {
    prediction.Correct(flat, {.x = tick * kStep, .z = 0.0f}, 0, kTick);
    for (int frame = 0; frame < 3; ++frame) {
      prediction.Settle(kFrame);
      if (tick > 10) {
        least = std::min(least, prediction.shown_x() - drawn);
        most = std::max(most, prediction.shown_x() - drawn);
      }
      drawn = prediction.shown_x();
    }
  }
  EXPECT_NEAR(least, kStep / 3.0f, 0.02f);
  EXPECT_NEAR(most, kStep / 3.0f, 0.02f);
}

TEST(Prediction, YouAreDrawnBetweenTicks) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  prediction.Lead(flat, {.x = 1.0f}, kTick / 2.0f);
  EXPECT_EQ(prediction.x(), 0.0f);
  EXPECT_FLOAT_EQ(prediction.shown_x(), nanommo::kWalkSpeed * kTick / 2.0f);
  prediction.Walk(flat, 1, {.x = 1.0f}, kTick);
  prediction.Lead(flat, {.x = 1.0f}, 0.0f);
  EXPECT_FLOAT_EQ(prediction.shown_x(), nanommo::kWalkSpeed * kTick);
}

TEST(Prediction, AJumpIsntFaded) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  prediction.Correct(flat, {.x = 40.0f, .z = 0.0f}, 0, kTick);
  EXPECT_FLOAT_EQ(prediction.shown_x(), 40.0f);
}

TEST(Prediction, MovesYouAsTheServerSaysWhileItSteersYou) {
  const nanommo::Terrain flat;
  nanommo::Prediction prediction;
  prediction.Correct(flat, {.x = 1.0f, .z = 2.0f}, 0, kTick);
  nanommo::protocol::World world;
  world.set_you(7);
  world.set_steered(true);
  nanommo::protocol::Player* you = world.add_players();
  you->set_id(7);
  you->set_motion(nanommo::protocol::MOTION_RUN);
  you->set_yaw(0.5f);

  const nanommo::protocol::World shown =
      nanommo::Predicted(world, prediction, 0.0f, 0.0f, false);
  EXPECT_EQ(shown.players(0).motion(), nanommo::protocol::MOTION_RUN);
  EXPECT_FLOAT_EQ(shown.players(0).yaw(), 0.5f);
  EXPECT_FLOAT_EQ(shown.players(0).drawn_x(), 1.0f);

  world.set_steered(false);
  EXPECT_EQ(nanommo::Predicted(world, prediction, 0.0f, 0.0f, false)
                .players(0)
                .motion(),
            nanommo::protocol::MOTION_IDLE);
}

TEST(Prediction, GoesUpAndDownACastlesStairsWithTheServer) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const int land = nanommo::LandNamed("Candlemere");
  const nanommo::Terrain castle(1 + nanommo::Lands()[land].seed,
                                nanommo::ShapeOf(world, land));
  const nanommo::Storeys::Bounds in = castle.castle()->bounds();
  std::mt19937 random(9);
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  constexpr uint32_t kLate = 4;
  const auto slope = [&](nanommo::Position at) {
    const auto height = [&](float dx, float dz) {
      const auto floor = [&](float x, float z) {
        return castle.storeys()->Height(at.storey, at.x.metres() + x,
                                        at.z.metres() + z);
      };
      return floor(dx, dz).value_or(floor(0.0f, 0.0f).value_or(0.0f));
    };
    return Vector2{height(0.2f, 0.0f) - height(-0.2f, 0.0f),
                   height(0.0f, 0.2f) - height(0.0f, -0.2f)};
  };
  int climbed = 0;
  int exact = 0;
  int walks = 0;
  while (walks < 120) {
    nanommo::Position server{
        .x = std::lerp(in.x0, in.x1, unit(random)),
        .z = std::lerp(in.z0, in.z1, unit(random)),
        .storey = static_cast<int>(8.0f * unit(random)) - 1};
    const bool on_stairs = walks % 2 == 0;
    if (!castle.Walkable(server) ||
        (on_stairs && (Vector2Length(slope(server)) < 0.05f ||
                       Vector2Length(slope(server)) > 0.5f))) {
      continue;
    }
    const float way = unit(random) < 0.5f ? 1.0f : -1.0f;
    ++walks;
    const auto sent = [](nanommo::Position at) {
      nanommo::protocol::Player player;
      nanommo::Put(player, at);
      return nanommo::PositionOf(player);
    };
    server = sent(server);
    nanommo::Prediction prediction;
    prediction.Correct(castle, server, 0, kTick);
    std::deque<nanommo::Position> late;
    std::deque<nanommo::Position> predicted;
    float turn = 6.28f * unit(random);
    uint32_t rounded = kLate;
    for (uint32_t tick = 1; tick <= 100; ++tick) {
      turn += 0.3f * (unit(random) - 0.5f);
      const Vector2 up = slope(server);
      if (on_stairs && Vector2Length(up) > 0.05f && Vector2Length(up) < 0.5f) {
        turn = std::atan2(way * up.x, way * up.y) + unit(random) - 0.5f;
      }
      const float x = std::sin(turn);
      const float z = std::cos(turn);
      prediction.Walk(castle, tick, {.x = x, .z = z, .run = true}, kTick);
      predicted.push_back({.x = prediction.x(),
                           .z = prediction.z(),
                           .storey = prediction.storey()});
      const int before = server.storey;
      nanommo::WalkAlong(castle, server, x, z, true, kTick);
      nanommo::RoundOff(castle, server);
      climbed += server.storey != before ? 1 : 0;
      late.push_back(server);
      const float at_x = server.x.metres();
      const float at_z = server.z.metres();
      rounded = castle.storeys()->Near(at_x, at_z, at_x, at_z,
                                       nanommo::kRounded - 0.5f)
                    ? rounded + 1
                    : 0;
      if (rounded > kLate) {
        ++exact;
        ASSERT_EQ(predicted.back(), server)
            << walks << " at " << tick << " by " << predicted.back().x << ", "
            << predicted.back().z << " and " << server.x << ", " << server.z;
      }
      if (late.size() > kLate) {
        prediction.Correct(castle, sent(late.front()), tick - kLate, kTick);
        late.pop_front();
      }
    }
  }
  EXPECT_GT(climbed, 15);
  EXPECT_GT(exact, 60 * walks);
}

TEST(Prediction, SwimsDivesAndRisesWithTheServerOverARandomWalk) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  std::mt19937 random(11);
  std::uniform_real_distribution<float> unit(0.0f, 1.0f);
  constexpr std::size_t kLate = 5;
  int dived = 0;
  int waded = 0;
  for (const auto& [name, x, z] : {std::tuple{"Meadows", -53.0f, 20.0f},
                                   {"Meadows", -219.0f, 3.0f},
                                   {"Ashlands", 6.0f, 158.0f},
                                   {"Candlemere", 7.0f, -56.0f}}) {
    const int land = nanommo::LandNamed(name);
    const nanommo::Terrain terrain(1 + nanommo::Lands()[land].seed,
                                   nanommo::ShapeOf(world, land));
    const auto sent = [](nanommo::Position at) {
      nanommo::protocol::Player player;
      nanommo::Put(player, at);
      return nanommo::PositionOf(player);
    };
    for (int walk = 0; walk < 12; ++walk) {
      nanommo::Position server{.x = x, .z = z};
      ASSERT_TRUE(terrain.Swims(server));
      nanommo::Prediction prediction;
      prediction.Correct(terrain, server, 0, kTick);
      std::deque<nanommo::Position> late;
      float turn = 6.28f * unit(random);
      float rise = -1.0f;
      bool still = false;
      std::size_t rounded = kLate;
      for (uint32_t tick = 1; tick <= 200; ++tick) {
        turn += 0.4f * (unit(random) - 0.5f);
        if (tick % 25 == 0) {
          rise = std::round(3.0f * unit(random) - 1.5f);
          still = unit(random) < 0.2f;
        }
        const float to_x = still ? 0.0f : std::sin(turn);
        const float to_z = still ? 0.0f : std::cos(turn);
        prediction.Walk(terrain, tick,
                        {.x = to_x, .z = to_z, .run = true, .rise = rise},
                        kTick);
        nanommo::WalkAlong(terrain, server, to_x, to_z, true, kTick, nullptr,
                           {}, rise);
        nanommo::RoundOff(terrain, server);
        const float at_x = server.x.metres();
        const float at_z = server.z.metres();
        rounded = terrain.storeys() != nullptr &&
                          terrain.storeys()->Near(at_x, at_z, at_x, at_z,
                                                  nanommo::kRounded - 0.5f)
                      ? rounded + 1
                      : 0;
        const float rounding = rounded > kLate ? 0.0f : 0.02f;
        const auto near = [&](nanommo::Coordinate ours,
                              nanommo::Coordinate theirs) {
          ASSERT_NEAR(ours.metres(), theirs.metres(), rounding)
              << name << " at " << tick;
        };
        near(prediction.x(), server.x);
        near(prediction.z(), server.z);
        near(prediction.height(), server.height);
        dived += terrain.Dives(server) ? 1 : 0;
        waded += terrain.Swims(server) ? 0 : 1;
        late.push_back(server);
        if (late.size() > kLate) {
          prediction.Correct(terrain, sent(late.front()), tick - kLate, kTick);
          late.pop_front();
        }
      }
    }
  }
  EXPECT_GT(dived, 1000);
  EXPECT_GT(waded, 200);
}

TEST(Prediction, FloatsUpBetweenTheTicksWithoutKeys) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1 + nanommo::Lands()[0].seed,
                                 nanommo::ShapeOf(world, 0));
  nanommo::Prediction prediction;
  prediction.Correct(terrain, {.x = -53.0f, .z = 20.0f, .height = -1.0f}, 0,
                     kTick);
  EXPECT_FLOAT_EQ(prediction.shown_height(), -1.0f);
  prediction.Lead(terrain, {}, kTick / 2.0f);
  EXPECT_NEAR(prediction.shown_height(),
              -1.0f + terrain.shape().liquid.buoyancy * kTick / 2.0f, 0.002f);
  prediction.Lead(terrain, {.rise = -1.0f}, kTick / 2.0f);
  EXPECT_NEAR(prediction.shown_height(),
              -1.0f - terrain.shape().liquid.dive * kTick / 2.0f, 0.002f);
}

TEST(Prediction, JumpsWithTheServerOverLatencyAndLoss) {
  int on_top = 0;
  for (const auto& [name, x, z] : {std::tuple{"Meadows", 4.0f, 6.0f},
                                   {"Meadows", -45.0f, 20.0f},
                                   {"Candlemere", 0.0f, -20.0f}}) {
    for (const unsigned seed : {1u, 2u, 3u}) {
      const Corrections steady = Hop(name, {.x = x, .z = z}, 0, 0.1f, seed);
      EXPECT_GT(steady.jumps, 100);
      EXPECT_GT(steady.dashes, 10);
      EXPECT_LT(steady.most, 0.002f) << name << " " << seed;
      on_top += steady.on_top;
    }
  }
  EXPECT_GT(on_top, 10);
}

TEST(Prediction, FliesWithTheServerOverLatencyAndLoss) {
  int flown = 0;
  int landings = 0;
  for (const auto& [name, x, z] : {std::tuple{"Meadows", -6.0f, -82.0f},
                                   {"Meadows", 90.0f, 60.0f},
                                   {"Ashlands", 30.0f, 60.0f}}) {
    for (const unsigned seed : {1u, 2u, 3u, 4u}) {
      const Corrections steady =
          Hop(name, {.x = x, .z = z}, 0, 0.1f, seed, true);
      EXPECT_LT(steady.most, 0.002f) << name << " " << seed;
      flown += steady.flown;
      landings += steady.landings;
    }
  }
  EXPECT_GT(flown, 3000);
  EXPECT_GT(landings, 20);
}

TEST(Prediction, FliesBetweenFloatingIslandsWithTheServer) {
  const nanommo::IslandShape shape =
      nanommo::ShapeOf(Griffin()->world, nanommo::LandNamed("Meadows"));
  int on_islands = 0;
  for (const nanommo::SkyIsland& island : shape.sky_islands) {
    if (island.open <= 0.0f) {
      continue;
    }
    for (const unsigned seed : {1u, 2u, 3u, 4u}) {
      const nanommo::Position from{
          .x = island.x, .z = island.z, .storey = nanommo::SkyIslands::kStorey};
      const Corrections steady = Hop("Meadows", from, 0, 0.1f, seed, true);
      EXPECT_LT(steady.most, 0.002f) << island.x << " " << seed;
      on_islands += steady.on_islands;
    }
  }
  EXPECT_GT(on_islands, 5);
}

TEST(Prediction, DrawsADashWithoutALeapWhereverItStartsInATick) {
  const nanommo::world::World world = *nanommo::ReadWorld(NANOMMO_CONTENT);
  const nanommo::Terrain terrain(1 + nanommo::Lands()[0].seed,
                                 nanommo::ShapeOf(world, 0));
  const nanommo::DashRules& rules = terrain.shape().dash;
  for (const bool runs : {false, true}) {
    const float stride = runs ? nanommo::kRunSpeed / 60.0f : 0.0f;
    for (const int late : {0, 1, 2}) {
      const std::vector<float> ways = DrawnDash(terrain, late, runs);
      float way = 0.0f;
      std::size_t frames = 0;
      for (; frames < 20; ++frames) {
        way += ways[frames] - stride;
      }
      EXPECT_NEAR(way, rules.distance, 0.05f) << late;
      EXPECT_LT(ways[0], stride + 0.01f) << late;
      EXPECT_LT(*std::ranges::max_element(ways), 1.2f) << late;
      EXPECT_TRUE(
          std::is_sorted(ways.begin() + 1, ways.begin() + 15,
                         [](float a, float b) { return a > b + 0.05f; }))
          << late;
      EXPECT_NEAR(ways[16], stride, 0.02f) << late;
    }
  }
}

TEST(Prediction, CatchesUpWithADashThatTheServerStarted) {
  const nanommo::Terrain terrain(
      1, {.dash = {.distance = 5.1f, .lasts = 0.22f, .cooldown = 3.0f}});
  nanommo::Prediction prediction;
  prediction.Correct(terrain, {.x = 0.0f, .z = 0.0f}, 0, kTick);
  const nanommo::Keys held{.dashes = 1, .may_jump = false};
  for (const uint32_t sequence : {1u, 2u, 3u, 4u}) {
    prediction.Walk(terrain, sequence, held, kTick);
  }
  prediction.Lead(terrain, held, 0.0f);
  EXPECT_EQ(prediction.shown_x(), 0.0f);
  prediction.Correct(terrain, {.x = 2.0f, .z = 0.0f}, 1, kTick,
                     {.dash = {.left = 0.17f,
                               .cooldown = 3.0f,
                               .yaw = 1.5707963f,
                               .presses = 1,
                               .count = 1}});
  prediction.Lead(terrain, held, 0.0f);
  EXPECT_GT(prediction.x().metres(), 4.0f);
  EXPECT_NEAR(prediction.shown_x(), 0.0f, 0.001f);
  float last = 0.0f;
  for (int frame = 0; frame < 12; ++frame) {
    prediction.Settle(1.0f / 60.0f);
    prediction.Lead(terrain, held, 0.0f);
    EXPECT_LT(prediction.shown_x() - last, 1.2f);
    last = prediction.shown_x();
  }
  EXPECT_NEAR(last, prediction.x().metres(), 0.001f);
}

TEST(Prediction, StaysNearTheServerWhenInputsComeInBursts) {
  for (const unsigned seed : {1u, 2u, 3u}) {
    const Corrections bursts =
        Hop("Meadows", {.x = 4.0f, .z = 6.0f}, 2, 0.1f, seed);
    EXPECT_LT(bursts.total / static_cast<float>(bursts.count), 0.05f) << seed;
  }
}
