#include "client/scenery/daylight.h"

#include <algorithm>
#include <array>

#include "gtest/gtest.h"

#include "client/scenery/atmosphere.h"
#include "common/content/world.h"
#include "common/content/world.pb.h"
#include "common/protocol/nanommo.pb.h"

namespace {
constexpr int kMeadowsLand = 0;
constexpr int kAshlandsLand = 1;
constexpr int kCryptLand = 2;

nanommo::protocol::Sky At(
    float day,
    nanommo::protocol::Weather weather = nanommo::protocol::WEATHER_CLEAR,
    float strength = 0.0f) {
  nanommo::protocol::Sky sky;
  sky.set_day(day);
  sky.set_weather(weather);
  sky.set_strength(strength);
  return sky;
}

float Brightness(const std::array<float, 3>& c) { return c[0] + c[1] + c[2]; }

}  // namespace

TEST(Daylight, IsDarkAtNightAndLightAllDay) {
  EXPECT_FLOAT_EQ(nanommo::Darkness(0.0f), 1.0f);
  EXPECT_FLOAT_EQ(nanommo::Darkness(0.5f), 0.0f);
  EXPECT_FLOAT_EQ(nanommo::Darkness(0.95f), 1.0f);
  EXPECT_GT(nanommo::Darkness(0.25f), 0.0f);
  EXPECT_LT(nanommo::Darkness(0.25f), 1.0f);
}

TEST(Daylight, RisesInTheEastAndSetsInTheWest) {
  const std::array<float, 3> rising = nanommo::SunAt(0.25f);
  const std::array<float, 3> noon = nanommo::SunAt(0.5f);
  const std::array<float, 3> setting = nanommo::SunAt(0.75f);
  EXPECT_GT(rising[0], 0.85f);
  EXPECT_NEAR(rising[1], 0.0f, 1e-5f);
  EXPECT_GT(noon[1], 0.85f);
  EXPECT_LT(setting[0], -0.85f);
  EXPECT_NEAR(setting[1], 0.0f, 1e-5f);
  EXPECT_LT(nanommo::SunAt(0.0f)[1], -0.85f);
}

TEST(Daylight, KeepsTheLandsOwnLookAtNoon) {
  const nanommo::Atmosphere noon =
      nanommo::AtmosphereUnder(kMeadowsLand, At(0.5f), {});
  EXPECT_EQ(noon.sky, nanommo::LookOf(kMeadowsLand).atmosphere.sky);
  EXPECT_EQ(noon.ambient, nanommo::LookOf(kMeadowsLand).atmosphere.ambient);
  EXPECT_FLOAT_EQ(noon.stars, 0.0f);
  EXPECT_EQ(noon.sunlight, nanommo::LookOf(kMeadowsLand).atmosphere.sunlight);
}

TEST(Daylight, IsDarkerAtNightWithTheMoonUpAndTheStarsOut) {
  const nanommo::Atmosphere night =
      nanommo::AtmosphereUnder(kMeadowsLand, At(0.0f), {});
  const nanommo::Atmosphere noon =
      nanommo::AtmosphereUnder(kMeadowsLand, At(0.5f), {});
  EXPECT_LT(Brightness(night.sky), Brightness(noon.sky));
  EXPECT_LT(Brightness(night.ambient), Brightness(noon.ambient));
  EXPECT_LT(Brightness(night.sunlight), Brightness(noon.sunlight));
  EXPECT_FLOAT_EQ(night.stars, 1.0f);
  EXPECT_GT(night.sun[1], 0.85f);
}

TEST(Daylight, GreysAndDarkensTheSkyInTheRain) {
  const nanommo::Atmosphere dry =
      nanommo::AtmosphereUnder(kMeadowsLand, At(0.5f), {});
  const nanommo::Atmosphere wet = nanommo::AtmosphereUnder(
      kMeadowsLand, At(0.5f, nanommo::protocol::WEATHER_RAIN, 1.0f), {});
  EXPECT_LT(Brightness(wet.sunlight), Brightness(dry.sunlight));
  EXPECT_LT(wet.fog_far, dry.fog_far);
  EXPECT_FLOAT_EQ(wet.cloudiness, 1.0f);
  EXPECT_FLOAT_EQ(wet.overcast, 1.0f);
  const auto spread = [](const std::array<float, 3>& c) {
    return std::max({c[0], c[1], c[2]}) - std::min({c[0], c[1], c[2]});
  };
  EXPECT_LT(spread(wet.sky), spread(dry.sky));

  const nanommo::Atmosphere gone = nanommo::AtmosphereUnder(
      kMeadowsLand, At(0.5f, nanommo::protocol::WEATHER_RAIN, 0.0f), {});
  EXPECT_EQ(gone.sky, dry.sky);
}

