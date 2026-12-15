#include "server/world/weather.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "common/content/world.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

// Out in the open, mist settles in the night and lifts in the morning: it
// only comes in a slot that starts between these two times of day. In a biome
// whose day doesn't turn, such as the Crypt's, its mist comes whenever it
// likes.
constexpr float kMistFrom = 0.1f;
constexpr float kMistTo = 0.35f;

// The same numbers from the same seed, wherever they're worked out.
uint64_t Mixed(uint64_t z) {
  z += 0x9E3779B97F4A7C15ull;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
  return z ^ (z >> 31);
}

// From 0 to 1, the nth number from the seed.
float Fraction(uint64_t seed, int n) {
  return static_cast<float>(Mixed(seed + static_cast<uint64_t>(n)) >> 40) /
         static_cast<float>(1ull << 24);
}

// The weathers of the biome have the server's numbers.
static_assert(static_cast<int>(world::WEATHER_FIRE) ==
              static_cast<int>(protocol::WEATHER_FIRE));
static_assert(static_cast<int>(world::WEATHER_ASH) ==
              static_cast<int>(protocol::WEATHER_ASH));
static_assert(static_cast<int>(world::WEATHER_MIST) ==
              static_cast<int>(protocol::WEATHER_MIST));
static_assert(static_cast<int>(world::WEATHER_STORM) ==
              static_cast<int>(protocol::WEATHER_STORM));
static_assert(static_cast<int>(world::WEATHER_RAIN) ==
              static_cast<int>(protocol::WEATHER_RAIN));
static_assert(static_cast<int>(world::WEATHER_CLOUDY) ==
              static_cast<int>(protocol::WEATHER_CLOUDY));

// A weather from the biome's odds, out of the sum of their weights.
protocol::Weather PickFor(int land, float roll) {
  const auto& odds = BiomeOf(land).weather();
  int total = 0;
  for (const world::Odds& o : odds) {
    total += static_cast<int>(o.weight());
  }
  float left = roll * static_cast<float>(total);
  for (const world::Odds& o : odds) {
    left -= static_cast<float>(o.weight());
    if (left < 0.0f) {
      return static_cast<protocol::Weather>(o.weather());
    }
  }
  return odds.empty()
             ? protocol::WEATHER_CLEAR
             : static_cast<protocol::Weather>(odds.rbegin()->weather());
}

float DayAt(int64_t unix_ms) {
  const int64_t into = ((unix_ms % kDayMs) + kDayMs) % kDayMs;
  return static_cast<float>(into) / static_cast<float>(kDayMs);
}

}  // namespace

protocol::Sky SkyAt(int land, int64_t unix_ms, const SkyOverride& fixed) {
  protocol::Sky sky;
  sky.set_day(fixed.day.value_or(DayAt(unix_ms)));
  const int64_t slot =
      unix_ms >= 0 ? unix_ms / kSlotMs : (unix_ms - kSlotMs + 1) / kSlotMs;
  const int64_t start = slot * kSlotMs;
  const uint64_t seed =
      Mixed(static_cast<uint64_t>(slot) * 7919u +
            Lands()[static_cast<std::size_t>(land) % Lands().size()].seed);
  protocol::Weather weather = PickFor(land, Fraction(seed, 0));
  if (weather == protocol::WEATHER_MIST && BiomeOf(land).has_night()) {
    const float day = DayAt(start);
    if (day < kMistFrom || day > kMistTo) {
      weather = protocol::WEATHER_CLOUDY;
    }
  }
  const int64_t lasts =
      kShortestSpellMs +
      static_cast<int64_t>(Fraction(seed, 1) *
                           static_cast<float>(kSlotMs - kShortestSpellMs));
  const float peak = 0.55f + 0.45f * Fraction(seed, 2);
  const int64_t into = unix_ms - start;
  // Up from nothing as it comes, down to nothing as it goes.
  const float ramp =
      std::clamp(static_cast<float>(std::min(into, lasts - into)) /
                     static_cast<float>(kRampMs),
                 0.0f, 1.0f);
  if (fixed.weather) {
    sky.set_weather(*fixed.weather);
    sky.set_strength(sky.weather() == protocol::WEATHER_CLEAR ? 0.0f
                                                              : fixed.strength);
  } else if (into < lasts && weather != protocol::WEATHER_CLEAR) {
    sky.set_weather(weather);
    sky.set_strength(peak * ramp);
  }
  // A wind of its own each slot, which a storm whips up.
  const float turn = 6.2831853f * Fraction(seed, 3);
  const float storm = sky.weather() == protocol::WEATHER_STORM ||
                              sky.weather() == protocol::WEATHER_FIRE
                          ? sky.strength()
                          : 0.0f;
  const float speed = 1.0f + 2.0f * Fraction(seed, 4) + 4.0f * storm;
  sky.set_wind_x(fixed.wind ? fixed.wind->x() : speed * std::cos(turn));
  sky.set_wind_z(fixed.wind ? fixed.wind->z() : speed * std::sin(turn));
  return sky;
}

void Pin(SkyOverride& sky, const protocol::SetTime& time) {
  sky.day = time.has_day() ? std::optional(time.day()) : std::nullopt;
}

void Pin(SkyOverride& sky, const protocol::SetWeather& weather) {
  if (weather.has_weather()) {
    sky.weather = weather.weather();
    sky.strength = weather.strength();
  }
  if (weather.has_wind()) {
    sky.wind = weather.wind();
  }
  if (!weather.has_weather() && !weather.has_wind()) {
    sky.weather.reset();
    sky.wind.reset();
  }
}

int64_t UnixMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

}  // namespace nanommo
