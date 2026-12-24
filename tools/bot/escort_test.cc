#include "tools/bot/escort.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "absl/status/statusor.h"
#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "server/world/air.h"
#include "server/world/walking.h"
#include "tools/bot/crowd.h"

namespace nanommo {
namespace {

using Clock = std::chrono::steady_clock;

constexpr float kTick = 0.05f;
constexpr Pace kGriffin{.walk = 1.8f,
                        .run = 5.4f,
                        .leap = 0.85f,
                        .wings = {.ahead = 9.0f, .climb = 4.0f, .sink = 6.0f}};

const Terrain& Meadows() {
  static const auto* const kTerrain = [] {
    const absl::StatusOr<world::World> world = ReadWorld(NANOMMO_CONTENT);
    return new Terrain(1 + Lands()[0].seed, ShapeOf(*world, 0));
  }();
  return *kTerrain;
}

float LevelOver(const Terrain& terrain, Position at) {
  const std::optional<Room> room =
      terrain.RoomAt(at.storey, at.x, at.z, terrain.Level(at));
  return terrain.Level(at) - (room ? room->under : 0.0f);
}

struct Rider {
  Position at;
  Air air;
  bool riding = false;
  Keys keys;
  int stands = 0;
  int longest = 0;

  void Go(const Terrain& terrain) {
    const Position before = at;
    Move(terrain, at, air, keys, kTick, nullptr, riding ? kGriffin : Pace{});
    const bool still =
        std::hypot(at.x - before.x, at.z - before.z) < 0.01f &&
        std::abs(terrain.Level(at) - terrain.Level(before)) < 0.01f;
    stands = still && air.wings ? stands + 1 : 0;
    longest = std::max(longest, stands);
  }
};

class Wing {
 public:
  Wing(const Terrain& terrain, Place start, uint32_t size) : terrain_(terrain) {
    leader_.at = PositionOf(start);
    for (uint32_t i = 0; i < size; ++i) {
      riders_.emplace_back().at = PositionOf(
          LandingNear(terrain, start, 2.0f + static_cast<float>(i), 0.0f, i)
              .value_or(start));
      escorts_.emplace_back(i);
      places_.emplace_back(i);
    }
  }

  void Run(float seconds, const Keys& keys = {}) {
    for (float since = 0.0f; since < seconds; since += kTick) {
      const uint32_t presses = leader_.keys.jumps;
      const bool held = leader_.keys.jump;
      leader_.keys = keys;
      leader_.keys.jumps = presses + (keys.jump && !held ? 1 : 0);
      leader_.Go(terrain_);
      for (std::size_t i = 0; i < riders_.size(); ++i) {
        Rider& me = riders_[i];
        const Escort::Orders orders = escorts_[i].Step(
            {.terrain = terrain_,
             .me = me.at,
             .riding = me.riding,
             .wings = me.air.wings,
             .them = seen_ ? std::optional(leader_.at) : std::nullopt,
             .they_ride = leader_.riding,
             .place = places_[i]},
            now_);
        if (orders.keys.ride() && !me.air.wings) {
          me.riding = !me.riding;
        }
        const uint32_t jumps = me.keys.jumps + (orders.jumps ? 1 : 0);
        me.keys = {.jumps = jumps};
        if (escorts_[i].flies()) {
          me.keys = {.x = orders.keys.x(),
                     .z = orders.keys.z(),
                     .run = orders.keys.run(),
                     .rise = orders.keys.rise(),
                     .jumps = jumps,
                     .jump = orders.keys.jump()};
        }
        me.Go(terrain_);
      }
      now_ += std::chrono::milliseconds(50);
    }
  }

  void TakeOff(float height) {
    leader_.riding = true;
    Run(3.0f);
    while (LevelOver(terrain_, leader_.at) < height) {
      Run(kTick, {.rise = 1.0f, .jump = true});
    }
  }

  void TouchDown() {
    for (int tick = 0; tick < 1000 && leader_.air.wings; ++tick) {
      Run(kTick, {.rise = -1.0f});
    }
    ASSERT_FALSE(leader_.air.wings);
    leader_.riding = false;
  }

  int Flying() const {
    return static_cast<int>(std::ranges::count_if(
        riders_, [](const Rider& rider) { return rider.air.wings; }));
  }