TEST(Daylight, KeepsARainyNightLightEnoughToSeeIn) {
  const auto light = [](float day, float strength) {
    const nanommo::Atmosphere a = nanommo::AtmosphereUnder(
        kMeadowsLand, At(day, nanommo::protocol::WEATHER_RAIN, strength), {});
    return Brightness(a.ambient) + 0.5f * Brightness(a.sunlight);
  };
  EXPECT_GT(light(0.0f, 1.0f), 0.9f * light(0.0f, 0.0f));
  EXPECT_LT(light(0.5f, 1.0f), 0.95f * light(0.5f, 0.0f));
}

TEST(Daylight, LightsTheSmokeRedFromBelowInAFirestorm) {
  const nanommo::Atmosphere night =
      nanommo::AtmosphereUnder(kAshlandsLand, At(0.0f), {});
  const nanommo::Atmosphere fire = nanommo::AtmosphereUnder(
      kAshlandsLand, At(0.0f, nanommo::protocol::WEATHER_FIRE, 1.0f), {});
  EXPECT_GT(Brightness(fire.sky), Brightness(night.sky));
  EXPECT_GT(fire.sky[0], 2.0f * fire.sky[1]);
  EXPECT_FLOAT_EQ(fire.cloudiness, 1.0f);
  EXPECT_FLOAT_EQ(fire.stars, 0.0f);
}

TEST(Daylight, ShowsTheLandsOwnLookWithDayAndNightTurnedOff) {
  const nanommo::Atmosphere off =
      nanommo::AtmosphereUnder(kMeadowsLand, At(0.0f), {.day_night = false});
  EXPECT_EQ(off.sky, nanommo::LookOf(kMeadowsLand).atmosphere.sky);
  EXPECT_EQ(off.sun, nanommo::LookOf(kMeadowsLand).atmosphere.sun);
  EXPECT_EQ(off.sunlight, nanommo::LookOf(kMeadowsLand).atmosphere.sunlight);
}

TEST(Daylight, KeepsTheSkyClearWithTheWeatherTurnedOff) {
  const nanommo::Atmosphere clear =
      nanommo::AtmosphereUnder(kMeadowsLand, At(0.5f), {});
  const nanommo::Atmosphere off = nanommo::AtmosphereUnder(
      kMeadowsLand, At(0.5f, nanommo::protocol::WEATHER_STORM, 1.0f),
      {.weather = false});
  EXPECT_EQ(off.sky, clear.sky);
  EXPECT_EQ(off.sunlight, clear.sunlight);
  EXPECT_FLOAT_EQ(off.fog_far, clear.fog_far);
}

TEST(Daylight, KeepsTheCryptsNightAllDay) {
  const nanommo::Atmosphere noon =
      nanommo::AtmosphereUnder(kCryptLand, At(0.5f), {});
  const nanommo::Atmosphere midnight =
      nanommo::AtmosphereUnder(kCryptLand, At(0.0f), {});
  EXPECT_EQ(noon.sky, midnight.sky);
  EXPECT_EQ(noon.sun, nanommo::LookOf(kCryptLand).atmosphere.sun);
  EXPECT_GT(noon.stars, 0.0f);
}

TEST(Daylight, KeepsTheLightOfALowSunHighEnoughToReachTheGround) {
  const nanommo::Atmosphere dusk =
      nanommo::AtmosphereUnder(kMeadowsLand, At(0.74f), {});
  nanommo::Atmosphere painted = dusk;
  nanommo::Paint(painted, nanommo::BiomeOf(kMeadowsLand),
                 nanommo::Darkness(0.74f));
  ASSERT_TRUE(painted.light_from.has_value());
  const std::array<float, 3> from =
      painted.light_from.value_or(std::array<float, 3>{});
  EXPECT_LT(painted.sun[1], 0.1f);
  EXPECT_GT(from[1], 0.4f);
  EXPECT_LT(from[0], 0.0f);

  nanommo::Atmosphere noon =
      nanommo::AtmosphereUnder(kMeadowsLand, At(0.5f), {});
  nanommo::Paint(noon, nanommo::BiomeOf(kMeadowsLand), 0.0f);
  EXPECT_NEAR(noon.light_from.value_or(std::array<float, 3>{})[1], noon.sun[1],
              1e-4f);
}

TEST(Daylight, LightsTheCloudsFromBelowAtSunsetAndAlwaysOverLava) {
  const auto under = [](int land, float day) {
    nanommo::Atmosphere a = nanommo::AtmosphereUnder(land, At(day), {});
    nanommo::Paint(a, nanommo::BiomeOf(land), nanommo::Darkness(day));
    return Brightness(a.under);
  };
  EXPECT_GT(under(kMeadowsLand, 0.735f), 0.5f);
  EXPECT_FLOAT_EQ(under(kMeadowsLand, 0.5f), 0.0f);
  EXPECT_FLOAT_EQ(under(kMeadowsLand, 0.0f), 0.0f);
  EXPECT_GT(under(kAshlandsLand, 0.5f), 0.3f);
  EXPECT_GT(under(kAshlandsLand, 0.0f), 0.3f);
}

