#include "client/scenery/daylight.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include "common/content/world.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

using Rgb = std::array<float, 3>;

// A land's looks through the day, beside its own, which is its day.
// A biome's skies at dawn, at dusk and at night, between which its day turns.
struct Times {
  Atmosphere dawn;
  Atmosphere dusk;
  Atmosphere night;
};

Rgb Mix(const Rgb& a, const Rgb& b, float t) {
  return {a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t,
          a[2] + (b[2] - a[2]) * t};
}

Rgb Scale(const Rgb& a, float s) { return {a[0] * s, a[1] * s, a[2] * s}; }

float Mix(float a, float b, float t) { return a + (b - a) * t; }

float Luminance(const Rgb& c) {
  return 0.3f * c[0] + 0.59f * c[1] + 0.11f * c[2];
}

float Smooth(float edge0, float edge1, float x) {
  const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

Atmosphere Mix(const Atmosphere& a, const Atmosphere& b, float t) {
  Atmosphere m = a;
  m.sky = Mix(a.sky, b.sky, t);
  m.fog_near = Mix(a.fog_near, b.fog_near, t);
  m.fog_far = Mix(a.fog_far, b.fog_far, t);
  m.sunlight = Mix(a.sunlight, b.sunlight, t);
  m.ambient = Mix(a.ambient, b.ambient, t);
  m.zenith = Mix(a.zenith, b.zenith, t);
  m.disc = Mix(a.disc, b.disc, t);
  m.disc_size = Mix(a.disc_size, b.disc_size, t);
  m.clouds = Mix(a.clouds, b.clouds, t);
  m.cloudiness = Mix(a.cloudiness, b.cloudiness, t);
  m.stars = Mix(a.stars, b.stars, t);
  return m;
}

Rgb Normalized(const Rgb& v) {
  const float length = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  return {v[0] / length, v[1] / length, v[2] / length};
}

// The look at that time of day: night until dawn, dawn into day, the day
// itself, day into dusk, and dusk into night.
Atmosphere Through(const Atmosphere& day, const Times& times, float d) {
  if (d < 0.18f || d >= 0.82f) {
    return times.night;
  }
  if (d < 0.25f) {
    return Mix(times.night, times.dawn, Smooth(0.18f, 0.25f, d));
  }
  if (d < 0.33f) {
    return Mix(times.dawn, day, Smooth(0.25f, 0.33f, d));
  }
  if (d < 0.67f) {
    return day;
  }
  if (d < 0.75f) {
    return Mix(day, times.dusk, Smooth(0.67f, 0.75f, d));
  }
  return Mix(times.dusk, times.night, Smooth(0.75f, 0.82f, d));
}

// Under the weather, as much of it as there is.
void Overcast(Atmosphere& a, protocol::Weather weather, float w) {
  const float bright = Luminance(a.sky);
  switch (weather) {
    case protocol::WEATHER_CLOUDY:
      a.cloudiness = std::max(a.cloudiness, Mix(a.cloudiness, 1.0f, w));
      a.sunlight = Scale(a.sunlight, 1.0f - 0.3f * w);
      a.disc = Scale(a.disc, 1.0f - 0.5f * w);
      break;
    case protocol::WEATHER_RAIN:
    case protocol::WEATHER_STORM: {
      // Grey, and darker in a storm, at the brightness the sky had.
      const float storm = weather == protocol::WEATHER_STORM ? 1.0f : 0.0f;
      const float dim = 0.85f - 0.3f * storm;
      const Rgb grey = Scale({0.92f, 0.97f, 1.05f}, bright * dim);
      a.sky = Mix(a.sky, grey, 0.8f * w);
      a.zenith = Mix(a.zenith, Scale(grey, 0.75f), 0.85f * w);
      a.sunlight = Scale(a.sunlight, 1.0f - (0.65f + 0.15f * storm) * w);
      a.ambient = Scale(a.ambient, 1.0f - (0.12f + 0.06f * storm) * w);
      a.fog_near = Mix(a.fog_near, a.fog_near * 0.45f, w);
      a.fog_far = Mix(a.fog_far, a.fog_far * (0.62f - 0.12f * storm), w);
      a.disc = Scale(a.disc, 1.0f - 0.92f * w);
      a.clouds = Mix(a.clouds, Scale(a.clouds, 0.55f - 0.15f * storm), w);
      a.cloudiness = Mix(a.cloudiness, 1.0f, w);
      a.stars *= 1.0f - w;
      break;
    }
    case protocol::WEATHER_MIST: {
      const Rgb pale = Scale({1.0f, 1.0f, 1.02f}, bright * 0.95f + 0.04f);
      a.sky = Mix(a.sky, pale, 0.65f * w);
      a.zenith = Mix(a.zenith, pale, 0.5f * w);
      a.fog_near = Mix(a.fog_near, 2.0f, w);
      a.fog_far = Mix(a.fog_far, 34.0f, w);
      a.sunlight = Scale(a.sunlight, 1.0f - 0.4f * w);
      a.disc = Scale(a.disc, 1.0f - 0.7f * w);
      a.stars *= 1.0f - w;
      break;
    }
    case protocol::WEATHER_ASH: {
      const Rgb ash = Scale({1.12f, 1.0f, 0.95f}, bright * 0.9f);
      a.sky = Mix(a.sky, ash, 0.6f * w);
      a.zenith = Mix(a.zenith, Scale(ash, 0.6f), 0.6f * w);
      a.fog_far = Mix(a.fog_far, a.fog_far * 0.6f, w);
      a.sunlight = Scale(a.sunlight, 1.0f - 0.4f * w);
      a.clouds = Mix(a.clouds, Scale({0.3f, 0.29f, 0.28f}, bright * 2.0f), w);
      a.cloudiness = Mix(a.cloudiness, 1.0f, w);
      a.disc = Scale(a.disc, 1.0f - 0.6f * w);
      a.stars *= 1.0f - w;
      break;
    }
    case protocol::WEATHER_FIRE: {
      // The fire lights the smoke from below, whatever the time.
      a.sky = Mix(a.sky, {0.55f, 0.17f, 0.07f}, 0.55f * w);
      a.zenith = Mix(a.zenith, {0.2f, 0.05f, 0.03f}, 0.6f * w);
      a.sunlight = Mix(a.sunlight, {0.9f, 0.4f, 0.2f}, 0.4f * w);
      a.ambient = Mix(a.ambient, {0.36f, 0.18f, 0.12f}, 0.5f * w);
      a.clouds = Mix(a.clouds, {0.34f, 0.1f, 0.05f}, w);
      a.cloudiness = Mix(a.cloudiness, 1.0f, w);
      a.fog_far = Mix(a.fog_far, a.fog_far * 0.7f, w);
      a.stars *= 1.0f - w;
      break;
    }
    default:
      break;
  }
}

// A grade of the world file, with the frame as it is where it's silent.
struct Graded {
  Rgb lift = {0.0f, 0.0f, 0.0f};
  Rgb gamma = {1.0f, 1.0f, 1.0f};
  Rgb gain = {1.0f, 1.0f, 1.0f};
};

Rgb Or(const google::protobuf::RepeatedField<float>& rgb, const Rgb& unset) {
  return rgb.size() == 3 ? Rgb{rgb[0], rgb[1], rgb[2]} : unset;
}

Graded GradeOf(const world::Grade& grade) {
  const Graded plain;
  return {.lift = Or(grade.lift(), plain.lift),
          .gamma = Or(grade.gamma(), plain.gamma),
          .gain = Or(grade.gain(), plain.gain)};
}

}  // namespace

