#include "tools/bot/outing.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numbers>
#include <optional>
#include <utility>
#include <vector>

#include "common/terrain/ground.h"
#include "tools/bot/crowd.h"
#include "tools/bot/wander.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// Meters from the middle of a building within which its front ends.
constexpr float kDeepest = 7.0f;
constexpr float kStep = 0.25f;
constexpr float kRoom = 0.7f;

constexpr int kViolinist = 3;

// Meters. Grounds by the shore of the lake, in the old wood, and around the
// town of a land without either.
constexpr float kShore = 4.0f;
constexpr float kInland = 18.0f;
constexpr float kDeepInTheWood = 0.6f;
constexpr float kOutside = 60.0f;

// Meters between members side by side, and from the middle of a street.
constexpr float kAbreast = 1.1f;
constexpr float kAside = 0.8f;

constexpr uint32_t kMostLevelsAbove = 3;

Place Plus(Place a, Place b, float times) {
  return {.x = a.x + times * b.x, .z = a.z + times * b.z};
}

Sights::View ViewOf(const world::Building& building, bool round,
                    const Terrain& terrain) {
  const float facing = building.facing() * kTurn / 360.0f;
  const Place front{.x = std::sin(facing), .z = -std::cos(facing)};
  const Place at{.x = building.x(), .z = building.z()};
  const WorldGround ground(terrain);
  float out = 1.0f;
  while (out < kDeepest && !CanStand(&ground, Plus(at, front, out))) {
    out += kStep;
  }
  return {.at = at, .front = round ? Place{} : front, .out = out + kRoom};
}

std::vector<Outing::Stop> Strides(const std::vector<Place>& street,
                                  bool backward, float aside) {
  std::vector<Outing::Stop> stops;
  for (std::size_t i = 0; i < street.size(); ++i) {
    const std::size_t here = backward ? street.size() - 1 - i : i;
    const Place from = street[here > 0 ? here - 1 : 0];
    const Place to = street[std::min(here + 1, street.size() - 1)];
    const float length =
        std::max(std::hypot(to.x - from.x, to.z - from.z), 0.01f);
    const Place across{.x = -(to.z - from.z) / length,
                       .z = (to.x - from.x) / length};
    stops.push_back({.at = Plus(street[here], across, aside), .walks = i > 0});
  }
  return stops;
}

}  // namespace

Sights SightsOf(const world::Land& land, const Terrain& terrain) {
  Sights sights;
  for (const world::Building& building : land.town().buildings()) {
    if (building.has_stall() ||
        (building.has_house() && building.house().shopfront())) {
      sights.shops.push_back(ViewOf(building, false, terrain));
    } else if (building.has_fountain()) {
      sights.shows.push_back(ViewOf(building, true, terrain));
    } else if (building.has_automaton() && building.automaton().lift() == 0) {
      const int times =
          building.automaton().name() == "violinist" ? kViolinist : 1;
      sights.shows.insert(sights.shows.end(), times,
                          ViewOf(building, false, terrain));
    }
  }
  for (const world::Lane& lane : land.town().paving().lanes()) {
    std::vector<Place>& street = sights.streets.emplace_back();
    for (const auto& corner : lane.route()) {
      street.push_back({.x = corner.x(), .z = corner.z()});
    }
  }
  const Lake& lake = terrain.shape().lake;
  const OldWood& wood = terrain.shape().old_wood;
  const LocalPlace water = LakeMiddle(terrain.seed(), lake);
  if (lake.across > 0.0f) {
    sights.grounds.push_back({.middle = terrain.InWorld(water),
                              .inner = lake.across / 2.0f + kShore,
                              .outer = lake.across / 2.0f + kInland});
  }
  if (wood.across > 0.0f) {
    // Across the land from the lake.
    const float angle = std::atan2(water.z, water.x) + kTurn / 2.0f;
    sights.grounds.push_back(
        {.middle = terrain.InWorld({.x = wood.out * std::cos(angle),
                                    .z = wood.out * std::sin(angle)}),
         .outer = kDeepInTheWood * wood.across / 2.0f});
  }
  if (sights.grounds.empty()) {
    sights.grounds.push_back({.middle = terrain.middle(), .outer = kOutside});
  }
  return sights;
}