TEST(Daylight, GradesTheNightApartFromTheDay) {
  nanommo::world::Biome biome;
  biome.mutable_grade()->set_vibrance(0.2f);
  biome.mutable_grade()->set_contrast(0.4f);
  biome.mutable_night_grade()->set_vibrance(0.6f);
  nanommo::Atmosphere a;
  nanommo::Paint(a, biome, 0.0f);
  EXPECT_FLOAT_EQ(a.vibrance, 0.2f);
  EXPECT_FLOAT_EQ(a.contrast, 0.4f);
  nanommo::Paint(a, biome, 1.0f);
  EXPECT_FLOAT_EQ(a.vibrance, 0.6f);
  EXPECT_FLOAT_EQ(a.contrast, 0.0f);
}

TEST(Daylight, EdgesFiguresMoreBrightlyByTheMoonThanByAHighSun) {
  nanommo::world::Biome biome;
  biome.mutable_glow()->set_rim(0.4f);
  const auto rim = [&](float night) {
    nanommo::Atmosphere a;
    a.sun = {0.0f, 1.0f, 0.0f};
    a.sunlight = {0.4f, 0.4f, 0.6f};
    nanommo::Paint(a, biome, night);
    return Brightness(a.rim);
  };
  EXPECT_GT(rim(0.0f), 0.05f);
  EXPECT_NEAR(rim(1.0f), 2.5f * rim(0.0f), 1e-4f);
}

TEST(Daylight, HangsTheAuroraInTheStarsAlone) {
  const nanommo::world::Biome& crypt = nanommo::BiomeOf(kCryptLand);
  const auto aurora = [&](nanommo::protocol::Weather weather) {
    nanommo::Atmosphere a =
        nanommo::AtmosphereUnder(kCryptLand, At(0.0f, weather, 1.0f), {});
    nanommo::Paint(a, crypt, 1.0f);
    return a.aurora;
  };
  EXPECT_GT(aurora(nanommo::protocol::WEATHER_CLEAR), 0.5f);
  EXPECT_FLOAT_EQ(aurora(nanommo::protocol::WEATHER_MIST), 0.0f);
}

TEST(Daylight, HasARainbowAfterTheRainWithTheSunLow) {
  EXPECT_GT(nanommo::Rainbow(1.0f, 0.0f, 0.3f), 0.9f);
  EXPECT_FLOAT_EQ(nanommo::Rainbow(1.0f, 1.0f, 0.3f), 0.0f);
  EXPECT_FLOAT_EQ(nanommo::Rainbow(0.0f, 0.0f, 0.3f), 0.0f);
  EXPECT_FLOAT_EQ(nanommo::Rainbow(1.0f, 0.0f, 0.8f), 0.0f);
  EXPECT_FLOAT_EQ(nanommo::Rainbow(1.0f, 0.0f, 0.0f), 0.0f);
}

TEST(Daylight, HandsAPrintTheLandsInksByTheHour) {
  const nanommo::Atmosphere noon =
      nanommo::AtmosphereUnder(kMeadowsLand, At(0.5f), {});
  const nanommo::Atmosphere night =
      nanommo::AtmosphereUnder(kMeadowsLand, At(0.0f), {});
  constexpr std::size_t kSky = 7;

  EXPECT_FLOAT_EQ(noon.inked, 1.0f);
  EXPECT_EQ(noon.inks, noon.inks_by_day);
  EXPECT_FLOAT_EQ(night.inked, 1.0f);
  EXPECT_EQ(night.inks_by_day, noon.inks);
  EXPECT_LT(Brightness(night.inks[kSky]), 0.5f * Brightness(noon.inks[kSky]));
}

TEST(Daylight, PrintsADawnInTheInksOfTheDusk) {
  const nanommo::Atmosphere dawn =
      nanommo::AtmosphereUnder(kMeadowsLand, At(0.25f), {});
  const nanommo::Atmosphere dusk =
      nanommo::AtmosphereUnder(kMeadowsLand, At(0.75f), {});

  EXPECT_EQ(dawn.inks, dusk.inks);
  EXPECT_NE(dawn.inks, dawn.inks_by_day);
}

TEST(Daylight, LeavesALandWithoutInksUnprinted) {
  const nanommo::Atmosphere noon =
      nanommo::AtmosphereUnder(kCryptLand, At(0.5f), {});

  EXPECT_FLOAT_EQ(noon.inked, 0.0f);
}
