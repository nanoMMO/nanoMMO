#include "client/scenery/weather.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/glsl.h"
#include "client/scenery/daylight.h"
#include "client/scenery/sea.h"
#include "common/content/world.h"

namespace nanommo {

namespace {

// What falls, each in a box around the camera that it fills, from its top
// down to the ground. Each one lands somewhere new each time round, and
// starts again at the top.
struct Fall {
  int count;
  /// In metres across.
  float box;
  /// In metres from the ground up.
  float height;
  /// In metres a second.
  float speed;
  /// How far a flake sways from side to side as it falls, in metres.
  float sway;
  uint32_t salt;
};

constexpr Fall kRain = {.count = 3200,
                        .box = 38.0f,
                        .height = 20.0f,
                        .speed = 10.0f,
                        .sway = 0.0f,
                        .salt = 11};
constexpr Fall kSnow = {.count = 1800,
                        .box = 38.0f,
                        .height = 18.0f,
                        .speed = 1.4f,
                        .sway = 0.35f,
                        .salt = 23};
constexpr Fall kEmbers = {.count = 900,
                          .box = 64.0f,
                          .height = 45.0f,
                          .speed = 8.0f,
                          .sway = 0.0f,
                          .salt = 37};
constexpr Fall kAsh = {.count = 1700,
                       .box = 40.0f,
                       .height = 20.0f,
                       .speed = 1.1f,
                       .sway = 0.5f,
                       .salt = 41};

// In metres in front of the camera: the middle of what falls and glows.
constexpr float kAhead = 12.0f;

// Up from here, rain falls as snow, where the ground is white too.
constexpr float kSnowLine = 19.0f;
// A drop's splash, or an ember's sparks, last this long, in seconds.
constexpr float kSplash = 0.3f;
constexpr float kSparks = 0.45f;

// What glows, a few to each cell of the ground around the camera.
struct Swarm {
  /// In metres along a side.
  float cell;
  /// How far out from the camera, in metres.
  float reach;
  /// Of the cells, the share that have one, at the most.
  float density;
  uint32_t salt;
};

constexpr Swarm kFireflies = {
    .cell = 2.5f, .reach = 40.0f, .density = 0.6f, .salt = 53};
constexpr Swarm kWisps = {
    .cell = 6.0f, .reach = 55.0f, .density = 0.5f, .salt = 59};
constexpr Swarm kSparksOffLava = {
    .cell = 3.0f, .reach = 50.0f, .density = 0.3f, .salt = 61};

constexpr float kRelease = 1.0f;
constexpr float kFlakeLife = 2.4f;

uint32_t Hash(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

uint32_t Hash(uint32_t a, uint32_t b) {
  return Hash(a ^ Hash(b + 0x9E3779B9u));
}

// From 0 to 1.
float Unit(uint32_t h) {
  return static_cast<float>(h >> 8) * (1.0f / 16777216.0f);
}

float Wrap(float v, float size) { return v - size * std::floor(v / size); }

// The world's x or z, moved by whole boxes into the box around the middle.
float InBox(float world, float middle, float box) {
  const float low = middle - box / 2.0f;
  return low + Wrap(world - low, box);
}

// Where one of what falls is now, and where it landed the last time round,
// how long ago.
struct Spot {
  Vector3 at;
  Vector3 landed;
  float since;
  /// Where it lands this time round.
  Vector3 lands;
};

// The wind as it gusts at a place, stronger and weaker in waves that blow
// through along it, and swinging a little either way, from the clock alone.
Vector2 Gust(Vector2 wind, float clock, Vector3 at) {
  const float speed = Vector2Length(wind);
  if (speed < 0.01f) {
    return wind;
  }
  const Vector2 way = Vector2Scale(wind, 1.0f / speed);
  const float along = way.x * at.x + way.y * at.z;
  const float wave = clock * 0.9f - along * 0.12f;
  const float gust =
      1.0f + 0.45f * std::sin(wave) + 0.25f * std::sin(wave * 2.3f + 1.7f);
  const float swing = 0.25f * std::sin(clock * 0.21f + along * 0.02f);
  return Vector2Scale(Vector2Rotate(way, swing), speed * gust);
}

Spot Falling(const Fall& fall, int i, float clock, Vector3 middle, Vector2 wind,
             const Terrain& terrain) {
  const uint32_t h = Hash(static_cast<uint32_t>(i), fall.salt);
  const float period = fall.height / fall.speed;
  const float round = clock / period + Unit(h);
  const float k = std::floor(round);
  const float age = round - k;
  const auto landing = [&](float cycle) {
    const uint32_t c =
        Hash(h, static_cast<uint32_t>(static_cast<int64_t>(cycle)));
    const float x = InBox(Unit(c) * fall.box, middle.x, fall.box);
    const float z = InBox(Unit(Hash(c, 7)) * fall.box, middle.z, fall.box);
    return Vector3{x, std::max(terrain.Height(x, z), Terrain::kSeaLevel), z};
  };
  const Vector3 lands = landing(k);
  const Vector2 gust = Gust(wind, clock, lands);
  const float left = (1.0f - age) * period;
  const float phase = Unit(Hash(h, 3)) * 40.0f;
  const float sway = fall.sway * std::sin(clock * 1.3f + phase);
  const float sway_z = fall.sway * std::cos(clock * 1.1f + phase);
  return {.at = {lands.x - gust.x * left + sway,
                 lands.y + (1.0f - age) * fall.height,
                 lands.z - gust.y * left + sway_z},
          .landed = landing(k - 1.0f),
          .since = age * period,
          .lands = lands};
}

// A corner of a triangle, in a colour, glowing as bright as that.
void Corner(Vector3 at, Color color, float glow) {
  rlColor4ub(color.r, color.g, color.b, color.a);
  rlTexCoord2f(glow, 0.0f);
  rlVertex3f(at.x, at.y, at.z);
}

// A quad's four corners, in one colour, as two triangles.
void Quad(const std::array<Vector3, 4>& corners, Color color, float glow) {
  for (const int i : {0, 1, 2, 0, 2, 3}) {
    Corner(corners[i], color, glow);
  }
}

// From the tail to the head, as wide as that, turned to face the eye.
void Streak(Vector3 head, Vector3 tail, float width, Vector3 eye,
            Color head_color, Color tail_color, float glow) {
  const Vector3 along = Vector3Subtract(head, tail);
  const Vector3 to_eye = Vector3Subtract(eye, head);
  const Vector3 side = Vector3Scale(
      Vector3Normalize(Vector3CrossProduct(along, to_eye)), width / 2.0f);
  const Vector3 a = Vector3Add(head, side);
  const Vector3 b = Vector3Subtract(head, side);
  const Vector3 c = Vector3Subtract(tail, side);
  const Vector3 d = Vector3Add(tail, side);
  Corner(a, head_color, glow);
  Corner(b, head_color, glow);
  Corner(c, tail_color, glow * 0.6f);
  Corner(a, head_color, glow);
  Corner(c, tail_color, glow * 0.6f);
  Corner(d, tail_color, glow * 0.6f);
}

// From nothing within a metre and a half of the eye to all of it from four
// metres on: what falls past the lens fades away, rather than cross the
// picture as a bar.
float AwayFromTheEye(Vector3 at, Vector3 eye) {
  return std::clamp((Vector3Distance(at, eye) - 1.5f) / 2.5f, 0.0f, 1.0f);
}

Color Faded(Color color, float by) {
  color.a = static_cast<unsigned char>(static_cast<float>(color.a) * by);
  return color;
}

// A round glow facing the eye: full in the middle, and nothing at its edge,
// as a firefly's light is, rather than a square of it. One that's nearly at
// the eye fades away, rather than fill the picture.
void Glow(Vector3 at, float radius, Vector3 eye, Vector3 right, Vector3 up,
          Color color, float glow) {
  const float near =
      std::clamp((Vector3Distance(at, eye) - 1.2f) / 1.8f, 0.0f, 1.0f);
  if (near <= 0.0f) {
    return;
  }
  glow *= near;
  constexpr int kSides = 8;
  const Color edge = {color.r, color.g, color.b, 0};
  for (int i = 0; i < kSides; ++i) {
    const auto rim = [&](int k) {
      const float turn = 2.0f * PI * static_cast<float>(k) / kSides;
      return Vector3Add(at,
                        Vector3Add(Vector3Scale(right, radius * std::cos(turn)),
                                   Vector3Scale(up, radius * std::sin(turn))));
    };
    Corner(at, color, glow);
    Corner(rim(i), edge, glow);
    Corner(rim(i + 1), edge, glow);
  }
}

// A square facing the eye, with its sides along the camera's right and up.
void Facing(Vector3 at, float half, Vector3 right, Vector3 up, Color color,
            float glow) {
  const Vector3 r = Vector3Scale(right, half);
  const Vector3 u = Vector3Scale(up, half);
  Quad({Vector3Add(Vector3Add(at, r), u), Vector3Add(Vector3Subtract(at, r), u),
        Vector3Subtract(Vector3Subtract(at, r), u),
        Vector3Subtract(Vector3Add(at, r), u)},
       color, glow);
}

// A ring lying on the ground or the water, from inner to outer.
void Ring(Vector3 at, float inner, float outer, Color color,
          float glow = 1.0f) {
  constexpr int kSides = 7;
  for (int i = 0; i < kSides; ++i) {
    const float a = 2.0f * PI * static_cast<float>(i) / kSides;
    const float b = 2.0f * PI * static_cast<float>(i + 1) / kSides;
    const auto point = [&](float r, float turn) {
      return Vector3{at.x + r * std::cos(turn), at.y + 0.04f,
                     at.z + r * std::sin(turn)};
    };
    Quad({point(inner, a), point(outer, a), point(outer, b), point(inner, b)},
         color, glow);
  }
}

Color Shade(const std::array<float, 3>& rgb, float alpha) {
  const auto c = [](float v) {
    return static_cast<unsigned char>(std::clamp(v, 0.0f, 1.0f) * 255.0f);
  };
  return {c(rgb[0]), c(rgb[1]), c(rgb[2]), c(alpha)};
}

void SetFloat(Shader shader, const char* name, float value) {
  SetShaderValue(shader, GetShaderLocation(shader, name), &value,
                 SHADER_UNIFORM_FLOAT);
}

// Rain and a storm both fall as drops.
bool FallAlike(protocol::Weather a, protocol::Weather b) {
  const auto wet = [](protocol::Weather w) {
    return w == protocol::WEATHER_RAIN || w == protocol::WEATHER_STORM;
  };
  return a == b || (wet(a) && wet(b));
}

}  // namespace

void SkyBlend::Update(float seconds, const protocol::Sky& sent) {
  const float target = sent.weather() == protocol::WEATHER_CLEAR
                           ? 0.0f
                           : std::clamp(sent.strength(), 0.0f, 1.0f);
  const float step = seconds / kWeatherEase;
  if (!started_) {
    started_ = true;
    from_ = sent.weather();
    from_strength_ = 0.0f;
    to_ = sent.weather();
    to_strength_ = target;
    turned_ = 1.0f;
    wind_x_ = sent.wind_x();
    wind_z_ = sent.wind_z();
  } else if (sent.weather() != to_) {
    // Whichever of the two shows the more now is the one that goes, from as
    // much of it as is shown, and a new turn starts towards the sent one.
    const float left = from_strength_ * (1.0f - turned_);
    const float reached = to_strength_ * turned_;
    if (reached >= left) {
      from_ = to_;
      from_strength_ = reached;
    } else {
      from_strength_ = left;
    }
    to_ = sent.weather();
    to_strength_ = target;
    turned_ = 0.0f;
  } else if (to_strength_ < target) {
    to_strength_ = std::min(target, to_strength_ + step);
  } else {
    to_strength_ = std::max(target, to_strength_ - step);
  }
  turned_ = std::min(1.0f, turned_ + step);
  const float wind = 1.0f - std::exp(-3.0f * step);
  wind_x_ += (sent.wind_x() - wind_x_) * wind;
  wind_z_ += (sent.wind_z() - wind_z_) * wind;

  going_ = sent;
  going_.set_weather(from_);
  going_.set_strength(from_strength_ * (1.0f - turned_));
  going_.set_wind_x(wind_x_);
  going_.set_wind_z(wind_z_);
  coming_ = going_;
  coming_.set_weather(to_);
  coming_.set_strength(to_strength_ * turned_);
  falling_ = coming_;
  if (from_ == protocol::WEATHER_CLEAR || to_ == protocol::WEATHER_CLEAR ||
      FallAlike(from_, to_)) {
    // Out of a clear sky, into one, or from rain into a storm, it crosses all
    // the way.
    falling_.set_weather(to_ == protocol::WEATHER_CLEAR ? from_ : to_);
    falling_.set_strength(
        std::min(1.0f, going_.strength() + coming_.strength()));
  } else if (turned_ < 0.5f) {
    falling_.set_weather(from_);
    falling_.set_strength(from_strength_ * (1.0f - 2.0f * turned_));
  } else {
    falling_.set_strength(to_strength_ * (2.0f * turned_ - 1.0f));
  }
}

Weather::Weather() : shader_(LoadGlslFiles("weather.vert", "weather.frag")) {}

Weather::~Weather() { UnloadShader(shader_); }

void Weather::Reshade() {
  UnloadShader(shader_);
  shader_ = LoadGlslFiles("weather.vert", "weather.frag");
}

void Weather::set_land(const Terrain& terrain, int land) {
  terrain_ = terrain;
  climate_ = BiomeOf(land).climate();
  flakes_ = BiomeOf(land).flakes();
  motes_ = BiomeOf(land).motes();
  const Liquid sea = LookOf(land).sea;
  bubbles_ = sea.bubbles;
  spit_ = {sea.seam.r, sea.seam.g, sea.seam.b, 255};
  spray_ = sea.edge;
  molten_ = sea.plate > 0.0f;
  plunges_.clear();
  bursts_.clear();
}

void Weather::Scatter(Vector3 at, float radius, float height,
                      std::optional<Color> theme) {
  bursts_.push_back({.at = at,
                     .radius = radius,
                     .height = height,
                     .start = clock_,
                     .seed = Hash(seed_, ++scattered_),
                     .theme = theme});
}

void Weather::Update(float seconds, const protocol::Sky& sky, bool on,
                     const Camera3D& camera) {
  clock_ += seconds;
  sky_ = sky;
  on_ = on;
  std::erase_if(bursts_, [this](const Burst& burst) {
    return clock_ - burst.start > kRelease + kFlakeLife;
  });

  // Rain soaks the ground over a minute or so, and the sun dries it slower.
  const bool raining = on && climate_ == world::CLIMATE_TEMPERATE &&
                       (sky.weather() == protocol::WEATHER_RAIN ||
                        sky.weather() == protocol::WEATHER_STORM);
  const float soaked = raining ? sky.strength() : 0.0f;
  if (!wetness_) {
    wetness_ = soaked;
  } else if (soaked > *wetness_) {
    wetness_ = std::min(soaked, *wetness_ + seconds / 45.0f);
  } else {
    wetness_ = std::max(soaked, *wetness_ - seconds / 180.0f);
  }

  if (!on || !terrain_ || climate_ != world::CLIMATE_TEMPERATE ||
      sky.weather() != protocol::WEATHER_STORM || sky.strength() < 0.25f) {
    return;
  }
  next_bolt_ -= seconds;
  if (next_bolt_ > 0.0f) {
    return;
  }
  // Somewhere off in the storm, most often ahead of us, where we'd see it,
  // from the clouds to the ground, in a jagged line with a fork off it.
  const uint32_t h = Hash(seed_, ++bolts_struck_);
  const Vector3 ahead = Vector3Subtract(camera.target, camera.position);
  const float wide = Unit(Hash(h, 3)) < 0.7f ? 0.7f : 2.4f;
  const float turn = std::atan2(ahead.z, ahead.x) + wide * (Unit(h) - 0.5f);
  const float away = 110.0f + 230.0f * Unit(Hash(h, 1));
  const float x = camera.position.x + away * std::cos(turn);
  const float z = camera.position.z + away * std::sin(turn);
  const float ground = std::max(terrain_->Height(x, z), Terrain::kSeaLevel);
  constexpr int kSegments = 12;
  constexpr float kCloud = 115.0f;
  strike_.points.clear();
  strike_.branch.clear();
  for (int i = 0; i <= kSegments; ++i) {
    const float down = static_cast<float>(i) / kSegments;
    const float jitter = i == 0 || i == kSegments ? 0.0f : 9.0f;
    strike_.points.push_back(
        {x + jitter * (Unit(Hash(h, 10 + i)) - 0.5f) * 2.0f,
         kCloud + (ground - kCloud) * down,
         z + jitter * (Unit(Hash(h, 40 + i)) - 0.5f) * 2.0f});
  }
  Vector3 fork = strike_.points[4];
  strike_.branch.push_back(fork);
  for (int i = 1; i <= 5; ++i) {
    fork = {fork.x + 7.0f * (Unit(Hash(h, 70 + i)) - 0.3f), fork.y - 9.0f,
            fork.z + 7.0f * (Unit(Hash(h, 90 + i)) - 0.3f)};
    strike_.branch.push_back(fork);
  }
  strike_.at = clock_;
  strike_.near = 1.0f - 0.5f * (away - 110.0f) / 230.0f;
  bolts_.push_back({.at = {x, ground, z}});
  // The stronger the storm, the more often.
  next_bolt_ = (5.0f + 11.0f * Unit(Hash(h, 2))) / (0.5f + sky.strength());
}

float Weather::StrikeLight() const {
  const float since = clock_ - strike_.at;
  if (since < 0.0f || since > 0.45f) {
    return 0.0f;
  }
  // It flickers: on, nearly off, on again, then fades.
  if (since < 0.07f) {
    return 1.0f;
  }
  if (since < 0.11f) {
    return 0.25f;
  }
  if (since < 0.17f) {
    return 0.9f;
  }
  return 0.9f * (1.0f - (since - 0.17f) / 0.28f);
}

float Weather::flash() const { return 0.85f * strike_.near * StrikeLight(); }

std::vector<Bolt> Weather::TakeBolts() { return std::exchange(bolts_, {}); }

void Weather::Draw(const Camera3D& camera, const Atmosphere& atmosphere) const {
  DrawFlakes(camera, atmosphere);
  DrawMotes(camera, atmosphere);
  if (!terrain_ || (!on_ && plunges_.empty())) {
    return;
  }
  const Terrain& terrain = *terrain_;
  SetShaderValue(shader_, GetShaderLocation(shader_, "fogColor"),
                 atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
  SetFloat(shader_, "fogNear", atmosphere.fog_near);
  SetFloat(shader_, "fogFar", atmosphere.fog_far);
  rlDisableBackfaceCulling();
  rlDisableDepthMask();
  BeginShaderMode(shader_);
  BeginBlendMode(BLEND_ALPHA);
  SetFloat(shader_, "added", 0.0f);
  // What falls fills a box a little in front of the camera, where we'd see
  // it, however far off it looks, and what glows is round there too.
  const Vector3 ahead = Vector3Subtract(camera.target, camera.position);
  const Vector3 level = Vector3Normalize({ahead.x, 0.0f, ahead.z});
  const Vector3 middle =
      Vector3Add(camera.position, Vector3Scale(level, kAhead));
  rlBegin(RL_TRIANGLES);
  if (on_) {
    DrawFalling(camera, atmosphere, terrain, middle);
  }
  DrawSpray(camera, false);
  rlEnd();
  EndBlendMode();
  BeginBlendMode(BLEND_ADDITIVE);
  SetFloat(shader_, "added", 1.0f);
  rlBegin(RL_TRIANGLES);
  if (on_) {
    DrawGlows(camera, terrain, middle);
    DrawSpits(camera, terrain, middle);
  }
  DrawSpray(camera, true);
  rlEnd();
  // The lightning's seen through the fog and the rain, however far off.
  rlDrawRenderBatchActive();
  SetFloat(shader_, "fogNear", 1e5f);
  SetFloat(shader_, "fogFar", 2e5f);
  rlBegin(RL_TRIANGLES);
  if (on_) {
    DrawStrike(camera);
  }
  rlEnd();
  EndBlendMode();
  EndShaderMode();
  rlEnableDepthMask();
  rlEnableBackfaceCulling();
}

void Weather::DrawFalling(const Camera3D& camera, const Atmosphere& atmosphere,
                          const Terrain& terrain, Vector3 middle) const {
  const Vector2 wind = {sky_.wind_x(), sky_.wind_z()};
  const float strength = std::clamp(sky_.strength(), 0.0f, 1.0f);
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 right =
      Vector3Normalize(Vector3CrossProduct(forward, camera.up));
  const Vector3 up = Vector3CrossProduct(right, forward);
  // Lit as much as the sky and the land around it are.
  std::array<float, 3> lit;
  for (int c = 0; c < 3; ++c) {
    lit[c] = 0.5f * atmosphere.sky[c] +
             0.45f * (atmosphere.ambient[c] + 0.6f * atmosphere.sunlight[c]);
  }
  const auto tinted = [&](std::array<float, 3> tint, float alpha) {
    return Shade({lit[0] * tint[0], lit[1] * tint[1], lit[2] * tint[2]}, alpha);
  };

  if (climate_ == world::CLIMATE_TEMPERATE &&
      (sky_.weather() == protocol::WEATHER_RAIN ||
       sky_.weather() == protocol::WEATHER_STORM)) {
    const bool storm = sky_.weather() == protocol::WEATHER_STORM;
    const int drops = static_cast<int>(kRain.count * strength);
    const Color drop = tinted({1.0f, 1.05f, 1.18f}, storm ? 0.42f : 0.34f);
    for (int i = 0; i < drops; ++i) {
      const Spot spot = Falling(kRain, i, clock_, middle, wind, terrain);
      if (spot.lands.y > kSnowLine) {
        continue;
      }
      const Vector2 gust = Gust(wind, clock_, spot.lands);
      const Vector3 down = Vector3Normalize({gust.x, -kRain.speed, gust.y});
      const Vector3 tail = Vector3Subtract(spot.at, Vector3Scale(down, 0.7f));
      const Color seen = Faded(drop, AwayFromTheEye(spot.at, camera.position));
      Streak(spot.at, tail, 0.03f, camera.position, seen,
             {seen.r, seen.g, seen.b, 0}, 1.0f);
      // Where it landed a moment ago, a ring that spreads and fades, wider on
      // the water.
      if (spot.since < kSplash && spot.landed.y <= kSnowLine) {
        const float t = spot.since / kSplash;
        const bool water = spot.landed.y <= Terrain::kSeaLevel + 0.001f;
        const float r = (water ? 0.08f : 0.04f) + (water ? 0.32f : 0.16f) * t;
        Ring(spot.landed, r * 0.75f, r,
             tinted({1.1f, 1.15f, 1.25f}, (water ? 0.5f : 0.32f) * (1.0f - t)));
      }
    }
    const int flakes = static_cast<int>(kSnow.count * strength);
    const Color flake = tinted({1.5f, 1.5f, 1.6f}, 0.92f);
    for (int i = 0; i < flakes; ++i) {
      const Spot spot =
          Falling(kSnow, i, clock_, middle, Vector2Scale(wind, 0.6f), terrain);
      if (spot.lands.y <= kSnowLine) {
        continue;
      }
      Facing(spot.at, 0.022f, right, up,
             Faded(flake, AwayFromTheEye(spot.at, camera.position)), 1.0f);
    }
  }

  if (climate_ == world::CLIMATE_VOLCANIC) {
    const float ash = sky_.weather() == protocol::WEATHER_ASH ? strength
                      : sky_.weather() == protocol::WEATHER_FIRE
                          ? 0.45f * strength
                          : 0.0f;
    const Color flake = tinted({0.5f, 0.47f, 0.45f}, 0.88f);
    const int flakes = static_cast<int>(kAsh.count * ash);
    for (int i = 0; i < flakes; ++i) {
      const Spot spot =
          Falling(kAsh, i, clock_, middle, Vector2Scale(wind, 0.8f), terrain);
      // Tumbling: bigger and smaller as it turns.
      const float turn = 0.6f + 0.4f * std::sin(clock_ * 2.7f + i * 1.7f);
      Facing(spot.at, 0.045f * turn, right, up,
             Faded(flake, AwayFromTheEye(spot.at, camera.position)), 1.0f);
    }
  }
}

void Weather::DrawGlows(const Camera3D& camera, const Terrain& terrain,
                        Vector3 middle) const {
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 right =
      Vector3Normalize(Vector3CrossProduct(forward, camera.up));
  const Vector3 up = Vector3CrossProduct(right, forward);
  const float strength = std::clamp(sky_.strength(), 0.0f, 1.0f);
  const float dark = Darkness(sky_.day());
  const Vector2 wind = {sky_.wind_x(), sky_.wind_z()};

  // Each cell of the ground near the camera that has one, by the share
  // that's out now.
  const auto swarm = [&](const Swarm& s, float share, auto&& draw) {
    if (share <= 0.0f) {
      return;
    }
    const int x0 = static_cast<int>(std::floor((middle.x - s.reach) / s.cell));
    const int x1 = static_cast<int>(std::floor((middle.x + s.reach) / s.cell));
    const int z0 = static_cast<int>(std::floor((middle.z - s.reach) / s.cell));
    const int z1 = static_cast<int>(std::floor((middle.z + s.reach) / s.cell));
    for (int cx = x0; cx <= x1; ++cx) {
      for (int cz = z0; cz <= z1; ++cz) {
        const uint32_t h = Hash(Hash(static_cast<uint32_t>(cx) * 73856093u ^
                                     static_cast<uint32_t>(cz) * 19349663u),
                                s.salt);
        if (Unit(h) > s.density * share) {
          continue;
        }
        const float x = (static_cast<float>(cx) + Unit(Hash(h, 1))) * s.cell;
        const float z = (static_cast<float>(cz) + Unit(Hash(h, 2))) * s.cell;
        draw(h, x, z, terrain.Height(x, z));
      }
    }
  };

  if (climate_ == world::CLIMATE_TEMPERATE) {
    // Fireflies, as the light goes, over the grass: not in the rain, on the
    // water, or up in the snow.
    const bool wet = sky_.weather() == protocol::WEATHER_RAIN ||
                     sky_.weather() == protocol::WEATHER_STORM;
    const float out =
        dark * (wet ? std::max(0.0f, 1.0f - 2.0f * strength) : 1.0f);
    swarm(kFireflies, out, [&](uint32_t h, float x, float z, float ground) {
      if (ground < 0.3f || ground > 14.0f) {
        return;
      }
      const float a = 40.0f * Unit(Hash(h, 3));
      const float b = 40.0f * Unit(Hash(h, 4));
      const Vector3 at = {x + 1.1f * std::sin(clock_ * 0.37f + a) +
                              0.4f * std::sin(clock_ * 0.9f + b),
                          ground + 0.7f + 1.3f * Unit(Hash(h, 5)) +
                              0.35f * std::sin(clock_ * 0.6f + b),
                          z + 1.1f * std::sin(clock_ * 0.31f + b) +
                              0.4f * std::sin(clock_ * 0.8f + a)};
      // Each blinks in its own time: a slow glow up, and down again.
      const float beat = 0.9f + 0.9f * Unit(Hash(h, 6));
      const float on =
          std::pow(std::max(0.0f, std::sin(clock_ * beat + a)), 3.0f);
      Glow(at, 0.09f, camera.position, right, up, {190, 255, 90, 255},
           0.5f + 8.0f * on);
    });
  }
  if (climate_ == world::CLIMATE_UNDERGROUND) {
    // Pale wisps, drifting slowly, all the time.
    swarm(kWisps, 1.0f, [&](uint32_t h, float x, float z, float ground) {
      if (ground < Terrain::kSeaLevel) {
        return;
      }
      const float a = 40.0f * Unit(Hash(h, 3));
      const Vector3 at = {x + 2.0f * std::sin(clock_ * 0.15f + a),
                          ground + 1.0f + 2.2f * Unit(Hash(h, 5)) +
                              0.5f * std::sin(clock_ * 0.4f + a),
                          z + 2.0f * std::cos(clock_ * 0.12f + a)};
      const float pulse = 0.65f + 0.35f * std::sin(clock_ * 0.8f + a);
      Glow(at, 0.2f, camera.position, right, up, {140, 190, 255, 255},
           4.0f * pulse);
    });
  }
  if (climate_ == world::CLIMATE_VOLCANIC) {
    // Sparks rising off the lava, more of them in the dark, and fire falling
    // from the sky in a firestorm.
    swarm(kSparksOffLava, 0.35f + 0.65f * dark,
          [&](uint32_t h, float x, float z, float ground) {
            if (ground > -0.05f) {
              return;
            }
            const float rise = 0.7f + 0.6f * Unit(Hash(h, 3));
            const float up_by =
                Wrap(clock_ * rise + 9.0f * Unit(Hash(h, 4)), 5.0f);
            const Vector3 at = {x + wind.x * up_by * 0.3f, 0.2f + up_by,
                                z + wind.y * up_by * 0.3f};
            const float fade = 1.0f - up_by / 5.0f;
            Glow(at, 0.05f, camera.position, right, up,
                 {255, 120, 30, static_cast<unsigned char>(255 * fade)},
                 3.5f * fade);
          });
    if (sky_.weather() == protocol::WEATHER_FIRE) {
      const int embers = static_cast<int>(kEmbers.count * strength);
      const Vector3 down = Vector3Normalize({wind.x, -kEmbers.speed, wind.y});
      for (int i = 0; i < embers; ++i) {
        const Spot spot = Falling(kEmbers, i, clock_, middle, wind, terrain);
        const Vector3 tail = Vector3Subtract(spot.at, Vector3Scale(down, 1.3f));
        const float away = AwayFromTheEye(spot.at, camera.position);
        Streak(spot.at, tail, 0.09f, camera.position,
               Faded({255, 205, 120, 255}, away), {255, 80, 15, 0}, 4.5f);
        // Where it landed, sparks fly out and fall, and on the lava, a ring
        // of light spreads.
        if (spot.since < kSparks) {
          const float t = spot.since;
          const uint32_t h = Hash(static_cast<uint32_t>(i), 977u);
          if (spot.landed.y <= Terrain::kSeaLevel + 0.001f) {
            const float r = 0.15f + 0.9f * t / kSparks;
            Ring(spot.landed, r * 0.6f, r,
                 {255, 140, 40,
                  static_cast<unsigned char>(200 * (1.0f - t / kSparks))},
                 2.5f);
          }
          for (int s = 0; s < 4; ++s) {
            const float a = 2.0f * PI * (s + Unit(Hash(h, s))) / 4.0f;
            const Vector3 at = {spot.landed.x + std::cos(a) * 2.2f * t,
                                spot.landed.y + 2.6f * t - 6.0f * t * t + 0.05f,
                                spot.landed.z + std::sin(a) * 2.2f * t};
            Glow(at, 0.045f, camera.position, right, up, {255, 170, 60, 255},
                 4.0f * (1.0f - t / kSparks));
          }
        }
      }
    }
  }
}

void Weather::DrawSpits(const Camera3D& camera, const Terrain& terrain,
                        Vector3 middle) const {
  if (bubbles_ <= 0.0f) {
    return;
  }
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 right =
      Vector3Normalize(Vector3CrossProduct(forward, camera.up));
  const Vector3 up = Vector3CrossProduct(right, forward);
  constexpr float kReach = 40.0f;
  const int x0 =
      static_cast<int>(std::floor((middle.x - kReach) / kBubbleSpacing));
  const int x1 =
      static_cast<int>(std::floor((middle.x + kReach) / kBubbleSpacing));
  const int z0 =
      static_cast<int>(std::floor((middle.z - kReach) / kBubbleSpacing));
  const int z1 =
      static_cast<int>(std::floor((middle.z + kReach) / kBubbleSpacing));
  for (int cx = x0; cx <= x1; ++cx) {
    for (int cz = z0; cz <= z1; ++cz) {
      // The sea's shader draws the bubbles on the renderer's clock, which
      // moves on by the same seconds as ours.
      const std::optional<Bubble> bubble = BubbleIn(cx, cz, bubbles_, clock_);
      if (!bubble || bubble->since >= kSparks ||
          terrain.Height(bubble->x, bubble->z) > Terrain::kSeaLevel - 0.8f) {
        continue;
      }
      const float t = bubble->since;
      const uint32_t h = Hash(static_cast<uint32_t>(cx) * 73856093u ^
                                  static_cast<uint32_t>(cz) * 19349663u,
                              71u);
      for (int s = 0; s < 6; ++s) {
        const float a = 2.0f * PI * (s + Unit(Hash(h, s))) / 6.0f;
        const float out = bubble->size * (1.0f + 3.0f * Unit(Hash(h, s + 6)));
        const Vector3 at = {bubble->x + std::cos(a) * out * t / kSparks,
                            Terrain::kSeaLevel + 4.0f * t - 5.0f * t * t,
                            bubble->z + std::sin(a) * out * t / kSparks};
        Glow(at, 0.04f, camera.position, right, up, spit_,
             4.0f * (1.0f - t / kSparks));
      }
    }
  }
}

void Weather::DrawSpray(const Camera3D& camera, bool glowing) const {
  if (glowing != molten_) {
    return;
  }
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 right =
      Vector3Normalize(Vector3CrossProduct(forward, camera.up));
  const Vector3 up = Vector3CrossProduct(right, forward);
  constexpr float kSeen = 60.0f;
  constexpr int kDrops = 36;
  constexpr int kPuffs = 6;
  for (std::size_t f = 0; f < plunges_.size(); ++f) {
    const Plunge& plunge = plunges_[f];
    if (Vector3Distance(plunge.at, camera.position) > kSeen) {
      continue;
    }
    const uint32_t h = Hash(static_cast<uint32_t>(f) + 1u, 83u);
    // Drops, or sparks, thrown up and out from somewhere across where the
    // stream goes in, which fall back into the pool, each on a round of its
    // own.
    for (int i = 0; i < kDrops; ++i) {
      const auto roll = [&](uint32_t die) {
        return Unit(Hash(h, static_cast<uint32_t>(i) * 8u + die));
      };
      const float round = 0.6f + 0.6f * roll(0);
      const float turns = clock_ / round + roll(1);
      const float t = (turns - std::floor(turns)) * round;
      const float turn = 2.0f * PI * roll(2);
      const float out = (glowing ? 0.6f : 1.0f) + 1.6f * roll(3);
      const float rise = (glowing ? 3.0f : 2.2f) + 2.0f * roll(4);
      const Vector3 from = Vector3Add(
          plunge.at, Vector3Scale(plunge.across, 2.0f * roll(5) - 1.0f));
      const Vector3 at = {from.x + std::cos(turn) * out * t,
                          from.y + rise * t - 4.9f * t * t,
                          from.z + std::sin(turn) * out * t};
      if (at.y < Terrain::kSeaLevel) {
        continue;
      }
      const float left = 1.0f - t / round;
      if (glowing) {
        Glow(at, 0.05f, camera.position, right, up, spit_, 4.0f * left);
      } else {
        const Vector3 going = {std::cos(turn) * out, rise - 9.8f * t,
                               std::sin(turn) * out};
        const Vector3 tail = Vector3Subtract(at, Vector3Scale(going, 0.05f));
        const Color seen = Faded(spray_, left * 0.85f);
        Streak(at, tail, 0.04f, camera.position, seen,
               {seen.r, seen.g, seen.b, 0}, 1.0f);
      }
    }
    if (glowing) {
      continue;
    }
    // Mist, in puffs that swell and rise off the pool and thin away.
    for (int i = 0; i < kPuffs; ++i) {
      const auto roll = [&](uint32_t die) {
        return Unit(Hash(h, 1000u + static_cast<uint32_t>(i) * 8u + die));
      };
      const float round = 2.2f + 1.2f * roll(0);
      const float turns = clock_ / round + roll(1);
      const float t = turns - std::floor(turns);
      const Vector3 from = Vector3Add(
          plunge.at, Vector3Scale(plunge.across, 2.0f * roll(2) - 1.0f));
      const float turn = 2.0f * PI * roll(3);
      const Vector3 at = {from.x + std::cos(turn) * 1.2f * t,
                          from.y + 0.4f + 1.6f * t,
                          from.z + std::sin(turn) * 1.2f * t};
      const float thick = std::sin(PI * t);
      Glow(at, 1.0f + 1.4f * t, camera.position, right, up,
           Faded(spray_, 0.28f * thick), 1.0f);
    }
  }
}

void Weather::DrawStrike(const Camera3D& camera) const {
  const float light = StrikeLight();
  if (light <= 0.0f) {
    return;
  }
  const Color bolt = {215, 228, 255, 255};
  for (const std::vector<Vector3>* line : {&strike_.points, &strike_.branch}) {
    const float width = line == &strike_.points ? 1.3f : 0.7f;
    for (std::size_t i = 1; i < line->size(); ++i) {
      Streak((*line)[i - 1], (*line)[i], width, camera.position, bolt, bolt,
             9.0f * light);
    }
  }
}

void Weather::DrawMotes(const Camera3D& camera,
                        const Atmosphere& atmosphere) const {
  // In metres, the box round the camera they fill, and how high over the
  // ground they float.
  constexpr float kBox = 26.0f;
  constexpr float kHigh = 6.0f;
  constexpr uint32_t kSalt = 71;
  if (!terrain_ || motes_.colors().empty() || motes_.count() == 0) {
    return;
  }
  // Rain and snow wash most of them out of the air.
  float thin = 1.0f;
  if (on_ && (sky_.weather() == protocol::WEATHER_RAIN ||
              sky_.weather() == protocol::WEATHER_STORM)) {
    thin = 1.0f - 0.85f * std::clamp(sky_.strength(), 0.0f, 1.0f);
  }
  const int count =
      static_cast<int>(std::lround(static_cast<float>(motes_.count()) * thin));
  if (count <= 0) {
    return;
  }
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 right =
      Vector3Normalize(Vector3CrossProduct(forward, camera.up));
  const Vector3 up = Vector3CrossProduct(right, forward);
  const Vector3 level = Vector3Normalize({forward.x, 0.0f, forward.z});
  const Vector3 middle =
      Vector3Add(camera.position, Vector3Scale(level, kBox / 4.0f));
  const Vector2 wind = {sky_.wind_x(), sky_.wind_z()};
  // They shine brighter the more light there is to catch, besides their own.
  const float light =
      0.3f * atmosphere.sunlight[0] + 0.59f * atmosphere.sunlight[1] +
      0.11f * atmosphere.sunlight[2] +
      0.5f * (0.3f * atmosphere.ambient[0] + 0.59f * atmosphere.ambient[1] +
              0.11f * atmosphere.ambient[2]);
  const float glow = motes_.glow() + motes_.shine() * light;
  const float wander = motes_.wander();
  SetShaderValue(shader_, GetShaderLocation(shader_, "fogColor"),
                 atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
  SetFloat(shader_, "fogNear", atmosphere.fog_near);
  SetFloat(shader_, "fogFar", atmosphere.fog_far);
  rlDisableBackfaceCulling();
  rlDisableDepthMask();
  BeginShaderMode(shader_);
  BeginBlendMode(BLEND_ADDITIVE);
  SetFloat(shader_, "added", 1.0f);
  rlBegin(RL_TRIANGLES);
  for (int i = 0; i < count; ++i) {
    const uint32_t h = Hash(static_cast<uint32_t>(i), kSalt);
    const float a = 40.0f * Unit(Hash(h, 1));
    const float b = 40.0f * Unit(Hash(h, 2));
    // The wind carries them slowly, while each wanders in loops of its own.
    const float x = kBox * Unit(Hash(h, 3)) + 0.25f * wind.x * clock_ +
                    wander * std::sin(clock_ * 0.23f + a);
    const float z = kBox * Unit(Hash(h, 4)) + 0.25f * wind.y * clock_ +
                    wander * std::sin(clock_ * 0.19f + b);
    const float high =
        Wrap(kHigh * Unit(Hash(h, 5)) + motes_.rise() * clock_ +
                 0.5f * wander * std::sin(clock_ * 0.31f + a + b),
             kHigh);
    const Vector3 at = {InBox(x, middle.x, kBox), 0.0f,
                        InBox(z, middle.z, kBox)};
    const float ground =
        std::max(terrain_->Height(at.x, at.z), Terrain::kSeaLevel);
    // Faded in at the box's sides, and at the top and bottom, where they
    // come round, so none pops in or out.
    const float side =
        std::max(std::abs(at.x - middle.x), std::abs(at.z - middle.z));
    const float fade =
        std::clamp((kBox / 2.0f - side) / (kBox / 8.0f), 0.0f, 1.0f) *
        std::clamp(std::min(high, kHigh - high) / 1.0f, 0.0f, 1.0f);
    if (fade <= 0.0f) {
      continue;
    }
    const Color color =
        GetColor(motes_.colors(static_cast<int>(h % motes_.colors().size())));
    // Each catches the light now and then as it turns.
    const float twinkle =
        0.6f + 0.4f * std::sin(clock_ * (1.0f + Unit(Hash(h, 6))) + a);
    const float radius =
        0.5f * motes_.size() * (0.7f + 0.6f * Unit(Hash(h, 7)));
    Glow({at.x, ground + 0.15f + high, at.z}, radius, camera.position, right,
         up, Faded(color, fade), glow * twinkle);
  }
  rlEnd();
  EndBlendMode();
  EndShaderMode();
  rlEnableDepthMask();
  rlEnableBackfaceCulling();
}

void Weather::DrawFlakes(const Camera3D& camera,
                         const Atmosphere& atmosphere) const {
  if (bursts_.empty() || flakes_.colors().empty()) {
    return;
  }
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 right =
      Vector3Normalize(Vector3CrossProduct(forward, camera.up));
  const Vector3 up = Vector3CrossProduct(right, forward);
  const Vector2 wind = {sky_.wind_x(), sky_.wind_z()};
  const Color edge = GetColor(flakes_.edge());
  const float size = flakes_.size();
  std::array<float, 3> lit;
  for (int c = 0; c < 3; ++c) {
    lit[c] = atmosphere.ambient[c] + 0.7f * atmosphere.sunlight[c];
  }
  SetShaderValue(shader_, GetShaderLocation(shader_, "fogColor"),
                 atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
  SetFloat(shader_, "fogNear", atmosphere.fog_near);
  SetFloat(shader_, "fogFar", atmosphere.fog_far);
  rlDisableBackfaceCulling();
  rlDisableDepthMask();
  BeginShaderMode(shader_);
  BeginBlendMode(BLEND_ALPHA);
  SetFloat(shader_, "added", 0.0f);
  rlBegin(RL_TRIANGLES);
  for (const Burst& burst : bursts_) {
    const float age = clock_ - burst.start;
    for (uint32_t i = 0; i < flakes_.count(); ++i) {
      const uint32_t h = Hash(burst.seed, i);
      const float t = age - kRelease * Unit(Hash(h, 1));
      const float life = kFlakeLife * (0.6f + 0.4f * Unit(Hash(h, 2)));
      if (t < 0.0f || t > life) {
        continue;
      }
      const float turn = 2.0f * PI * Unit(Hash(h, 3));
      const float out = burst.radius * std::sqrt(Unit(Hash(h, 4)));
      const Vector3 from = {burst.at.x + out * std::cos(turn),
                            burst.at.y + burst.height * Unit(Hash(h, 5)),
                            burst.at.z + out * std::sin(turn)};
      const Vector2 gust = Gust(wind, clock_, from);
      const float puff = 0.6f * (1.0f - std::exp(-3.0f * t));
      const float drift = t * (0.4f + 0.6f * Unit(Hash(h, 6)));
      const float phase = 40.0f * Unit(Hash(h, 7));
      const Vector3 at = {from.x + puff * std::cos(turn) + gust.x * drift +
                              0.12f * std::sin(clock_ * 2.1f + phase),
                          from.y + 0.8f * t - 0.3f * t * t,
                          from.z + puff * std::sin(turn) + gust.y * drift +
                              0.12f * std::cos(clock_ * 1.7f + phase)};
      Color own = GetColor(flakes_.colors(static_cast<int>(
          Hash(h, 8) % static_cast<uint32_t>(flakes_.colors_size()))));
      // Checked as a copy, since clang-tidy's unchecked-optional-access loses
      // track of a check on a field of the loop's burst.
      if (const std::optional<Color> theme = burst.theme) {
        // From a third darker to a third lighter than who they came from.
        const float shade = Unit(Hash(h, 9)) * 2.0f - 1.0f;
        own = shade < 0.0f ? ColorLerp(*theme, BLACK, -shade / 3.0f)
                           : ColorLerp(*theme, WHITE, shade / 3.0f);
      }
      const Color shaded =
          Shade({lit[0] * own.r / 255.0f, lit[1] * own.g / 255.0f,
                 lit[2] * own.b / 255.0f},
                own.a / 255.0f);
      const float hot = std::max(0.0f, 1.0f - t / 0.4f);
      const float fade = std::min({t / 0.15f, (life - t) / 0.6f, 1.0f}) *
                         AwayFromTheEye(at, camera.position);
      const Color color = Faded(ColorLerp(shaded, edge, hot), fade);
      const float glow = 1.0f + 2.5f * hot;
      if (flakes_.shape() == world::Flakes::LEAF) {
        const float spin = clock_ * (1.5f + 2.0f * Unit(Hash(h, 9))) + phase;
        const float flutter =
            0.15f + 0.35f * std::abs(std::cos(clock_ * 4.0f + phase));
        const Vector3 along =
            Vector3Add(Vector3Scale(right, size * std::cos(spin)),
                       Vector3Scale(up, size * std::sin(spin)));
        const Vector3 across =
            Vector3Add(Vector3Scale(right, -size * flutter * std::sin(spin)),
                       Vector3Scale(up, size * flutter * std::cos(spin)));
        Quad({Vector3Add(at, along), Vector3Add(at, across),
              Vector3Subtract(at, along), Vector3Subtract(at, across)},
             color, glow);
      } else if (flakes_.shape() == world::Flakes::DUST) {
        Glow(at, size * (1.0f + 1.5f * t), camera.position, right, up, color,
             glow);
      } else {
        Facing(at, size * (0.6f + 0.4f * std::sin(clock_ * 2.7f + phase)),
               right, up, color, glow);
      }
    }
  }
  rlEnd();
  EndBlendMode();
  EndShaderMode();
  rlEnableDepthMask();
  rlEnableBackfaceCulling();
}

}  // namespace nanommo
