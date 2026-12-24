#include "tools/bot/escort.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <span>
#include <vector>

#include "tools/bot/crowd.h"

namespace nanommo {

namespace {

using Clock = std::chrono::steady_clock;
using Seconds = std::chrono::duration<float>;

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

constexpr std::array<Station, kMostFlyers> kStations = {{
    {.side = -7.0f, .ahead = -1.5f, .over = 0.8f},
    {.side = -11.5f, .ahead = 6.5f, .over = 2.0f},
    {.side = 7.5f, .ahead = -3.0f, .over = -0.9f},
    {.side = 12.5f, .ahead = 1.5f, .over = 1.4f},
    {.side = -14.0f, .ahead = -0.5f, .over = -1.3f},
    {.side = 8.5f, .ahead = 8.0f, .over = 1.9f},
    {.side = -7.5f, .ahead = 14.0f, .over = -0.6f},
    {.side = 15.5f, .ahead = 10.0f, .over = 0.2f},
}};

// Meters above what a body stands on, past a jump on a mount.
constexpr float kFlies = 1.5f;
// Meters above the land, for the top of an island or a tower.
constexpr float kUp = 6.0f;
constexpr float kOverAnIsland = 9.0f;
constexpr float kOverGround = 4.0f;

// Meters to the followed player, past which a flyer gives up. Players see
// others 64 m away.
constexpr float kLosesThem = 55.0f;
constexpr float kLosesLevel = 60.0f;

// Meters of open sky for a take-off.
constexpr float kOpenSky = 8.0f;

// m/s. Below it the followed player hovers.
constexpr float kHovers = 1.5f;
constexpr float kCircles = 4.5f;

// Seconds to close a gap, across and up.
constexpr float kClosing = 1.3f;
constexpr float kLevels = 2.0f;

// Meters.
constexpr float kProgress = 0.6f;
constexpr float kAboveIt = 2.0f;
// Free of trees and the edges of islands round a landing.
constexpr float kFreeRound = 2.8f;
constexpr float kLowThings = 1.0f;
constexpr float kFarthestLanding = 80.0f;
// Square meters of land per place tried.
constexpr float kTries = 6.0f;

constexpr auto kUnseen = std::chrono::seconds(2);
constexpr auto kStillAfter = std::chrono::milliseconds(2500);
constexpr auto kMostCircling = std::chrono::seconds(150);
constexpr auto kJustLanded = std::chrono::milliseconds(500);
constexpr auto kAskAgain = std::chrono::milliseconds(2500);
constexpr auto kPressAgain = std::chrono::milliseconds(1200);
constexpr auto kWingsOpen = std::chrono::seconds(4);
constexpr auto kHeld = std::chrono::milliseconds(1500);
constexpr auto kDetour = std::chrono::milliseconds(1800);
constexpr auto kForgets = std::chrono::seconds(12);
constexpr auto kRests = std::chrono::seconds(20);
constexpr auto kLongestLanding = std::chrono::seconds(60);
constexpr auto kLookAgain = std::chrono::milliseconds(500);
constexpr int kMostDetours = 3;

float Length(Place way) { return std::hypot(way.x, way.z); }

Place At(Position at) { return {.x = at.x.metres(), .z = at.z.metres()}; }

Place Between(Place from, Place to) {
  return {.x = to.x - from.x, .z = to.z - from.z};
}

Place Capped(Place way, float most) {
  const float length = Length(way);
  const float share = length > most ? most / length : 1.0f;
  return {.x = way.x * share, .z = way.z * share};
}

float Delay(Clock::duration time) { return Seconds(time).count(); }

// Share of the way to a new value after `seconds`, for a smoothing over `over`.
float Eased(float seconds, float over) {
  return 1.0f - std::exp(-seconds / over);
}

float SecondsOf(Clock::time_point now) {
  return static_cast<float>(
             std::chrono::duration_cast<std::chrono::milliseconds>(
                 now.time_since_epoch())
                 .count() %
             86'400'000) /
         1000.0f;
}

// Level of what's under a body, which is the ground, a roof or an island.
float Top(const Terrain& terrain, Position at) {
  const std::optional<Room> room =
      terrain.RoomAt(at.storey, at.x, at.z, terrain.Level(at));
  return room ? room->under : terrain.Rest(at);
}

float GroundAt(const Terrain& terrain, Place at) {
  return terrain.Rest(PositionOf(at));
}

// Whether wings come down here from `level` without meeting more than low
// things, such as a stone.
bool OpenAbove(const Terrain& terrain, Place at, float level) {
  const Position on = PositionOf(at);
  const float ground = terrain.Rest(on);
  const std::optional<Room> room =
      terrain.RoomAt(0, on.x, on.z, std::max(level, ground + kLowThings));
  return room && room->storey == 0 && room->under <= ground + kLowThings;
}

bool CanMount(const Terrain& terrain, Position me) {
  return !terrain.InTown(me.x.metres(), me.z.metres()) && !terrain.Swims(me) &&
         terrain.Level(me) - Top(terrain, me) < 0.1f;
}

void Fly(const Escort::Sight& sight, Place velocity, float level,
         protocol::Input& keys) {
  const Place way = Capped(velocity, sight.speed);
  keys.set_x(way.x / sight.speed);
  keys.set_z(way.z / sight.speed);
  keys.set_run(true);
  const float up = level - sight.terrain.Level(sight.me);
  keys.set_rise(std::abs(up) < 0.15f ? 0.0f
                                     : std::clamp(up / kLevels, -1.0f, 1.0f));
}

}  // namespace

Station StationOf(uint32_t place, float seconds) {
  Station station = kStations[place % kMostFlyers];
  const auto sway = [&](uint32_t what, float metres) {
    const float period = 5.0f + 6.0f * Noise(place, 100 + what);
    return metres *
           std::sin(kTurn * (seconds / period + Noise(place, 200 + what)));
  };
  station.side += sway(0, 1.0f);
  station.ahead += sway(1, 1.3f);
  station.over += sway(2, 0.6f);
  return station;
}

Ring RingOf(uint32_t place) {
  const uint32_t nth = place % kMostFlyers;
  return {.radius = 13.0f + 1.6f * static_cast<float>(nth),
          .over = 1.1f * static_cast<float>(3 * nth % kMostFlyers) - 3.0f};
}

void FillWing(std::span<Candidate> bots, uint32_t most) {
  std::array<bool, kMostFlyers> taken{};
  most = std::min(most, kMostFlyers);
  for (Candidate& bot : bots) {
    if (!bot.able || (bot.place && *bot.place >= most)) {
      bot.place.reset();
    }
    if (bot.place) {
      taken[*bot.place] = true;
    }
  }
  std::vector<Candidate*> waiting;
  for (Candidate& bot : bots) {
    if (bot.able && !bot.place) {
      waiting.push_back(&bot);
    }
  }
  std::ranges::stable_sort(waiting, {}, &Candidate::away);
  auto next = waiting.begin();
  for (uint32_t place = 0; place < most && next != waiting.end(); ++place) {
    if (!taken[place]) {
      (*next++)->place = place;
    }
  }
}

std::optional<Place> LandingNear(const Terrain& terrain, Place near,
                                 float nearest, float level, uint32_t seed) {
  // Turns of the golden angle, which spreads the places evenly.
  constexpr float kGolden = 2.3999632f;
  const float first = kTurn * Noise(seed, 71);
  for (int k = 0;; ++k) {
    const float out =
        std::sqrt(nearest * nearest + kTries * static_cast<float>(k));
    if (out > kFarthestLanding) {
      return std::nullopt;
    }
    const float angle = first + kGolden * static_cast<float>(k);
    const Place at{.x = near.x + out * std::cos(angle),
                   .z = near.z + out * std::sin(angle)};
    if (!CanStand(&terrain, at) || terrain.InTown(at.x, at.z)) {
      continue;
    }
    const float ground = GroundAt(terrain, at);
    if (terrain.LowestFlight(at.x, at.z) > ground + 0.5f ||
        !OpenAbove(terrain, at, level)) {
      continue;
    }
    bool open = true;
    for (int side = 0; open && side < 8; ++side) {
      const float round = kTurn * static_cast<float>(side) / 8.0f;
      open = OpenAbove(terrain,
                       {.x = at.x + kFreeRound * std::cos(round),
                        .z = at.z + kFreeRound * std::sin(round)},
                       level);
    }
    if (open) {
      return at;
    }
  }
}

float Escort::Noise(uint32_t what) const {
  return nanommo::Noise(number_, what);
}

void Escort::Go(Stage stage, Clock::time_point now) {
  stage_ = stage;
  since_ = now;
  marked_ = now;
  detour_until_ = {};
  landing_.reset();
  looked_ = {};
  if (stage == Stage::kGround) {
    hangs_ = false;
    detours_ = 0;
    landings_ = 0;
  }
}

void Escort::Track(const Sight& sight, Clock::time_point now) {
  const bool rode = they_ride_;
  const bool flew = they_fly_;
  if (sight.them) {
    const Position at = *sight.them;
    const float level = sight.terrain.Level(at);
    const float above = level - Top(sight.terrain, at);
    const Place moved = Between(At(them_), At(at));
    const float passed = tracked_ ? Delay(now - *tracked_) : 0.0f;
    if (!seen_ || Length(moved) > 15.0f || passed > 1.0f) {
      velocity_ = {};
    } else if (passed > 0.0f) {
      const float share = Eased(passed, 0.35f);
      velocity_.x += share * (moved.x / passed - velocity_.x);
      velocity_.z += share * (moved.z / passed - velocity_.z);
    }
    if (const float speed = Length(velocity_); speed > kHovers) {
      const float share = Eased(passed, 1.0f);
      heading_.x += share * (velocity_.x / speed - heading_.x);
      heading_.z += share * (velocity_.z / speed - heading_.z);
      moved_at_ = now;
    }
    them_ = at;
    their_level_ = level;
    seen_ = true;
    seen_at_ = now;
    they_ride_ = sight.they_ride;
    they_fly_ = sight.they_ride && above > kFlies;
    they_are_up_ =
        !they_fly_ && level - sight.terrain.Height(At(at).x, At(at).z) > kUp;
  } else if (now - seen_at_ > kUnseen) {
    seen_ = they_ride_ = they_fly_ = they_are_up_ = false;
  }
  tracked_ = now;
  if (they_ride_ != rode) {
    ride_changed_ = now;
  }
  if (they_fly_ != flew) {
    fly_changed_ = now;
  }
}

bool Escort::Wanted(const Sight& sight, Clock::time_point now) const {
  if (!sight.place || !seen_ || now < rests_until_ ||
      Length(Between(At(sight.me), At(them_))) > kLosesThem ||
      std::abs(their_level_ - sight.terrain.Level(sight.me)) > kLosesLevel) {
    return false;
  }
  return they_fly_ || now - fly_changed_ < kJustLanded ||
         (they_are_up_ && now - fly_changed_ < kMostCircling);
}

bool Escort::Held(const Sight& sight, Clock::time_point now) {
  const float level = sight.terrain.Level(sight.me);
  const Place me = At(sight.me);
  if (std::hypot(me.x - mark_.x, me.z - mark_.z, level - mark_level_) >
      kProgress) {
    mark_ = me;
    mark_level_ = level;
    marked_ = now;
    return false;
  }
  if (now - marked_ < kHeld) {
    return false;
  }
  marked_ = now;
  held_at_ = now;
  return true;
}

Escort::Orders Escort::Step(const Sight& sight, Clock::time_point now) {
  Track(sight, now);
  Orders orders;
  switch (stage_) {
    case Stage::kGround:
      Wait(sight, orders, now);
      break;
    case Stage::kTakeOff:
      TakeOff(sight, orders, now);
      break;
    case Stage::kBeside:
      Accompany(sight, orders, now);
      break;
    case Stage::kDown:
      Land(sight, orders, now);
      break;
  }
  return orders;
}

void Escort::Wait(const Sight& sight, Orders& orders, Clock::time_point now) {
  if (sight.wings) {
    // Such as a bot that logged in again.
    Go(Stage::kDown, now);
    return;
  }
  const auto after = [&](Clock::time_point since, float least, float spread,
                         uint32_t what) {
    return Delay(now - since) >= least + spread * Noise(what);
  };
  const bool may_ask = now - asked_ >= kAskAgain;
  if (!sight.riding) {
    if (sight.place && they_ride_ && may_ask &&
        after(ride_changed_, 0.3f, 1.5f, 81) &&
        CanMount(sight.terrain, sight.me)) {
      orders.keys.set_ride(true);
      asked_ = now;
    }
    return;
  }
  const float level = sight.terrain.Level(sight.me);
  const Place me = At(sight.me);
  // On a roof, say, with no way down on foot.
  const bool stranded =
      !they_are_up_ && level - sight.terrain.Height(me.x, me.z) > kUp;
  const std::optional<Room> room =
      sight.terrain.RoomAt(sight.me.storey, sight.me.x, sight.me.z, level);
  if ((stranded || (they_fly_ && Wanted(sight, now))) &&
      after(fly_changed_, 0.2f, 1.3f, 82) && after(asked_, 0.6f, 0.0f, 0) &&
      now >= rests_until_ && room && room->over - level > kOpenSky &&
      !sight.terrain.InTown(me.x, me.z)) {
    Go(Stage::kTakeOff, now);
    pressed_ = {};
    TakeOff(sight, orders, now);
    return;
  }
  if (!stranded && may_ask &&
      (!sight.place || (!they_ride_ && after(ride_changed_, 0.8f, 1.8f, 83)))) {
    orders.keys.set_ride(true);
    asked_ = now;
  }
}

void Escort::TakeOff(const Sight& sight, Orders& orders,
                     Clock::time_point now) {
  if (sight.wings) {
    Go(Stage::kBeside, now);
    Accompany(sight, orders, now);
    return;
  }
  if (!sight.riding || now - since_ > kWingsOpen) {
    rests_until_ = now + kRests / 2;
    Go(Stage::kGround, now);
    return;
  }
  if (now - pressed_ >= kPressAgain) {
    pressed_ = now;
    orders.jumps = true;
  }
  orders.keys.set_jump(true);
  orders.keys.set_rise(1.0f);
}

void Escort::Accompany(const Sight& sight, Orders& orders,
                       Clock::time_point now) {
  if (!sight.wings) {
    Go(Stage::kGround, now);
    return;
  }
  if (!Wanted(sight, now)) {
    Go(Stage::kDown, now);
    Land(sight, orders, now);
    return;
  }
  const uint32_t place = sight.place.value_or(0);
  const Place me = At(sight.me);
  const Place centre = At(them_);
  Place velocity;
  float level = their_level_;
  if (they_fly_ && now - moved_at_ < kStillAfter) {
    const Station station = StationOf(place, SecondsOf(now));
    const float length = std::max(Length(heading_), 0.01f);
    const Place ahead{.x = heading_.x / length, .z = heading_.z / length};
    const Place to{
        .x = centre.x + ahead.x * station.ahead - ahead.z * station.side,
        .z = centre.z + ahead.z * station.ahead + ahead.x * station.side};
    const Place gap = Between(me, to);
    velocity = {.x = velocity_.x + gap.x / kClosing,
                .z = velocity_.z + gap.z / kClosing};
    level += station.over;
  } else {
    const Ring ring = RingOf(place);
    const Place out = Between(centre, me);
    const float away = Length(out);
    const Place outward = away > 0.5f
                              ? Place{.x = out.x / away, .z = out.z / away}
                              : Place{.x = 1.0f, .z = 0.0f};
    const float back =
        std::clamp((ring.radius - away) / kClosing, -sight.speed, sight.speed);
    velocity = {.x = velocity_.x + kCircles * -outward.z + back * outward.x,
                .z = velocity_.z + kCircles * outward.x + back * outward.z};
    level += ring.over + (they_fly_ ? 0.0f : kOverAnIsland);
  }
  const float top = Top(sight.terrain, sight.me);
  level = std::min(std::max(level, top + kOverGround),
                   sight.terrain.shape().flight.ceiling - 2.0f);
  if (now - held_at_ > kForgets) {
    detours_ = 0;
  }
  if (Held(sight, now)) {
    if (++detours_ > kMostDetours) {
      rests_until_ = now + kRests;
      Go(Stage::kDown, now);
      Land(sight, orders, now);
      return;
    }
    detour_until_ = now + kDetour;
  }
  if (now < detour_until_) {
    // Back, to one side and up.
    const float side = detours_ % 2 == 0 ? 1.0f : -1.0f;
    velocity = {.x = -0.5f * velocity.x - side * velocity.z,
                .z = -0.5f * velocity.z + side * velocity.x};
    level = sight.terrain.Level(sight.me) + 3.0f * kLevels;
  }
  Fly(sight, velocity, level, orders.keys);
}

void Escort::Land(const Sight& sight, Orders& orders, Clock::time_point now) {
  if (!sight.wings) {
    Go(Stage::kGround, now);
    return;
  }
  if (they_fly_ && Wanted(sight, now)) {
    Go(Stage::kBeside, now);
    Accompany(sight, orders, now);
    return;
  }
  const Terrain& terrain = sight.terrain;
  const Place me = At(sight.me);
  const float level = terrain.Level(sight.me);
  if (Held(sight, now)) {
    landing_.reset();
    looked_ = {};
    ++landings_;
    detour_until_ = now + kDetour;
  }
  hangs_ =
      landings_ > kMostDetours + 1 || now - since_ > kLongestLanding || hangs_;
  if (!landing_ && now - looked_ >= kLookAgain) {
    looked_ = now;
    const uint32_t place = sight.place.value_or(number_ % kMostFlyers);
    const bool beside = seen_ && !they_are_up_ && landings_ == 0 &&
                        Length(Between(me, At(them_))) < kLosesThem;
    landing_ =
        LandingNear(terrain, beside ? At(them_) : me,
                    (beside ? 4.5f + 1.7f * static_cast<float>(place) : 0.0f) +
                        8.0f * static_cast<float>(landings_),
                    level, number_ + 97 * landings_);
  }
  if (!landing_) {
    // To the middle of the land, from over the sea.
    hangs_ = true;
    Fly(sight, {.x = -me.x, .z = -me.z},
        std::max(level, Top(terrain, sight.me) + kOverGround), orders.keys);
    return;
  }
  const Place way = Between(me, *landing_);
  const float away = Length(way);
  const float top = Top(terrain, sight.me);
  if (away <= kAboveIt && now >= detour_until_) {
    Fly(sight, way, level, orders.keys);
    orders.keys.set_rise(-1.0f);
    return;
  }
  const float glide = GroundAt(terrain, *landing_) + 0.8f * (away - kAboveIt);
  Fly(sight, {.x = way.x / 0.8f, .z = way.z / 0.8f},
      std::max(std::min(level, glide), top + kOverGround), orders.keys);
  if (now < detour_until_) {
    orders.keys.set_rise(1.0f);
  }
}

}  // namespace nanommo
