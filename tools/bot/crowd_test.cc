#include "tools/bot/crowd.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <numbers>
#include <set>
#include <string>
#include <vector>

#include "gtest/gtest.h"

#include "common/content/world.h"
#include "common/terrain/lands.h"
#include "server/world/walking.h"

namespace nanommo {
namespace {

using Clock = std::chrono::steady_clock;

constexpr uint32_t kLeader = 1000;
constexpr float kTick = 0.05f;

float Between(const protocol::Player& a, const protocol::Player& b) {
  return std::hypot(a.drawn_x() - b.drawn_x(), a.drawn_z() - b.drawn_z());
}

struct Spread {
  float nearest = 0.0f;
  float varies = 0.0f;
  float closest = std::numeric_limits<float>::infinity();
  float farthest = 0.0f;
  float alike = 0.0f;
};

class Crowd {
 public:
  Crowd(uint32_t size, bool formation, const Terrain* terrain = nullptr,
        Place start = {})
      : formation_(formation), terrain_(terrain) {
    players_[kLeader].set_id(kLeader);
    PutAt(players_[kLeader], start);
    for (uint32_t number = 2; number < 2 + size; ++number) {
      protocol::Player& player = players_[number];
      player.set_id(number);
      PutAt(player, {.x = start.x + 0.4f * static_cast<float>(number % 6),
                     .z = start.z + 0.4f * static_cast<float>(number / 6)});
      followers_.emplace(number, Follower(number));
      keeping_up_[number] = {};
      set_off_[number] = -1.0f;
    }
  }

  void Run(float seconds, float leader_x = 0.0f, float leader_z = 0.0f) {
    for (auto& [number, at] : set_off_) {
      at = -1.0f;
      from_[number] = {.x = players_[number].drawn_x(),
                       .z = players_[number].drawn_z()};
    }
    for (since_ = 0.0f; since_ < seconds; since_ += kTick) {
      protocol::Input keys;
      keys.set_x(leader_x);
      keys.set_z(leader_z);
      keys.set_run(true);
      Move(players_[kLeader], keys);
      for (auto& [number, follower] : followers_) {
        Step(number, follower);
      }
      now_ += std::chrono::milliseconds(50);
      ++tick_;
    }
  }

  Spread Measure() const {
    Spread spread;
    std::vector<float> nearest;
    float x = 0.0f;
    float z = 0.0f;
    for (const auto& [number, follower] : followers_) {
      const protocol::Player& me = players_.at(number);
      float best = std::numeric_limits<float>::infinity();
      for (const auto& [other, player] : players_) {
        best = other == number ? best : std::min(best, Between(me, player));
      }
      nearest.push_back(best);
      spread.nearest += best / static_cast<float>(followers_.size());
      spread.closest = std::min(spread.closest, best);
      spread.farthest =
          std::max(spread.farthest, Between(me, players_.at(kLeader)));
      x += std::sin(me.yaw()) / static_cast<float>(followers_.size());
      z += std::cos(me.yaw()) / static_cast<float>(followers_.size());
    }
    for (const float one : nearest) {
      spread.varies += (one - spread.nearest) * (one - spread.nearest) /
                       static_cast<float>(nearest.size());
    }
    spread.varies = std::sqrt(spread.varies);
    spread.alike = std::hypot(x, z);
    return spread;
  }

  void Save(const std::string& name) const {
    const char* const folder = std::getenv("NANOMMO_CROWD_CSV");
    if (folder == nullptr) {
      return;
    }
    std::ofstream file(std::string(folder) + "/" + name + ".csv");
    for (const auto& [number, player] : players_) {
      const bool leads = number == kLeader;
      file << number << ',' << player.drawn_x() << ',' << player.drawn_z()
           << ',' << player.yaw() << ',' << player.motion() << ','
           << (leads ? 0 : SeatOf(number).size) << ','
           << (!leads && !formation_ && followers_.at(number).sits()) << '\n';
    }
  }