  void set_seen(bool seen) { seen_ = seen; }
  std::vector<std::optional<uint32_t>>& places() { return places_; }
  Rider& leader() { return leader_; }
  std::vector<Rider>& riders() { return riders_; }
  const std::vector<Escort>& escorts() const { return escorts_; }

 private:
  const Terrain& terrain_;
  Rider leader_;
  std::vector<Rider> riders_;
  std::vector<Escort> escorts_;
  std::vector<std::optional<uint32_t>> places_;
  bool seen_ = true;
  Clock::time_point now_ = Clock::time_point(std::chrono::hours(1));
};

constexpr Place kField{.x = -85.0f, .z = -20.0f};

}  // namespace

TEST(Escort, KeepsStationsApartAndClearOfTheCamera) {
  for (float seconds = 0.0f; seconds < 60.0f; seconds += 0.5f) {
    for (uint32_t place = 0; place < kMostFlyers; ++place) {
      const Station one = StationOf(place, seconds);
      EXPECT_GT(std::abs(one.side), kOpen) << place;
      EXPECT_LT(std::hypot(one.side, one.ahead), 24.0f) << place;
      for (uint32_t other = 0; other < place; ++other) {
        const Station two = StationOf(other, seconds);
        EXPECT_GT(std::hypot(one.side - two.side, one.ahead - two.ahead,
                             one.over - two.over),
                  3.5f)
            << place << " and " << other;
      }
    }
  }
}

TEST(Escort, FillsTheWingWithTheNearestAndKeepsThem) {
  std::vector<Candidate> bots = {{.able = true, .away = 30.0f},
                                 {.able = false, .away = 1.0f},
                                 {.able = true, .away = 4.0f},
                                 {.able = true, .away = 9.0f}};
  FillWing(bots, 2);
  EXPECT_EQ(bots[0].place, std::nullopt);
  EXPECT_EQ(bots[1].place, std::nullopt);
  EXPECT_EQ(bots[2].place, 0u);
  EXPECT_EQ(bots[3].place, 1u);
  bots[0].away = 0.5f;
  bots[2].able = false;
  FillWing(bots, 2);
  EXPECT_EQ(bots[0].place, 0u);
  EXPECT_EQ(bots[2].place, std::nullopt);
  EXPECT_EQ(bots[3].place, 1u);
  FillWing(bots, 0);
  EXPECT_EQ(bots[0].place, std::nullopt);
  EXPECT_EQ(bots[3].place, std::nullopt);
}

TEST(Escort, LandsOnOpenGroundOutsideTheTown) {
  const Terrain& terrain = Meadows();
  for (const Place near : {Place{}, kField, Place{.x = -58.0f, .z = -84.0f}}) {
    for (uint32_t seed = 0; seed < 20; ++seed) {
      const std::optional<Place> at =
          LandingNear(terrain, near, 4.0f, 130.0f, seed);
      ASSERT_TRUE(at);
      EXPECT_TRUE(CanStand(&terrain, *at));
      EXPECT_FALSE(terrain.InTown(at->x, at->z));
      const Position on = PositionOf(*at);
      const std::optional<Room> room = terrain.RoomAt(0, on.x, on.z, 130.0f);
      ASSERT_TRUE(room);
      EXPECT_LE(room->under, terrain.Rest(on) + 0.1f);
    }
  }
}

TEST(Escort, TakesOffWithThemFliesBesideThemAndLandsWithThem) {
  const Terrain& terrain = Meadows();
  Wing wing(terrain, kField, 6);
  wing.TakeOff(30.0f);
  EXPECT_EQ(wing.Flying(), 6);
  wing.Run(8.0f, {.x = -0.6f, .z = 0.6f, .run = true});
  float nearest = std::numeric_limits<float>::infinity();
  for (const Rider& rider : wing.riders()) {
    const float dx = rider.at.x - wing.leader().at.x;
    const float dz = rider.at.z - wing.leader().at.z;
    EXPECT_LT(std::hypot(dx, dz), 22.0f);
    EXPECT_GT(std::hypot(dx, dz), 4.0f);
    EXPECT_LT(
        std::abs(terrain.Level(rider.at) - terrain.Level(wing.leader().at)),
        6.0f);
    nearest = std::min(nearest, std::hypot(dx, dz));
  }
  wing.TouchDown();
  wing.Run(15.0f);
  EXPECT_EQ(wing.Flying(), 0);
  for (const Rider& rider : wing.riders()) {
    EXPECT_FALSE(rider.riding);
    EXPECT_FALSE(terrain.Swims(rider.at));
    EXPECT_LT(rider.longest, 40);
  }
}

TEST(Escort, TurnsRoundAPlayerWhoHoversAndNeverStandsInTheAir) {
  const Terrain& terrain = Meadows();
  Wing wing(terrain, kField, 6);
  wing.TakeOff(40.0f);
  wing.Run(60.0f);
  EXPECT_EQ(wing.Flying(), 6);
  for (const Rider& rider : wing.riders()) {
    EXPECT_LT(rider.longest, 20);
    const float away = std::hypot(rider.at.x - wing.leader().at.x,
                                  rider.at.z - wing.leader().at.z);
    EXPECT_GT(away, 11.0f);
    EXPECT_LT(away, 26.0f);
  }
}

TEST(Escort, CirclesAnIslandThatTheyLandOnAndTiresOfIt) {
  const Terrain& terrain = Meadows();
  Wing wing(terrain, kField, 6);
  wing.TakeOff(90.0f);
  for (int tick = 0; tick < 800; ++tick) {
    const float dx = -58.0f - wing.leader().at.x.metres();
    const float dz = -84.0f - wing.leader().at.z.metres();
    const float away = std::hypot(dx, dz);
    if (away < 1.0f) {
      break;
    }
    wing.Run(kTick, {.x = dx / away, .z = dz / away, .run = true});
  }
  wing.TouchDown();
  ASSERT_TRUE(terrain.OnSkyIsland(wing.leader().at));
  wing.Run(40.0f);
  EXPECT_EQ(wing.Flying(), 6);
  wing.Run(180.0f);
  EXPECT_EQ(wing.Flying(), 0);
  for (const Rider& rider : wing.riders()) {
    EXPECT_LT(terrain.Level(rider.at), 40.0f);
    EXPECT_LT(rider.longest, 60);
  }
}

TEST(Escort, LandsOnceItLosesThemOrItsPlace) {
  const Terrain& terrain = Meadows();
  Wing wing(terrain, kField, 4);
  wing.TakeOff(30.0f);
  ASSERT_EQ(wing.Flying(), 4);
  wing.places()[1] = std::nullopt;
  wing.Run(14.0f);
  EXPECT_FALSE(wing.riders()[1].air.wings);
  EXPECT_EQ(wing.Flying(), 3);
  wing.set_seen(false);
  wing.Run(25.0f);
  EXPECT_EQ(wing.Flying(), 0);
  for (const Escort& escort : wing.escorts()) {
    EXPECT_EQ(escort.stage(), Escort::Stage::kGround);
    EXPECT_FALSE(escort.hangs());
  }
}

TEST(Escort, ComesDownWhenItCantMove) {
  const Terrain& terrain = Meadows();
  Escort escort(3);
  Rider me{.at = PositionOf(kField), .riding = true};
  me.at.height = Coordinate(20.0f);
  me.air.wings = true;
  Position them = me.at;
  them.x += 15.0f;
  Clock::time_point now{std::chrono::hours(1)};
  std::optional<float> down_after;
  bool hangs = false;
  for (float since = 0.0f; since < 60.0f && !hangs; since += kTick) {
    them.z += since < 40.0f ? 0.1f : 0.0f;
    const Escort::Orders orders = escort.Step({.terrain = terrain,
                                               .me = me.at,
                                               .riding = true,
                                               .wings = true,
                                               .them = them,
                                               .they_ride = true,
                                               .place = 0},
                                              now);
    if (!down_after && escort.stage() == Escort::Stage::kDown && since > 1.0f) {
      down_after = since;
      EXPECT_LE(orders.keys.rise(), 0.0f);
    }
    hangs = escort.hangs();
    now += std::chrono::milliseconds(50);
  }
  ASSERT_TRUE(down_after);
  EXPECT_LT(*down_after, 9.0f);
  EXPECT_TRUE(hangs);
}

TEST(Escort, StaysOnFootInTown) {
  Wing wing(Meadows(), {.x = 3.0f, .z = 3.0f}, 4);
  for (Rider& rider : wing.riders()) {
    rider.at = PositionOf({.x = 3.0f, .z = 3.0f});
  }
  wing.leader().riding = true;
  wing.Run(6.0f);
  for (const Rider& rider : wing.riders()) {
    EXPECT_FALSE(rider.riding);
  }
}

}  // namespace nanommo
