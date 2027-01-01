#include "server/world/air.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <utility>

#include "common/terrain/storeys.h"
#include "server/world/slide.h"

namespace nanommo {

namespace {

// Seconds. 0.16 m for a horse at a run.
constexpr float kSlice = 0.025f;

// Shorter times are rounding errors. Seconds.
constexpr float kInstant = 1e-4f;

// Meters above a top within which the soles are on it, for the rounding.
constexpr float kOnTop = 0.002f;

// A body on top follows a surface that drops by this much in a slice. Meters.
constexpr float kFollows = 0.12f;

// m/s, off a solid whose edge the middle of the body is past.
constexpr float kSlip = 1.6f;

// m/s, off a top that doesn't carry.
constexpr float kSlides = 5.0f;

// A taller solid is in the way of a body that gets less far than this share of
// a slice's way.
constexpr float kHeldUp = 0.2f;

// m/s of a fall that the surface of deep water takes off. The rest dives, and
// slows down by the other one, in m/s2.
constexpr float kBreaks = 12.0f;
constexpr float kSlows = 7.0f;

// 1/s. The speed toward a level that wings keep to, by the meters to it.
constexpr float kPull = 4.0f;

// m/s, down, of a landing on wings.
constexpr float kTouchdown = 1.0f;

// Meters that a body on wings keeps above a top it doesn't land on.
constexpr float kSkims = 0.02f;

// Wings that are more tired don't open, or a held key would hop along.
constexpr float kTooTired = 0.9f;

struct Velocity {
  float x = 0.0f;
  float z = 0.0f;
};

// Meters climbed, with the climb updated.
float Climb(float& climb, const Flight& flight, float seconds) {
  float climbed = 0.0f;
  if (climb > 0.0f) {
    const float top = climb / flight.rising;
    const float up = std::min(seconds, top);
    climbed += climb * up - flight.rising * up * up / 2.0f;
    climb = seconds < top ? climb - flight.rising * up : 0.0f;
    seconds -= up;
  }
  const float faster =
      std::clamp((climb + flight.fastest_fall) / flight.falling, 0.0f, seconds);
  climbed += climb * faster - flight.falling * faster * faster / 2.0f;
  climb -= flight.falling * faster;
  return climbed + climb * (seconds - faster);
}

// Meters along x and z, with the drift updated.
Velocity Steer(Air& air, const Flight& flight, float seconds) {
  const float dx = flight.wish_x - air.drift_x;
  const float dz = flight.wish_z - air.drift_z;
  const float change = std::sqrt(dx * dx + dz * dz);
  const float most = flight.steering * seconds;
  if (change <= 0.0f || most <= 0.0f) {
    return {air.drift_x * seconds, air.drift_z * seconds};
  }
  const float turning = std::min(change / flight.steering, seconds);
  const float share = std::min(most / change, 1.0f);
  const Velocity across{(air.drift_x + dx * share / 2.0f) * turning +
                            flight.wish_x * (seconds - turning),
                        (air.drift_z + dz * share / 2.0f) * turning +
                            flight.wish_z * (seconds - turning)};
  air.drift_x += dx * share;
  air.drift_z += dz * share;
  return across;
}

// Meters sunk, as a negative number, with the climb updated.
float Sink(float& climb, float seconds) {
  const float slowing = std::min(seconds, -climb / kSlows);
  const float sunk = climb * slowing + kSlows * slowing * slowing / 2.0f;
  climb = slowing < seconds ? 0.0f : climb + kSlows * slowing;
  return sunk;
}

// Wet wings don't open. False in the air.
bool Soaked(const WorldGround& ground, Position at, const Pace& pace) {
  const Terrain& tile = ground.At(at);
  return pace.wings.ahead > 0.0f && tile.Depth(at) > tile.shape().flight.wades;
}

bool OnTop(const Room& room, const Air& air, float level) {
  return air.climb <= 0.0f && level <= room.under + kOnTop;
}

// Share of a slice's way that the speed up or down leaves time for, where the
// lowest or the highest level is `gap` meters past the body at the end of it,
// and comes nearer by `nears` on the way.
//
//   next  ----------.
//            gap    |  up to kPull seconds of speed behind, the full way
//   level ----------'  up to twice that, less and less
float Lag(float nears, float gap, float speed, float slice) {
  const float behind = speed / kPull;
  if (!(nears > 0.0f) || gap <= behind) {
    return 1.0f;
  }
  return std::min(speed * slice / nears, 1.0f) *
         std::clamp(2.0f - gap / behind, 0.0f, 1.0f);
}

// Lag() on the way up to a town, or down along a ceiling to a land without one.
float LagOn(const WorldGround& ground, Position at, Velocity across,
            const Room& room, float level, float slice) {
  const Terrain& tile = ground.At(at);
  const FlightRules& rules = tile.shape().flight;
  const auto [x, z] = PlaceOf(at);
  const Place to{.x = x + across.x, .z = z + across.z};
  const float lowest = ground.At(to.x, to.z).LowestFlight(to.x, to.z);
  const float ceiling = ground.CeilingAt(to.x, to.z);
  // Over a tree under the ceiling, it can go on.
  const float highest = std::max(ceiling, room.under + rules.clearance);
  return std::min(
      Lag(lowest - tile.LowestFlight(x, z), lowest - level, rules.lift, slice),
      Lag(ground.CeilingAt(x, z) - ceiling, level - highest, rules.settle,
          slice));
}

// Moves the level on wings by a slice. True on a landing.
bool Soar(const WorldGround& ground, Position at, const Room& room, Air& air,
          const Flight& flight, float slice, float& level) {
  const Terrain& tile = ground.At(at);
  const FlightRules& rules = tile.shape().flight;
  const auto [x, z] = PlaceOf(at);
  const float ceiling = ground.CeilingAt(x, z);
  // On water too.
  const bool closed = ceiling < room.rest + rules.clearance;
  const bool lands =
      room.carries &&
      (closed || (flight.lands && (room.storey != 0 || room.under > room.rest ||
                                   !tile.Swims({.x = at.x, .z = at.z}))));
  const float lowest = std::max(tile.LowestFlight(x, z),
                                room.under + (lands ? 0.0f : rules.clearance));
  float wish = flight.wish_climb;
  if (wish > 0.0f) {
    wish *= std::clamp((ceiling - level) / rules.thins, 0.0f, 1.0f);
  }
  wish = std::min(wish, std::max(kPull * (ceiling - level), -rules.settle));
  wish = std::max(wish, std::min(kPull * (lowest - level), rules.lift) -
                            (lands ? kTouchdown : 0.0f));
  const float most = flight.lifting * slice;
  const float before = air.climb;
  air.climb += std::clamp(wish - air.climb, -most, most);
  level += (before + air.climb) / 2.0f * slice;
  if (level >= room.over) {
    level = room.over;
    air.climb = std::min(air.climb, 0.0f);
  }
  if (lands) {
    level = std::max(level, room.under);
    return level <= room.under;
  }
  if (level < room.under + kSkims) {
    level = std::min(room.under + kSkims, room.over);
    air.climb = std::max(air.climb, 0.0f);
  }
  return false;
}

std::optional<Position> OpenAt(const WorldGround& ground, Position at, float x,
                               float z) {
  Position to = ground.Inside(at.x + x, at.z + z);
  to.storey = at.storey;
  return ground.At(to).Placed(to);
}

// `at`, or open ground within 8 m of it, by squares that grow by half a meter.
// Gaps between two walls are passed over, and ground over `level` is the second
// choice.
std::optional<Position> OpenBy(const WorldGround& ground, Position at,
                               float level) {
  constexpr int kSquares = 16;
  constexpr float kApart = 0.5f;
  constexpr float kRoom = 1.0f;
  if (const auto open = OpenAt(ground, at, 0.0f, 0.0f)) {
    return open;
  }
  std::optional<Position> higher;
  for (int reach = 1; reach <= kSquares; ++reach) {
    for (int k = -reach; k <= reach; ++k) {
      for (int j = -reach; j <= reach;
           j += std::abs(k) == reach ? 1 : 2 * reach) {
        const float x = kApart * static_cast<float>(k);
        const float z = kApart * static_cast<float>(j);
        const auto open = OpenAt(ground, at, x, z);
        if (open && OpenAt(ground, at, x + kRoom, z) &&
            OpenAt(ground, at, x - kRoom, z) &&
            OpenAt(ground, at, x, z + kRoom) &&
            OpenAt(ground, at, x, z - kRoom)) {
          if (ground.At(*open).Level(*open) <= level + Storeys::kStep) {
            return open;
          }
          higher = higher ? higher : open;
        }
      }
    }
  }
  return higher;
}

// Onto the nearest open ground. Returns the seconds that are left, 0.
float Put(const WorldGround& ground, Position& at, Air& air) {
  const float level = ground.At(at).Level(at);
  at.height = {};
  at = OpenBy(ground, at, level).value_or(at);
  air = {.tired = air.tired, .presses = air.presses, .dash = air.dash};
  return 0.0f;
}

}  // namespace

bool InTheAir(const WorldGround& ground, Position at, const Air& air) {
  if (!Aloft(at, air) || air.wings) {
    return air.wings;
  }
  const Terrain& tile = ground.At(at);
  const float level = tile.Level(at);
  const std::optional<Room> room = tile.RoomAt(at.storey, at.x, at.z, level);
  return !room || !room->carries || !OnTop(*room, air, level);
}

bool StepsOff(const WorldGround& ground, Position at, float along_x,
              float along_z) {
  const Terrain& tile = ground.At(at);
  if (!tile.OnSkyIsland(at)) {
    return false;
  }
  const Position to = ground.Inside(at.x + along_x, at.z + along_z);
  const float level = tile.Level(at);
  const std::optional<Room> room =
      ground.At(to).RoomAt(at.storey, to.x, to.z, level);
  return room && room->under < level - Storeys::kStep;
}

float Fly(const WorldGround& ground, Position& at, Air& air,
          const Flight& flight, float seconds, const Built* built) {
  const int slices =
      std::max(static_cast<int>(std::ceil(seconds / kSlice - 0.01f)), 1);
  const float slice = seconds / static_cast<float>(slices);
  for (int k = 0; k < slices; ++k) {
    float level = ground.At(at).Level(at);
    const auto room_at = [&ground, built, level](
                             int storey, Coordinate x,
                             Coordinate z) -> std::optional<Room> {
      if (built != nullptr && Blocks(*built, x.metres(), z.metres())) {
        return std::nullopt;
      }
      return ground.At(x.metres(), z.metres()).RoomAt(storey, x, z, level);
    };
    std::optional<Room> room = room_at(at.storey, at.x, at.z);
    if (!room) {
      // Put there by something else, such as a skill.
      return Put(ground, at, air);
    }
    const bool on_top = !air.wings && OnTop(*room, air, level);
    const bool slides = on_top && !room->carries;
    bool sent_off = false;
    Velocity across;
    if (slides) {
      // Keeps the way that a top sent it, which leads off a row of them too. A
      // runner's way would lead over all of them.
      const float speed = std::hypot(air.drift_x, air.drift_z);
      if (std::abs(speed - kSlides) > 0.01f) {
        air.drift_x = kSlides * room->off_x;
        air.drift_z = kSlides * room->off_z;
        sent_off = true;
      }
      across = {air.drift_x * slice, air.drift_z * slice};
    } else if (on_top) {
      air.drift_x = flight.wish_x;
      air.drift_z = flight.wish_z;
      if (air.drift_x * room->off_x + air.drift_z * room->off_z >= 0.0f) {
        air.drift_x += kSlip * room->off_x;
        air.drift_z += kSlip * room->off_z;
      }
      across = {air.drift_x * slice, air.drift_z * slice};
    } else {
      across = Steer(air, flight, slice);
      air.late = std::max(air.late - slice, 0.0f);
      if (air.wings) {
        const float share = LagOn(ground, at, across, *room, level, slice);
        across = {across.x * share, across.z * share};
      }
    }
    const Position before = at;
    const Position to = ground.Inside(at.x + across.x, at.z + across.z);
    Slide(
        at, to.x, to.z,
        [&room_at](Position from, Coordinate x,
                   Coordinate z) -> std::optional<int> {
          const std::optional<Room> there = room_at(from.storey, x, z);
          return there ? std::optional<int>(there->storey) : std::nullopt;
        },
        [&at](Coordinate x, Coordinate z, int storey) {
          at.x = x;
          at.z = z;
          at.storey = storey;
        });
    if (slides && std::hypot(at.x - before.x, at.z - before.z) <
                      kHeldUp * std::hypot(across.x, across.z)) {
      if (sent_off) {
        return Put(ground, at, air);
      }
      air.drift_x = air.drift_z = 0.0f;
    }
    room = room_at(at.storey, at.x, at.z).value_or(*room);
    bool carried = false;
    if (on_top) {
      carried = room->under >= level - kFollows;
      if (carried) {
        level = room->under;
      } else if (!slides) {
        air.late = flight.late;
      }
    } else if (air.wings) {
      carried = Soar(ground, at, *room, air, flight, slice, level);
      air.wings = !carried;
    } else {
      level = std::min(level + Climb(air.climb, flight, slice), room->over);
      if (level >= room->over) {
        air.climb = std::min(air.climb, 0.0f);
      }
      carried = air.climb <= 0.0f && level <= room->under;
      level = std::max(level, room->under);
    }
    if (carried) {
      const float fell = std::exchange(air.climb, 0.0f);
      air.late = 0.0f;
      if (room->under <= room->rest) {
        at.height = {};
        air.drift_x = air.drift_z = 0.0f;
        if (ground.At(at).Swims(at)) {
          air.climb = std::min(fell + kBreaks, 0.0f);
        }
        return seconds - slice * static_cast<float>(k + 1);
      }
    }
    at.height = level - room->rest;
  }
  return 0.0f;
}

bool Tire(const WorldGround& ground, Position at, Air& air, const Wings& wings,
          float seconds) {
  if (air.wings) {
    const bool fit = air.tired < 1.0f;
    if (wings.lasts > 0.0f) {
      air.tired = std::min(air.tired + seconds / wings.lasts, 1.0f);
    }
    return fit && air.tired >= 1.0f;
  }
  const float rest = ground.At(at).shape().flight.rest;
  air.tired = rest > 0.0f ? std::max(air.tired - seconds / rest, 0.0f) : 0.0f;
  return false;
}

bool Backs(const WorldGround& ground, Position at, const Air& air,
           const Keys& keys, const Pace& pace) {
  return keys.back && pace.back > 0.0f && air.dash.left <= 0.0f &&
         !ground.At(at).Swims(at);
}

void Move(const WorldGround& ground, Position& at, Air& air, const Keys& keys,
          float seconds, const Built* built, const Pace& pace) {
  const Terrain& tile = ground.At(at);
  const JumpRules& rules = tile.shape().jump;
  if (keys.jumps != air.presses) {
    air.presses = keys.jumps;
    air.early = rules.early + kInstant;
  }
  if (!keys.may_jump || rules.height <= 0.0f || tile.Swims(at)) {
    air.early = 0.0f;
  }
  StartDash(ground, at, air.dash, keys.dashes, keys.dash_yaw, keys.may_dash,
            pace);
  // A walk at another speed.
  const bool backs = Backs(ground, at, air, keys, pace);
  const bool run = keys.run && !backs;
  Pace paced = pace;
  if (backs) {
    paced.walk = pace.back;
  }
  const float length = std::max(std::hypot(keys.x, keys.z), 1.0f);
  const float x = keys.x / length;
  const float z = keys.z / length;
  // The top of a jump with the key held hands over to wings.
  //
  //   climb  > 0 | <= 0, key held ----> wings ----> landing, or without a mount
  //        jump  | fall <------------------------------------'
  const FlightRules& air_rules = tile.shape().flight;
  const bool winged = pace.wings.ahead > 0.0f && keys.may_jump;
  const bool opens = winged && air.tired <= kTooTired &&
                     ground.CeilingAt(at.x.metres(), at.z.metres()) > 0.0f;
  air.wings = air.wings && winged && Aloft(at, air);
  float left = seconds;
  while (left > kInstant) {
    if (air.early > 0.0f && !Soaked(ground, at, pace)) {
      if (air.late > kInstant || !InTheAir(ground, at, air)) {
        const float speed = SpeedAt(ground, at, run, paced);
        air = {
            .climb = std::sqrt(2.0f * rules.rising * rules.height * pace.leap),
            .drift_x = x * speed,
            .drift_z = z * speed,
            .held = true,
            .tired = air.tired,
            .presses = air.presses,
            .dash = air.dash};
      }
    }
    const bool dives = air.climb < 0.0f && ground.At(at).Swims(at);
    if (!dives && !Aloft(at, air)) {
      const float speed = SpeedAt(ground, at, run, paced);
      if (StepsOff(ground, at, x * speed * left, z * speed * left)) {
        // Fly() walks to the edge and past it.
        at.height = Coordinate::FromMillimetres(1);
      }
    }
    if (dives || !Aloft(at, air)) {
      WalkAlong(ground, at, keys.x, keys.z, run, left, built, paced, keys.rise);
      if (dives) {
        const float before = at.height.metres();
        at.height += Sink(air.climb, left);
        at = ground.At(at).Clamped(at);
        if (at.height.metres() >= before) {
          // On the bed, or out of the deep water.
          air.climb = 0.0f;
        }
      }
      RoundOff(ground, at, built);
      break;
    }
    air.held = air.held && keys.jump;
    const bool steers = x != 0.0f || z != 0.0f;
    if (opens && !air.wings && keys.jump && air.climb <= 0.0f &&
        InTheAir(ground, at, air)) {
      air.wings = true;
    }
    if (air.wings) {
      const Wings& wings = pace.wings;
      const float speed =
          wings.ahead * (keys.run ? 1.0f : pace.walk / pace.run);
      const float rise = air.tired < 1.0f ? keys.rise : -1.0f;
      air.early = air.late = 0.0f;
      left = Fly(ground, at, air,
                 {.wish_x = x * speed,
                  .wish_z = z * speed,
                  .steering = steers ? air_rules.steering : air_rules.coasting,
                  .wish_climb = rise * (rise > 0.0f ? wings.climb : wings.sink),
                  .lifting = air_rules.lifting,
                  .lands = rise < 0.0f},
                 left, built);
      if (left > 0.0f) {
        RoundOff(ground, at, built);
      }
      continue;
    }
    const float speed = run ? paced.run : paced.walk;
    left = Fly(ground, at, air,
               {.wish_x = x * speed,
                .wish_z = z * speed,
                .steering = steers ? rules.steering : rules.coasting,
                .rising = rules.rising * (air.held ? 1.0f : rules.let_go),
                .falling = rules.falling,
                .fastest_fall = rules.fastest_fall,
                .late = rules.late},
               left, built);
    if (left > 0.0f) {
      RoundOff(ground, at, built);
    }
  }
  air.early = std::max(air.early - seconds, 0.0f);
  if (air.dash.left > 0.0f) {
    DashAlong(ground, at, air, seconds, built, pace);
    RoundOff(ground, at, built);
  }
}

}  // namespace nanommo