  const std::map<uint32_t, protocol::Player>& players() const {
    return players_;
  }
  const std::map<uint32_t, Follower>& followers() const { return followers_; }
  const std::map<uint32_t, float>& set_off() const { return set_off_; }

 private:
  static void PutAt(protocol::Player& player, Place at) {
    player.set_drawn_x(at.x);
    player.set_drawn_z(at.z);
  }

  void Move(protocol::Player& player, const protocol::Input& keys) const {
    if (keys.x() == 0.0f && keys.z() == 0.0f) {
      player.set_motion(protocol::MOTION_IDLE);
      return;
    }
    const float reach = kTick * (keys.run() ? kRunSpeed : kWalkSpeed);
    PutAt(player, {.x = player.drawn_x() + reach * keys.x(),
                   .z = player.drawn_z() + reach * keys.z()});
    player.set_yaw(std::atan2(keys.x(), keys.z()));
    player.set_motion(keys.run() ? protocol::MOTION_RUN
                                 : protocol::MOTION_WALK);
  }

  void Step(uint32_t number, Follower& follower) {
    protocol::Player& me = players_[number];
    const protocol::Player& them = players_[kLeader];
    const Place at{.x = me.drawn_x(), .z = me.drawn_z()};
    if (formation_) {
      Move(me, KeepUp(keeping_up_[number],
                      FollowPlace(number, them.drawn_x(), them.drawn_z()), at.x,
                      at.z, them.motion() == protocol::MOTION_RUN));
    } else {
      follower.Track(them);
      if ((tick_ + number) % 4 == 0) {
        follower.Look({.them = them,
                       .players = players_,
                       .you = number,
                       .terrain = terrain_},
                      at, me.yaw(), now_);
      }
      Move(me, follower.Step(at, now_));
    }
    if (set_off_[number] < 0.0f &&
        std::hypot(me.drawn_x() - from_[number].x,
                   me.drawn_z() - from_[number].z) > 1.5f) {
      set_off_[number] = since_;
    }
  }