void Paint(Atmosphere& a, const world::Biome& biome, float night) {
  const world::Glow& glow = biome.glow();
  // How low the sun or the moon is, from high up to on the horizon.
  const float low = 1.0f - Smooth(0.05f, 0.5f, a.sun[1]);
  const float day = 1.0f - night;
  a.sunlight =
      Mix(a.sunlight,
          {a.sunlight[0] * 1.3f, a.sunlight[1] * 1.05f, a.sunlight[2] * 0.75f},
          0.7f * low * day);
  a.sky_tint = Mix(Rgb{1.0f, 1.02f, 1.12f}, Rgb{0.8f, 0.92f, 1.35f}, night);
  a.ground_tint = {0.8f, 0.7f, 0.6f};
  a.bounce = Scale({a.sunlight[0], a.sunlight[1] * 0.85f, a.sunlight[2] * 0.6f},
                   0.18f * day);
  a.rim = Scale(Mix(a.sunlight, a.sky, 0.3f), glow.rim() * (1.0f + 1.5f * low));
  // The lamps go on in the windows as dusk falls.
  a.lamplight = Smooth(0.1f, 0.6f, night);
  a.haze = glow.haze();
  a.haze_height = glow.has_haze_height() ? glow.haze_height() : 4.0f;
  a.bloom = glow.has_bloom() ? glow.bloom() : 0.25f;
  a.soft_bloom = glow.soft_bloom();
  a.bloom_reach = glow.has_bloom_reach() ? glow.bloom_reach() : 1.0f;

  // The sun warms towards orange and red on the horizon, and the moon a
  // little, unless the biome says what they turn to.
  const world::Discs& discs = biome.discs();
  if (!biome.has_night() && discs.moon()) {
    a.moon = 1.0f;
  }
  const Rgb sun_low =
      Or(discs.sun_low(), {a.disc[0], a.disc[1] * 0.5f, a.disc[2] * 0.25f});
  const Rgb moon_low =
      Or(discs.moon_low(), {a.disc[0], a.disc[1] * 0.85f, a.disc[2] * 0.7f});
  a.disc_low = Mix(sun_low, moon_low, a.moon);
  a.swell = discs.has_swell() ? discs.swell() : 2.0f;
  a.sky_glow = discs.has_sky_glow() ? discs.sky_glow() : 1.0f;
  a.rays = static_cast<int>(discs.rays());
  a.ray_glow = discs.ray_glow();
  a.patches = discs.patches();

  const Graded day_grade = GradeOf(biome.grade());
  const Graded night_grade =
      biome.has_night_grade() ? GradeOf(biome.night_grade()) : day_grade;
  a.lift = Mix(day_grade.lift, night_grade.lift, night);
  a.gamma = Mix(day_grade.gamma, night_grade.gamma, night);
  a.gain = Mix(day_grade.gain, night_grade.gain, night);
}

