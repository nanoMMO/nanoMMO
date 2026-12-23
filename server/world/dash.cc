#include "server/world/dash.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <utility>

#include "server/world/air.h"
#include "server/world/slide.h"

namespace nanommo {

namespace {

// Meters, below the thickness of a rail for a body with a radius of 0.4 m.
constexpr float kStep = 0.2f;

// Shorter times are rounding errors. Seconds.
constexpr float kInstant = 1e-4f;

// See Fly(). Meters.
constexpr float kOnTop = 0.002f;
constexpr float kFollows = 0.12f;

float Down(float left, float seconds) {
  return left - seconds > kInstant ? left - seconds : 0.0f;
}

// At the level of the soles, or along a top that they're on.
void Across(const Terrain& terrain, Position& at, const Air& air,
            Coordinate to_x, Coordinate to_z, const Built* built) {
  float level = terrain.Level(at);
  const auto room_at = [&terrain, built, level](
                           int storey, Coordinate x,
                           Coordinate z) -> std::optional<Room> {
    if (built != nullptr && Blocks(*built, x.metres(), z.metres())) {
      return std::nullopt;
    }
    return terrain.RoomAt(storey, x, z, level);
  };
  const std::optional<Room> from = room_at(at.storey, at.x, at.z);
  if (!from) {
    return;
  }
  Slide(
      at, to_x, to_z,
      [&room_at](Position start, Coordinate x,
                 Coordinate z) -> std::optional<int> {
        const std::optional<Room> there = room_at(start.storey, x, z);
        return there ? std::optional<int>(there->storey) : std::nullopt;
      },
      [&at](Coordinate x, Coordinate z, int storey) {
        at.x = x;
        at.z = z;
        at.storey = storey;
      });
  const Room to = room_at(at.storey, at.x, at.z).value_or(*from);
  const bool follows = air.climb <= 0.0f && level <= from->under + kOnTop &&
                       to.under >= level - kFollows;
  level = follows ? to.under : std::max(level, to.under);
  at.height = std::max(level - to.rest, 0.0f);
}

}  // namespace

bool CanDash(const Terrain& terrain, Position at, const Dash& dash,
             const Pace& pace) {
  return terrain.shape().dash.distance * pace.dash > 0.0f &&
         dash.cooldown <= 0.0f && !terrain.Swims(at);
}

void StartDash(const Terrain& terrain, Position at, Dash& dash,
               uint32_t presses, float yaw, bool may, const Pace& pace) {
  if (std::exchange(dash.presses, presses) == presses || !may ||
      !CanDash(terrain, at, dash, pace)) {
    return;
  }
  const DashRules& rules = terrain.shape().dash;
  dash = {.left = rules.lasts,
          .cooldown = rules.cooldown,
          .yaw = yaw,
          .presses = presses,
          .count = dash.count + 1};
}

void DashAlong(const Terrain& terrain, Position& at, Air& air, float seconds,
               const Built* built, const Pace& pace) {
  Dash& dash = air.dash;
  const DashRules& rules = terrain.shape().dash;
  if (dash.left <= 0.0f || rules.lasts <= 0.0f) {
    dash.left = 0.0f;
    return;
  }
  const float before = dash.left / rules.lasts;
  dash.left = Down(dash.left, seconds);
  const float after = dash.left / rules.lasts;
  // The integral of a speed that is proportional to the time left.
  float way = rules.distance * pace.dash * (before * before - after * after);
  const float along_x = std::sin(dash.yaw);
  const float along_z = std::cos(dash.yaw);
  while (way > 0.0f && !terrain.Swims(at)) {
    float step = std::min(way, kStep);
    way -= step;
    if (!Aloft(at, air) &&
        StepsOff(terrain, at, along_x * step, along_z * step)) {
      at.height = Coordinate::FromMillimetres(1);
    }
    const bool aloft = Aloft(at, air);
    if (!aloft) {
      step *= SpeedAt(terrain, at, true, pace) / pace.run;
    }
    const Coordinate to_x = InsideEdge(terrain, at.x + along_x * step);
    const Coordinate to_z = InsideEdge(terrain, at.z + along_z * step);
    if (aloft) {
      Across(terrain, at, air, to_x, to_z, built);
    } else {
      Walk(terrain, at, to_x, to_z, built);
    }
  }
  if (terrain.Swims(at)) {
    dash.left = 0.0f;
  }
}

void CoolDown(Dash& dash, float seconds) {
  dash.cooldown = Down(dash.cooldown, seconds);
}

}  // namespace nanommo