  bool formation_;
  const Terrain* terrain_;
  std::map<uint32_t, protocol::Player> players_;
  std::map<uint32_t, Follower> followers_;
  std::map<uint32_t, KeepingUp> keeping_up_;
  std::map<uint32_t, float> set_off_;
  std::map<uint32_t, Place> from_;
  float since_ = 0.0f;
  int tick_ = 0;
  Clock::time_point now_ = Clock::time_point(std::chrono::hours(5));
};

Spread Report(const std::string& name, const Crowd& crowd) {
  const Spread spread = crowd.Measure();
  crowd.Save(name);
  std::cout << name << " nearest " << spread.nearest << " m, deviation "
            << spread.varies << ", closest " << spread.closest << ", farthest "
            << spread.farthest << ", facing alike " << spread.alike << '\n';
  return spread;
}

TEST(Crowd, StandsUnevenlyAndFacesAllWaysAroundAStillLeader) {
  Crowd formation(25, true);
  Crowd crowd(25, false);
  for (Crowd* one : {&formation, &crowd}) {
    one->Run(8.0f);
    one->Run(8.0f, 0.8f, 0.6f);
    one->Run(20.0f);
  }
  const Spread before = Report("before", formation);
  const Spread after = Report("after", crowd);
  EXPECT_GT(after.varies / after.nearest,
            2.0f * before.varies / before.nearest);
  EXPECT_GT(after.varies, 0.5f);
  EXPECT_GE(after.closest, 0.5f);
  EXPECT_GT(after.farthest, before.farthest + 2.0f);
  EXPECT_GT(before.alike, 0.7f);
  EXPECT_LT(after.alike, 0.4f);
}

TEST(Crowd, HoldsAHundredWithoutAnOverlap) {
  Crowd crowd(100, false);
  crowd.Run(10.0f);
  crowd.Run(8.0f, 0.0f, 1.0f);
  crowd.Run(30.0f);
  const Spread spread = Report("hundred", crowd);
  EXPECT_GE(spread.closest, 0.6f);
  crowd.Run(300.0f);
  EXPECT_GE(Report("later", crowd).closest, 0.5f);
  EXPECT_LT(spread.farthest, 30.0f);
}

TEST(Crowd, SetsOffAtDifferentMoments) {
  Crowd crowd(25, false);
  crowd.Run(20.0f);
  crowd.Run(8.0f, 1.0f, 0.0f);
  crowd.Save("moving");
  float first = std::numeric_limits<float>::infinity();
  float last = 0.0f;
  for (const auto& [number, at] : crowd.set_off()) {
    EXPECT_LT(Between(crowd.players().at(number), crowd.players().at(kLeader)),
              30.0f);
    first = std::min(first, at);
    last = std::max(last, at);
  }
  EXPECT_GT(first, 1.0f);
  EXPECT_GT(last - first, 1.2f);
}

TEST(Crowd, TakesPlacesThatTheTerrainHasRoomFor) {
  const auto world = ReadWorld(NANOMMO_CONTENT);
  ASSERT_TRUE(world.ok());
  const Terrain terrain(1 + Lands()[0].seed, ShapeOf(*world, 0));
  Crowd crowd(25, false, &terrain, {.x = 0.0f, .z = 2.0f});
  crowd.Run(20.0f);
  for (const auto& [number, follower] : crowd.followers()) {
    EXPECT_TRUE(CanStand(&terrain, follower.place())) << number;
  }
  EXPECT_GE(Report("square", crowd).closest, 0.5f);
}

TEST(Crowd, GroupsStandCloseAndApartFromTheOthers) {
  int alone = 0;
  int edges = 0;
  for (const uint32_t shift : {0u, 7u, 31u}) {
    for (uint32_t one = 0; one < 100; ++one) {
      const Seat seat = SeatOf(one, shift);
      alone += seat.size == 1 ? 1 : 0;
      edges += seat.edge ? 1 : 0;
      EXPECT_GE(std::hypot(seat.at.x, seat.at.z), 1.8f);
      for (uint32_t other = 0; other < one; ++other) {
        const Seat next = SeatOf(other, shift);
        const float away =
            std::hypot(seat.at.x - next.at.x, seat.at.z - next.at.z);
        EXPECT_GE(away, kElbows) << one << " and " << other;
        if (seat.group == next.group) {
          EXPECT_LE(away, 2.0f);
        }
      }
    }
  }
  EXPECT_GT(alone, 3 * 8);
  EXPECT_GT(edges, 3 * 2);
}

TEST(Crowd, TakesTurnsAtFollowing) {
  const Clock::time_point start(std::chrono::hours(9));
  for (const uint32_t size : {25u, 100u}) {
    std::map<uint32_t, int> changes;
    std::map<uint32_t, bool> followed;
    float least = 1.0f;
    float most = 0.0f;
    for (int second = 0; second < 1800; second += 5) {
      const Clock::time_point now = start + std::chrono::seconds(second);
      float share = 0.0f;
      for (uint32_t number = 2; number < 2 + size; ++number) {
        const bool follows = Follows(number, 0.6f, now);
        share += follows ? 1.0f / static_cast<float>(size) : 0.0f;
        changes[number] += second > 0 && follows != followed[number] ? 1 : 0;
        followed[number] = follows;
      }
      least = std::min(least, share);
      most = std::max(most, share);
    }
    std::cout << size << " bots, " << least << " to " << most << " follow\n";
    EXPECT_GE(least, 0.45f);
    EXPECT_LE(most, 0.71f);
    for (const auto& [number, count] : changes) {
      EXPECT_GE(count, 5) << number;
      EXPECT_LE(count, 8) << number;
    }
    EXPECT_EQ(RankOf(size, 1.0f, start), size);
  }
}

TEST(Crowd, StepsAsideFromWhoStandsThere) {
  std::map<uint32_t, protocol::Player> players;
  players[1].set_drawn_x(3.0f);
  players[2].set_drawn_x(9.0f);
  const auto beside = Vacant({.x = 3.2f}, 2, players, nullptr);
  ASSERT_TRUE(beside.has_value());
  EXPECT_GE(std::hypot(beside->x - 3.0f, beside->z), kElbows);
  EXPECT_LT(std::hypot(beside->x - 3.2f, beside->z), 1.6f);
  EXPECT_EQ(Vacant({.x = 9.0f}, 2, players, nullptr)->x, 9.0f);
}

TEST(Crowd, TurnsOnTheSpot) {
  Turning turning;
  const Clock::time_point start(std::chrono::hours(1));
  turning.Face(2.0f, 0.0f, start);
  float x = 0.0f;
  float z = 0.0f;
  float yaw = 0.0f;
  int ticks = 0;
  while (turning.turning() && ticks < 40) {
    const protocol::Input input = turning.Step(start);
    x += kTick * kWalkSpeed * input.x();
    z += kTick * kWalkSpeed * input.z();
    yaw = std::atan2(input.x(), input.z());
    ++ticks;
  }
  EXPECT_NEAR(yaw, 2.0f, 0.01f);
  EXPECT_LT(ticks, 15);
  EXPECT_LT(std::hypot(x, z), 0.12f);
}

TEST(Crowd, ShowsAnEmoteNowAndThen) {
  const auto content = ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(content.ok());
  EXPECT_NE(EmoteNamed(*content, "sit"), 0u);
  EXPECT_EQ(EmoteNamed(*content, "fly"), 0u);
  for (const uint32_t size : {25u, 100u}) {
    int shown = 0;
    for (uint32_t number = 0; number < size; ++number) {
      Gestures gestures(number);
      for (int second = 0; second < 3600; ++second) {
        const Clock::time_point now(std::chrono::seconds(20000 + second));
        shown += gestures.Next(*content, size, false, now) != 0 ? 1 : 0;
      }
    }
    EXPECT_GT(shown, 90);
    EXPECT_LT(shown, 260);
  }
}

TEST(Crowd, StrokesAPetNowAndThenIfItHasOne) {
  const auto content = ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(content.ok());
  const uint32_t pet = EmoteNamed(*content, "pet");
  ASSERT_NE(pet, 0u);
  for (const bool has : {false, true}) {
    int strokes = 0;
    for (uint32_t number = 0; number < 25; ++number) {
      Gestures gestures(number);
      for (int second = 0; second < 3600; ++second) {
        const Clock::time_point now(std::chrono::seconds(20000 + second));
        strokes += gestures.Next(*content, 25, has, now) == pet ? 1 : 0;
      }
    }
    EXPECT_EQ(strokes > 0, has);
  }
}

TEST(Crowd, StrokesPetsTogetherButNotAtOnce) {
  const auto content = ReadContent(NANOMMO_CONTENT);
  ASSERT_TRUE(content.ok());
  const uint32_t pet = EmoteNamed(*content, "pet");
  const Clock::time_point start(std::chrono::seconds(20000));
  std::set<int> begun;
  for (uint32_t number = 0; number < 25; ++number) {
    Gestures gestures(number);
    EXPECT_EQ(gestures.Pet(*content, start), 0u);
    gestures.PetSoon(start);
    int strokes = 0;
    for (int tenth = 0; tenth < 100; ++tenth) {
      if (gestures.Pet(*content,
                       start + std::chrono::milliseconds(100 * tenth)) == pet) {
        ++strokes;
        begun.insert(tenth);
      }
    }
    EXPECT_EQ(strokes, 1);
  }
  EXPECT_GE(*begun.begin(), 3);
  EXPECT_LE(*begun.rbegin(), 20);
  EXPECT_GT(begun.size(), 8u);
}

}  // namespace
}  // namespace nanommo