float MoonPhase(int64_t unix_ms) {
  // Days counted from the noon before, which gives a night one number.
  const int64_t half = kDayMs / 2;
  const int64_t from_noon = unix_ms - half;
  const int64_t nights =
      from_noon >= 0 ? from_noon / kDayMs : (from_noon - kDayMs + 1) / kDayMs;
  const int64_t into = ((nights % kMoonNights) + kMoonNights) % kMoonNights;
  return static_cast<float>(into) / static_cast<float>(kMoonNights);
}

float Darkness(float day) {
  return day < 0.5f ? 1.0f - Smooth(0.18f, 0.3f, day)
                    : Smooth(0.7f, 0.82f, day);
}

std::array<float, 3> SunAt(float day) {
  const float turn = 6.2831853f * (day - 0.25f);
  return Normalized({std::cos(turn), std::sin(turn), 0.5f});
}

Atmosphere AtmosphereUnder(int land, const protocol::Sky& sky,
                           const Showing& showing, const protocol::Sky& going) {
  const world::Biome& biome = BiomeOf(land);
  const Atmosphere day = AtmosphereOf(biome.day());
  Atmosphere a = day;
  // A biome without a dawn, a dusk and a night keeps its day sky, and the
  // stars it has in it, at all hours.
  if (biome.has_night() && showing.day_night) {
    const Times times = {.dawn = AtmosphereOf(biome.dawn()),
                         .dusk = AtmosphereOf(biome.dusk()),
                         .night = AtmosphereOf(biome.night())};
    a = Through(day, times, sky.day());
    // The sun while it's up, and the moon, across from it, while it's down.
    // Its light fades out as it reaches the horizon, so that the one giving
    // way to the other is never seen.
    const Rgb sun = SunAt(sky.day());
    const Rgb light =
        sun[1] >= 0.0f ? sun : Normalized({-sun[0], -sun[1], sun[2]});
    a.sun = light;
    a.moon = sun[1] >= 0.0f ? 0.0f : 1.0f;
    const float up = Smooth(0.0f, 0.08f, light[1]);
    a.sunlight = Scale(a.sunlight, up);
    a.disc = Scale(a.disc, Smooth(0.0f, 0.04f, light[1]));
  }
  if (showing.weather) {
    Overcast(a, going.weather(), std::clamp(going.strength(), 0.0f, 1.0f));
    Overcast(a, sky.weather(), std::clamp(sky.strength(), 0.0f, 1.0f));
  }
  return a;
}

}  // namespace nanommo