Outing PlanOuting(const Sights& sights, const Terrain& terrain, uint32_t number,
                  uint32_t turn) {
  const CrowdSpot spot = CrowdSpotOf(number);
  uint32_t member = 0;
  while (member < number && member < spot.size - 1 &&
         CrowdSpotOf(number - member - 1).group == spot.group) {
    ++member;
  }
  const uint32_t moment = 9000 + 16 * turn;
  const auto roll = [&](uint32_t i) { return Noise(spot.group, moment + i); };
  const auto own = [&](uint32_t i) { return Noise(number, moment + i); };
  const float abreast = kAbreast * (static_cast<float>(member) -
                                    static_cast<float>(spot.size - 1) / 2.0f);
  Outing outing;
  const float what = roll(0);
  if (what < 0.22f && !sights.shows.empty()) {
    outing.kind = Outing::Kind::kShow;
    const auto at = static_cast<std::size_t>(
        roll(1) * static_cast<float>(sights.shows.size()));
    const Sights::View& show = sights.shows[at];
    const bool round = show.front.x == 0.0f && show.front.z == 0.0f;
    const float out = show.out + 0.4f + 1.6f * roll(2) + 0.4f * own(3);
    const float angle = std::atan2(show.front.z, show.front.x) +
                        (round ? kTurn : 2.4f) * (roll(3) - 0.5f) +
                        abreast / out;
    outing.stops.push_back(
        {.at = Plus(show.at, {.x = std::cos(angle), .z = std::sin(angle)}, out),
         .face = show.at,
         .rest = 60.0f});
  } else if (what < 0.42f && !sights.shops.empty()) {
    outing.kind = Outing::Kind::kShop;
    for (uint32_t i = 0; i < 3; ++i) {
      const auto at = static_cast<std::size_t>(
          roll(4 + i) * static_cast<float>(sights.shops.size()));
      const Sights::View& shop = sights.shops[at];
      const Place across{.x = -shop.front.z, .z = shop.front.x};
      const Place middle = Plus(shop.at, shop.front, shop.out + 0.7f * own(4));
      outing.stops.push_back({.at = Plus(middle, across, abreast),
                              .face = Plus(shop.at, across, abreast),
                              .rest = 9.0f + 14.0f * own(5 + i)});
    }
  } else if (what < 0.6f && !sights.streets.empty()) {
    outing.kind = Outing::Kind::kWalk;
    for (uint32_t i = 0; i < 2; ++i) {
      const auto at = static_cast<std::size_t>(
          roll(8 + i) * static_cast<float>(sights.streets.size()));
      const std::vector<Outing::Stop> along =
          Strides(sights.streets[at], roll(10 + i) < 0.5f,
                  spot.size == 1 ? kAside * (own(12) - 0.5f) : 0.6f * abreast);
      outing.stops.insert(outing.stops.end(), along.begin(), along.end());
    }
  } else {
    const auto at = static_cast<std::size_t>(
        roll(1) * static_cast<float>(sights.grounds.size()));
    const Sights::Ground& ground = sights.grounds[at];
    for (uint32_t i = 0; i < 4; ++i) {
      const float share = roll(4 + i);
      const float out = std::sqrt(std::lerp(
          ground.inner * ground.inner, ground.outer * ground.outer, share));
      const float angle = kTurn * roll(8 + i);
      const Place spot = Plus(
          ground.middle, {.x = std::cos(angle), .z = std::sin(angle)}, out);
      outing.stops.push_back({.at = {.x = spot.x + 5.0f * (own(1) - 0.5f),
                                     .z = spot.z + 5.0f * (own(2) - 0.5f)},
                              .rest = 6.0f * own(3)});
    }
  }
  const WorldGround ground(terrain);
  std::erase_if(outing.stops, [&](const Outing::Stop& stop) {
    return !CanStand(&ground, stop.at) ||
           (outing.kind == Outing::Kind::kHunt &&
            terrain.InTown(stop.at.x, stop.at.z));
  });
  return outing;
}

int LandOfTurn(int land, uint32_t number, uint32_t turn) {
  std::vector<int> lands = LandsNextTo(land);
  lands.push_back(land);
  const float roll = Noise(CrowdSpotOf(number).group, 7000 + turn);
  return lands[static_cast<std::size_t>(roll *
                                        static_cast<float>(lands.size()))];
}

uint32_t Prey(const MonsterTable& table,
              const std::map<uint32_t, protocol::Monster>& monsters, Place at,
              float reach, uint32_t level, uint32_t number) {
  const auto peaceful = [&table](const protocol::Monster& monster) {
    const auto kind = table.kinds.find(monster.kind());
    return kind != table.kinds.end() && kind->second.peaceful();
  };
  std::vector<std::pair<float, uint32_t>> close;
  for (const auto& [id, monster] : monsters) {
    const float away =
        std::hypot(monster.drawn_x() - at.x, monster.drawn_z() - at.z);
    if (monster.motion() != protocol::MOTION_DEAD && monster.phase() == 0 &&
        monster.level() <= level + kMostLevelsAbove && away <= reach &&
        !peaceful(monster)) {
      close.emplace_back(away, id);
    }
  }
  if (close.empty()) {
    return 0;
  }
  const std::size_t most = std::min<std::size_t>(close.size(), 3);
  std::ranges::partial_sort(close, close.begin() + static_cast<int>(most));
  return close[number % most].second;
}

}  // namespace nanommo
