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
#include "client/render/style.h"
#include "client/scenery/daylight.h"
#include "client/scenery/sea.h"
#include "common/content/world.h"

namespace nanommo {

namespace {

struct Fall {
  int count;
  /// In meters across.
  float box;
  /// In meters from the ground up.
  float height;
  /// In m/s.
  float speed;
  /// In meters from side to side.
  float sway;
  uint32_t salt;
};

constexpr Fall kRain = {.count = 3200,
                        .box = 38.0f,
                        .height = 20.0f,
                        .speed = 10.0f,
                        .sway = 0.0f,
                        .salt = 11};
constexpr Fall kSnow = {.count = 3200,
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

// In meters in front of the camera.
constexpr float kAhead = 12.0f;

// In seconds.
constexpr float kSplash = 0.3f;
constexpr float kSparks = 0.45f;

struct Swarm {
  /// In meters along a side.
  float cell;
  /// In meters.
  float reach;
  /// The share of the cells that have one, at the most.
  float density;
  uint32_t salt;
};

constexpr Swarm kWisps = {
    .cell = 6.0f, .reach = 55.0f, .density = 0.5f, .salt = 59};
constexpr Swarm kSparksOffLava = {
    .cell = 3.0f, .reach = 50.0f, .density = 0.3f, .salt = 61};

constexpr float kRelease = 1.0f;
constexpr float kFlakeLife = 2.4f;
constexpr float kHeartLife = 1.5f;
// In seconds, how long one that gathers flies, and in meters, from how far.
constexpr float kFlight = 0.9f;
constexpr float kFlownIn = 1.6f;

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

float Unit(uint32_t h) {
  return static_cast<float>(h >> 8) * (1.0f / 16777216.0f);
}

float Wrap(float v, float size) { return v - size * std::floor(v / size); }

float InBox(float world, float middle, float box) {
  const float low = middle - box / 2.0f;
  return low + Wrap(world - low, box);
}

// Of the current projection and view, for small things in the air.
class InView {
 public:
  explicit InView(const Camera3D& camera)
      : eye_(camera.position),
        ahead_(
            Vector3Normalize(Vector3Subtract(camera.target, camera.position))),
        right_(Vector3Normalize(Vector3CrossProduct(ahead_, camera.up))),
        up_(Vector3CrossProduct(right_, ahead_)) {
    const Matrix projection = rlGetMatrixProjection();
    // An orthographic one has all in view.
    if (camera.projection == CAMERA_PERSPECTIVE && projection.m0 != 0.0f &&
        projection.m5 != 0.0f) {
      across_ = 1.0f / std::abs(projection.m0);
      high_ = 1.0f / std::abs(projection.m5);
    }
  }

  bool operator()(Vector3 at) const {
    if (across_ <= 0.0f) {
      return true;
    }
    // Meters past each edge.
    constexpr float kSpare = 1.0f;
    const Vector3 there = Vector3Subtract(at, eye_);
    const float away = Vector3DotProduct(there, ahead_);
    return away > -kSpare &&
           std::abs(Vector3DotProduct(there, right_)) <
               across_ * away + kSpare &&
           std::abs(Vector3DotProduct(there, up_)) < high_ * away + kSpare;
  }

 private:
  Vector3 eye_;
  Vector3 ahead_;
  Vector3 right_;
  Vector3 up_;
  float across_ = 0.0f;
  float high_ = 0.0f;
};

struct Spot {
  Vector3 at;
  /// Of the drop before, until its splash and sparks are over.
  Landing landed;
  float since;
  Landing lands;
};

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

// See LandingAt() for `from`.
Spot Falling(const Fall& fall, int i, float clock, Vector3 middle, float from,
             Vector2 wind, const Terrain& terrain, float snow_line) {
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
    return LandingAt(terrain, x, z, from, snow_line);
  };
  const Landing lands = landing(k);
  const Vector2 gust = Gust(wind, clock, lands.at);
  const float left = (1.0f - age) * period;
  const float phase = Unit(Hash(h, 3)) * 40.0f;
  const float sway = fall.sway * std::sin(clock * 1.3f + phase);
  const float sway_z = fall.sway * std::cos(clock * 1.1f + phase);
  return {.at = {lands.at.x - gust.x * left + sway,
                 lands.at.y + (1.0f - age) * fall.height,
                 lands.at.z - gust.y * left + sway_z},
          .landed = age * period < std::max(kSplash, kSparks)
                        ? landing(k - 1.0f)
                        : Landing(),
          .since = age * period,
          .lands = lands};
}

// The glow goes in the texture's u.
void Corner(Vector3 at, Color color, float glow) {
  rlColor4ub(color.r, color.g, color.b, color.a);
  rlTexCoord2f(glow, 0.0f);
  rlVertex3f(at.x, at.y, at.z);
}

void Quad(const std::array<Vector3, 4>& corners, Color color, float glow) {
  for (const int i : {0, 1, 2, 0, 2, 3}) {
    Corner(corners[i], color, glow);
  }
}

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

struct RainLook {
  /// Meters.
  float length;
  float width;
  float alpha;
  /// Alpha of the upper end relative to the lower.
  float tail;
  /// Of the drops that fall.
  float share = 1.0f;
};

RainLook LookOf(RainStrokes strokes) {
  switch (strokes) {
    case RainStrokes::kFlat:
      return {.length = 1.1f, .width = 0.034f, .alpha = 0.7f, .tail = 0.35f};
    case RainStrokes::kCarved:
      return {.length = 1.5f,
              .width = 0.021f,
              .alpha = 0.6f,
              .tail = 0.6f,
              .share = 0.7f};
  }
}

// What falls past the lens fades away between 4 and 1.5 m.
float AwayFromTheEye(Vector3 at, Vector3 eye) {
  return std::clamp((Vector3Distance(at, eye) - 1.5f) / 2.5f, 0.0f, 1.0f);
}

Color Faded(Color color, float by) {
  color.a = static_cast<unsigned char>(static_cast<float>(color.a) * by);
  return color;
}

void Glow(Vector3 at, float radius, Vector3 eye, Vector3 right, Vector3 up,
          Color color, float glow) {
  const float near =
      std::clamp((Vector3Distance(at, eye) - 1.2f) / 1.8f, 0.0f, 1.0f);
  if (near <= 0.0f) {
    return;
  }
  glow *= near;
  // A small bright middle in a wide faint edge, which looks round up close.
  constexpr int kSides = 10;
  constexpr float kMiddle = 0.4f;
  const Color edge = {color.r, color.g, color.b, 0};
  const Color faint = {color.r, color.g, color.b,
                       static_cast<unsigned char>(0.22f * color.a)};
  const auto rim = [&](int k, float share) {
    const float turn = 2.0f * PI * static_cast<float>(k) / kSides;
    return at + Vector3Scale(right, share * radius * std::cos(turn)) +
           Vector3Scale(up, share * radius * std::sin(turn));
  };
  for (int i = 0; i < kSides; ++i) {
    Corner(at, color, glow);
    Corner(rim(i, kMiddle), faint, glow);
    Corner(rim(i + 1, kMiddle), faint, glow);
    Corner(rim(i, kMiddle), faint, glow);
    Corner(rim(i, 1.0f), edge, glow);
    Corner(rim(i + 1, 1.0f), edge, glow);
    Corner(rim(i, kMiddle), faint, glow);
    Corner(rim(i + 1, 1.0f), edge, glow);
    Corner(rim(i + 1, kMiddle), faint, glow);
  }
}

void Facing(Vector3 at, float half, Vector3 right, Vector3 up, Color color,
            float glow) {
  const Vector3 r = Vector3Scale(right, half);
  const Vector3 u = Vector3Scale(up, half);
  Quad({Vector3Add(Vector3Add(at, r), u), Vector3Add(Vector3Subtract(at, r), u),
        Vector3Subtract(Vector3Subtract(at, r), u),
        Vector3Subtract(Vector3Add(at, r), u)},
       color, glow);
}

void HeartShape(Vector3 at, float half, Vector3 right, Vector3 up,
                Color color) {
  constexpr int kSides = 20;
  const auto rim = [&](int k) {
    const float turn = 2.0f * PI * static_cast<float>(k) / kSides;
    const float x = std::pow(std::sin(turn), 3.0f);
    const float y = (13.0f * std::cos(turn) - 5.0f * std::cos(2.0f * turn) -
                     2.0f * std::cos(3.0f * turn) - std::cos(4.0f * turn)) /
                    16.0f;
    return Vector3Add(at, Vector3Add(Vector3Scale(right, half * x),
                                     Vector3Scale(up, half * y)));
  };
  for (int k = 0; k < kSides; ++k) {
    Corner(at, color, 1.0f);
    Corner(rim(k), color, 1.0f);
    Corner(rim(k + 1), color, 1.0f);
  }
}

// Hexagon.
void Flake(Vector3 at, float half, Vector3 right, Vector3 up, Color color,
           float glow) {
  const auto corner = [&](float across, float high) {
    return Vector3Add(at, Vector3Add(Vector3Scale(right, half * across),
                                     Vector3Scale(up, half * high)));
  };
  constexpr float kSide = 0.87f;
  const Vector3 top = corner(0.0f, 1.0f);
  const Vector3 bottom = corner(0.0f, -1.0f);
  Quad({top, corner(-kSide, 0.5f), corner(-kSide, -0.5f), bottom}, color, glow);
  Quad({bottom, corner(kSide, -0.5f), corner(kSide, 0.5f), top}, color, glow);
}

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

bool FallAlike(protocol::Weather a, protocol::Weather b) {
  const auto wet = [](protocol::Weather w) {
    return w == protocol::WEATHER_RAIN || w == protocol::WEATHER_STORM;
  };
  return a == b || (wet(a) && wet(b));
}

}  // namespace

Landing LandingAt(const Terrain& terrain, float x, float z, float from,
                  float snow_line) {
  // Meters.
  constexpr float kDrop = 15.0f;
  const float top = std::max(terrain.Top(x, z, from), Terrain::kSeaLevel);
  const float low = from - kDrop;
  return {.at = {x, std::max(top, low), z},
          .snows = snow_line <= Belts::kEverywhere ||
                   (top > snow_line &&
                    !terrain.OnSkyIsland(terrain.Under(x, top, z))),
          .hits = top >= low};
}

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
  snow_line_ = BeltsOf(land).snow;
  winter_ = BiomeOf(land).has_winter();
  flakes_ = BiomeOf(land).flakes();
  motes_ = BiomeOf(land).motes();
  const Liquid sea = LookOf(land).sea;
  bubbles_ = sea.bubbles;
  spit_ = {sea.seam.r, sea.seam.g, sea.seam.b, 255};
  spray_ = sea.edge;
  molten_ = sea.plate > 0.0f;
  plunges_.clear();
}

void Weather::Clear() {
  bursts_.clear();
  hearts_.clear();
}

void Weather::Scatter(Vector3 at, float radius, float height,
                      std::optional<Color> theme, float share) {
  bursts_.push_back({.at = at,
                     .radius = radius,
                     .height = height,
                     .start = clock_,
                     .seed = Hash(seed_, ++scattered_),
                     .theme = theme,
                     .share = share});
}

void Weather::Gather(Vector3 at, float radius, float height,
                     std::optional<Color> theme) {
  Scatter(at, radius, height, theme);
  bursts_.back().gathers = true;
}

void Weather::Heart(Vector3 at) {
  hearts_.push_back(
      {.at = at, .start = clock_, .seed = Hash(seed_, ++scattered_)});
}

void Weather::Update(float seconds, const protocol::Sky& sky, bool on,
                     const Camera3D& camera) {
  clock_ += seconds;
  sky_ = sky;
  on_ = on;
  std::erase_if(bursts_, [this](const Burst& burst) {
    return clock_ - burst.start > kRelease + kFlakeLife;
  });
  std::erase_if(hearts_, [this](const Rising& heart) {
    return clock_ - heart.start > kHeartLife;
  });

  // Rain soaks the ground over a minute or so, and the sun dries it slower.
  const bool raining = on && !winter_ && climate_ == world::CLIMATE_TEMPERATE &&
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

  if (!on || winter_ || !terrain_ || climate_ != world::CLIMATE_TEMPERATE ||
      sky.weather() != protocol::WEATHER_STORM || sky.strength() < 0.25f) {
    return;
  }
  next_bolt_ -= seconds;
  if (next_bolt_ > 0.0f) {
    return;
  }
  const uint32_t h = Hash(seed_, ++bolts_struck_);
  const Vector3 ahead = Vector3Subtract(camera.target, camera.position);
  const float wide = Unit(Hash(h, 3)) < 0.7f ? 0.7f : 2.4f;
  const float turn = std::atan2(ahead.z, ahead.x) + wide * (Unit(h) - 0.5f);
  const float away = 110.0f + 230.0f * Unit(Hash(h, 1));
  const float x = camera.position.x + away * std::cos(turn);
  const float z = camera.position.z + away * std::sin(turn);
  const float ground =
      std::max(terrain_->Top(x, z, camera.target.y), Terrain::kSeaLevel);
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
  next_bolt_ = (5.0f + 11.0f * Unit(Hash(h, 2))) / (0.5f + sky.strength());
}

float Weather::StrikeLight() const {
  const float since = clock_ - strike_.at;
  if (since < 0.0f || since > 0.45f) {
    return 0.0f;
  }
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

Vector3 Weather::StruckFrom(Vector3 at) const {
  if (strike_.points.empty()) {
    return {0.0f, 1.0f, 0.0f};
  }
  // The brightest is a third of the way down.
  return Vector3Normalize(strike_.points[strike_.points.size() / 3] - at);
}

std::vector<Bolt> Weather::TakeBolts() { return std::exchange(bolts_, {}); }

void Weather::Draw(const Camera3D& camera, const Atmosphere& atmosphere,
                   RainStrokes strokes) const {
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
  const Vector3 ahead = Vector3Subtract(camera.target, camera.position);
  const Vector3 level = Vector3Normalize({ahead.x, 0.0f, ahead.z});
  const Vector3 middle =
      Vector3Add(camera.position, Vector3Scale(level, kAhead));
  rlBegin(RL_TRIANGLES);
  if (on_) {
    DrawFalling(camera, atmosphere, terrain, middle, strokes);
    DrawSpouts(camera, atmosphere);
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
                          const Terrain& terrain, Vector3 middle,
                          RainStrokes strokes) const {
  const Vector2 wind = {sky_.wind_x(), sky_.wind_z()};
  const float strength = std::clamp(sky_.strength(), 0.0f, 1.0f);
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 right =
      Vector3Normalize(Vector3CrossProduct(forward, camera.up));
  const Vector3 up = Vector3CrossProduct(right, forward);
  std::array<float, 3> lit;
  for (int c = 0; c < 3; ++c) {
    lit[c] = 0.5f * atmosphere.sky[c] +
             0.45f * (atmosphere.ambient[c] + 0.6f * atmosphere.sunlight[c]);
  }
  const InView in_view(camera);
  const auto tinted = [&](std::array<float, 3> tint, float alpha) {
    return Shade({lit[0] * tint[0], lit[1] * tint[1], lit[2] * tint[2]}, alpha);
  };

  if (climate_ == world::CLIMATE_TEMPERATE &&
      (sky_.weather() == protocol::WEATHER_RAIN ||
       sky_.weather() == protocol::WEATHER_STORM)) {
    const bool storm = sky_.weather() == protocol::WEATHER_STORM;
    const RainLook look = LookOf(strokes);
    const int drops =
        winter_ ? 0 : static_cast<int>(kRain.count * strength * look.share);
    const Color drop =
        tinted({1.0f, 1.05f, 1.18f}, look.alpha * (storm ? 1.0f : 0.8f));
    const bool carved = strokes == RainStrokes::kCarved;
    const Color dark = Shade(InkOf(atmosphere, Ink::kKey), look.alpha);
    const Color pale = Shade(InkOf(atmosphere, Ink::kPaper), look.alpha);
    for (int i = 0; i < drops; ++i) {
      const Spot spot = Falling(kRain, i, clock_, middle, camera.target.y, wind,
                                terrain, snow_line_);
      if (spot.lands.snows) {
        continue;
      }
      if (in_view(spot.at)) {
        const Vector2 gust = Gust(wind, clock_, spot.lands.at);
        const Vector3 down = Vector3Normalize({gust.x, -kRain.speed, gust.y});
        const Vector3 tail =
            Vector3Subtract(spot.at, Vector3Scale(down, look.length));
        const Color own = !carved ? drop : i % 3 == 0 ? pale : dark;
        const Color seen = Faded(own, AwayFromTheEye(spot.at, camera.position));
        // A carved line keeps its weight on the screen from near to far.
        const float away = Vector3Distance(spot.at, camera.position);
        const float width =
            carved ? look.width * std::clamp(away / 14.0f, 0.3f, 1.6f)
                   : look.width;
        Streak(spot.at, tail, width, camera.position, seen,
               Faded(seen, look.tail), 1.0f);
      }
      if (spot.since < kSplash && spot.landed.hits && !spot.landed.snows) {
        const float t = spot.since / kSplash;
        const bool water = spot.landed.at.y <= Terrain::kSeaLevel + 0.001f;
        const float r = (water ? 0.08f : 0.04f) + (water ? 0.32f : 0.16f) * t;
        const float alpha = (water ? 0.5f : 0.32f) * (1.0f - t);
        Ring(spot.landed.at, r * 0.75f, r,
             carved ? Faded(pale, 1.6f * alpha)
                    : tinted({1.1f, 1.15f, 1.25f}, alpha));
      }
    }
    const bool cold = camera.target.y + kSnow.box > snow_line_;
    const int flakes = cold ? static_cast<int>(kSnow.count * strength) : 0;
    constexpr float kDimmest = 0.74f;
    const Color flake = Shade(
        {std::max(1.9f * lit[0], kDimmest), std::max(1.9f * lit[1], kDimmest),
         std::max(2.0f * lit[2], kDimmest)},
        0.94f);
    for (int i = 0; i < flakes; ++i) {
      const Spot spot = Falling(kSnow, i, clock_, middle, camera.target.y,
                                Vector2Scale(wind, 0.6f), terrain, snow_line_);
      if (!spot.lands.snows || !in_view(spot.at)) {
        continue;
      }
      const float share = std::fmod(0.618034f * static_cast<float>(i), 1.0f);
      Flake(spot.at, 0.02f + 0.032f * share * share, right, up,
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
      const Spot spot = Falling(kAsh, i, clock_, middle, camera.target.y,
                                Vector2Scale(wind, 0.8f), terrain, snow_line_);
      const float turn = 0.6f + 0.4f * std::sin(clock_ * 2.7f + i * 1.7f);
      Facing(spot.at, 0.045f * turn, right, up,
             Faded(flake, AwayFromTheEye(spot.at, camera.position)), 1.0f);
    }
  }
}

void Weather::DrawSpouts(const Camera3D& camera,
                         const Atmosphere& atmosphere) const {
  // They run on for a while after the rain.
  const float running = std::clamp(2.0f * wetness() - 0.6f, 0.0f, 1.0f);
  if (running <= 0.0f || climate_ != world::CLIMATE_TEMPERATE) {
    return;
  }
  constexpr int kLengths = 16;
  constexpr float kFall = 1.5f;
  constexpr float kOut = 1.7f;
  constexpr float kGravity = 9.8f;
  constexpr float kSeen = 90.0f;
  for (std::size_t s = 0; s < spouts_.size(); ++s) {
    const Ray& spout = spouts_[s];
    if (Vector3Distance(spout.position, camera.position) > kSeen) {
      continue;
    }
    const auto at = [&](float t) {
      return Vector3{spout.position.x + kOut * t * spout.direction.x,
                     spout.position.y - 0.5f * kGravity * t * t,
                     spout.position.z + kOut * t * spout.direction.z};
    };
    // Whole at the mouth, and more and more broken on its way down.
    const auto water = [&](float share) {
      const float fresh =
          clock_ / kFall - share + 0.37f * static_cast<float>(s);
      const float gaps = 0.5f + 0.3f * std::sin(43.0f * fresh) +
                         0.2f * std::sin(97.0f * fresh);
      return Shade({0.6f * atmosphere.sky[0] + 0.5f * atmosphere.ambient[0],
                    0.6f * atmosphere.sky[1] + 0.53f * atmosphere.ambient[1],
                    0.6f * atmosphere.sky[2] + 0.58f * atmosphere.ambient[2]},
                   running * 0.55f * (1.0f - share) *
                       (1.0f - 0.8f * std::sqrt(share) * gaps));
    };
    // Half its width across it, which two lengths share where they meet.
    const auto side = [&](float share) {
      const float t = kFall * share;
      const Vector3 down{kOut * spout.direction.x, -kGravity * t,
                         kOut * spout.direction.z};
      return Vector3Scale(Vector3Normalize(Vector3CrossProduct(
                              down, Vector3Subtract(camera.position, at(t)))),
                          0.03f + 0.06f * share);
    };
    for (int k = 0; k < kLengths; ++k) {
      const float from = static_cast<float>(k) / kLengths;
      const float to = static_cast<float>(k + 1) / kLengths;
      const Vector3 a = Vector3Add(at(kFall * from), side(from));
      const Vector3 b = Vector3Subtract(at(kFall * from), side(from));
      const Vector3 c = Vector3Subtract(at(kFall * to), side(to));
      const Vector3 d = Vector3Add(at(kFall * to), side(to));
      const Color high = water(from);
      const Color low = water(to);
      // Wound as Streak's are.
      Corner(d, low, 1.0f);
      Corner(c, low, 1.0f);
      Corner(b, high, 1.0f);
      Corner(d, low, 1.0f);
      Corner(b, high, 1.0f);
      Corner(a, high, 1.0f);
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
        draw(h, x, z, terrain.HeightUnder(x, middle.y + 1.0f, z));
      }
    }
  };

  if (climate_ == world::CLIMATE_UNDERGROUND) {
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
        const Spot spot = Falling(kEmbers, i, clock_, middle, camera.target.y,
                                  wind, terrain, snow_line_);
        const Vector3 tail = Vector3Subtract(spot.at, Vector3Scale(down, 1.3f));
        const float away = AwayFromTheEye(spot.at, camera.position);
        Streak(spot.at, tail, 0.09f, camera.position,
               Faded({255, 205, 120, 255}, away), {255, 80, 15, 0}, 4.5f);
        if (spot.since < kSparks && spot.landed.hits) {
          const float t = spot.since;
          const uint32_t h = Hash(static_cast<uint32_t>(i), 977u);
          if (spot.landed.at.y <= Terrain::kSeaLevel + 0.001f) {
            const float r = 0.15f + 0.9f * t / kSparks;
            Ring(spot.landed.at, r * 0.6f, r,
                 {255, 140, 40,
                  static_cast<unsigned char>(200 * (1.0f - t / kSparks))},
                 2.5f);
          }
          for (int s = 0; s < 4; ++s) {
            const float a = 2.0f * PI * (s + Unit(Hash(h, s))) / 4.0f;
            const Vector3 at = {
                spot.landed.at.x + std::cos(a) * 2.2f * t,
                spot.landed.at.y + 2.6f * t - 6.0f * t * t + 0.05f,
                spot.landed.at.z + std::sin(a) * 2.2f * t};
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
      // On the renderer's clock, which the sea's shader draws the bubbles by.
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
      if (at.y < plunge.at.y) {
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

std::vector<Weather::Mote> Weather::Motes(const Camera3D& camera,
                                          const Atmosphere& atmosphere) const {
  // In meters.
  constexpr float kBox = 26.0f;
  constexpr float kHigh = 6.0f;
  // Closer to the camera they'd be plain discs.
  constexpr float kNearest = 2.0f;
  constexpr uint32_t kSalt = 71;
  std::vector<Mote> motes;
  if (!terrain_ || motes_.colors().empty() || motes_.count() == 0) {
    return motes;
  }
  float thin = 1.0f;
  if (on_ && (sky_.weather() == protocol::WEATHER_RAIN ||
              sky_.weather() == protocol::WEATHER_STORM)) {
    thin = 1.0f - 0.85f * std::clamp(sky_.strength(), 0.0f, 1.0f);
  }
  const int count =
      static_cast<int>(std::lround(static_cast<float>(motes_.count()) * thin));
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 level = Vector3Normalize({forward.x, 0.0f, forward.z});
  const Vector3 middle =
      Vector3Add(camera.position, Vector3Scale(level, kBox / 4.0f));
  const Vector2 wind = {sky_.wind_x(), sky_.wind_z()};
  const float light =
      0.3f * atmosphere.sunlight[0] + 0.59f * atmosphere.sunlight[1] +
      0.11f * atmosphere.sunlight[2] +
      0.5f * (0.3f * atmosphere.ambient[0] + 0.59f * atmosphere.ambient[1] +
              0.11f * atmosphere.ambient[2]);
  const float by_day = motes_.glow() + motes_.shine() * light;
  const bool flies = motes_.night_colors_size() > 0;
  const float wander = motes_.wander();
  for (int i = 0; i < count; ++i) {
    const uint32_t h = Hash(static_cast<uint32_t>(i), kSalt);
    const float a = 40.0f * Unit(Hash(h, 1));
    const float b = 40.0f * Unit(Hash(h, 2));
    const float x = kBox * Unit(Hash(h, 3)) + 0.25f * wind.x * clock_ +
                    wander * std::sin(clock_ * 0.23f + a);
    const float z = kBox * Unit(Hash(h, 4)) + 0.25f * wind.y * clock_ +
                    wander * std::sin(clock_ * 0.19f + b);
    // They come out one after the other as it gets dark, and fly low.
    const bool fly =
        flies && Unit(Hash(h, 8)) < 1.4f * atmosphere.lamplight - 0.2f;
    const float high =
        Wrap(kHigh * Unit(Hash(h, 5)) + motes_.rise() * clock_ +
                 0.5f * wander * std::sin(clock_ * 0.31f + a + b),
             kHigh);
    const Vector3 at = {InBox(x, middle.x, kBox), 0.0f,
                        InBox(z, middle.z, kBox)};
    const float ground = std::max(terrain_->Top(at.x, at.z, camera.target.y),
                                  Terrain::kSeaLevel);
    const float side =
        std::max(std::abs(at.x - middle.x), std::abs(at.z - middle.z));
    const float fade =
        std::clamp((kBox / 2.0f - side) / (kBox / 8.0f), 0.0f, 1.0f) *
        std::clamp(std::min(high, kHigh - high) / 1.0f, 0.0f, 1.0f) *
        std::clamp(
            (std::hypot(at.x - camera.position.x, at.z - camera.position.z) -
             kNearest) /
                kNearest,
            0.0f, 1.0f);
    if (fade <= 0.0f) {
      continue;
    }
    const auto& colors = fly ? motes_.night_colors() : motes_.colors();
    const Color color = GetColor(colors[static_cast<int>(h % colors.size())]);
    const float beat = std::sin(clock_ * (1.0f + Unit(Hash(h, 6))) + a);
    // A firefly is dark for about a quarter of the time.
    const float twinkle =
        fly ? std::max(0.0f, 0.4f + 0.6f * beat) : 0.6f + 0.4f * beat;
    motes.push_back(
        {.at = {at.x, ground + 0.15f + (fly ? 0.4f : 1.0f) * high, at.z},
         .radius = (fly ? 1.1f : 0.5f) * motes_.size() *
                   (0.7f + 0.6f * Unit(Hash(h, 7))),
         .color = Faded(color, fade),
         .glow = (fly ? motes_.night_glow() : by_day) * twinkle});
  }
  return motes;
}

void Weather::Lights(const Camera3D& camera, const Atmosphere& atmosphere,
                     std::vector<PointLight>& lights) const {
  // In meters.
  constexpr float kReach = 2.6f;
  constexpr float kShine = 0.085f;
  if (motes_.night_colors().empty() || atmosphere.lamplight <= 0.0f) {
    return;
  }
  for (const Mote& mote : Motes(camera, atmosphere)) {
    const float shine = kShine * atmosphere.lamplight *
                        std::min(mote.glow, 2.0f) *
                        static_cast<float>(mote.color.a) / 255.0f;
    if (shine < 0.02f) {
      continue;
    }
    lights.push_back(
        {.at = mote.at,
         .color = {shine * static_cast<float>(mote.color.r) / 255.0f,
                   shine * static_cast<float>(mote.color.g) / 255.0f,
                   shine * static_cast<float>(mote.color.b) / 255.0f},
         .reach = kReach});
  }
}

void Weather::DrawMotes(const Camera3D& camera,
                        const Atmosphere& atmosphere) const {
  const std::vector<Mote> motes = Motes(camera, atmosphere);
  if (motes.empty()) {
    return;
  }
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 right =
      Vector3Normalize(Vector3CrossProduct(forward, camera.up));
  const Vector3 up = Vector3CrossProduct(right, forward);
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
  for (const Mote& mote : motes) {
    Glow(mote.at, mote.radius, camera.position, right, up, mote.color,
         mote.glow);
  }
  rlEnd();
  EndBlendMode();
  EndShaderMode();
  rlEnableDepthMask();
  rlEnableBackfaceCulling();
}

void Weather::DrawFlakes(const Camera3D& camera,
                         const Atmosphere& atmosphere) const {
  if ((bursts_.empty() || flakes_.colors().empty()) && hearts_.empty()) {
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
    if (flakes_.colors().empty()) {
      break;
    }
    const float age = clock_ - burst.start;
    const auto count = static_cast<uint32_t>(
        std::ceil(burst.share * static_cast<float>(flakes_.count())));
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t h = Hash(burst.seed, i);
      // One that gathers goes the way back, from the air to the body.
      const float t = burst.gathers
                          ? kFlight + 0.9f * kRelease * Unit(Hash(h, 1)) - age
                          : age - kRelease * Unit(Hash(h, 1));
      const float life = burst.gathers
                             ? kFlight
                             : kFlakeLife * (0.6f + 0.4f * Unit(Hash(h, 2)));
      if (t < 0.0f || t > life) {
        continue;
      }
      float turn = 2.0f * PI * Unit(Hash(h, 3));
      const float out = burst.radius * std::sqrt(Unit(Hash(h, 4)));
      const Vector3 from = {burst.at.x + out * std::cos(turn),
                            burst.at.y + burst.height * Unit(Hash(h, 5)),
                            burst.at.z + out * std::sin(turn)};
      const Vector2 gust = Gust(wind, clock_, from);
      const float puff = burst.gathers ? kFlownIn * std::pow(t / kFlight, 1.5f)
                                       : 0.6f * (1.0f - std::exp(-3.0f * t));
      const float drift =
          burst.gathers ? 0.0f : t * (0.4f + 0.6f * Unit(Hash(h, 6)));
      if (burst.gathers) {
        turn += 2.6f * t;
      }
      const float phase = 40.0f * Unit(Hash(h, 7));
      const Vector3 at = {from.x + puff * std::cos(turn) + gust.x * drift +
                              0.12f * std::sin(clock_ * 2.1f + phase),
                          from.y + 0.8f * t - 0.3f * t * t,
                          from.z + puff * std::sin(turn) + gust.y * drift +
                              0.12f * std::cos(clock_ * 1.7f + phase)};
      Color own = GetColor(flakes_.colors(static_cast<int>(
          Hash(h, 8) % static_cast<uint32_t>(flakes_.colors_size()))));
      // A copy, for clang-tidy's unchecked-optional-access.
      if (const std::optional<Color> theme = burst.theme) {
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
  if (!hearts_.empty()) {
    rlDrawRenderBatchActive();
    // They clear the frame's alpha, which hides the outlines behind them.
    rlColorMask(true, true, true, true);
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ZERO,
                              RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
    rlSetBlendMode(RL_BLEND_CUSTOM_SEPARATE);
    rlBegin(RL_TRIANGLES);
    DrawHearts(right, up, lit);
    rlEnd();
    rlDrawRenderBatchActive();
    rlColorMask(true, true, true, false);
    rlSetBlendMode(RL_BLEND_ALPHA);
  }
  EndShaderMode();
  rlEnableDepthMask();
  rlEnableBackfaceCulling();
}

void Weather::DrawHearts(Vector3 right, Vector3 up,
                         const std::array<float, 3>& lit) const {
  constexpr Color kRed{232, 62, 84, 255};
  constexpr Color kOutline{58, 16, 34, 255};
  // Meters.
  constexpr float kHalf = 0.12f;
  constexpr float kRises = 0.95f;
  const auto lit_by = [&lit](Color color) {
    return Shade({lit[0] * color.r / 255.0f, lit[1] * color.g / 255.0f,
                  lit[2] * color.b / 255.0f},
                 1.0f);
  };
  for (const Rising& heart : hearts_) {
    const float age = clock_ - heart.start;
    const float aside = 2.0f * Unit(Hash(heart.seed, 1)) - 1.0f;
    const float swing = 0.05f * std::sin(5.0f * age + 6.0f * aside);
    const Vector3 at = Vector3Add(
        heart.at, Vector3Add(Vector3Scale(right, 0.26f * aside + swing),
                             Vector3Scale(up, kRises * age / kHeartLife)));
    // Pops a quarter larger than it stays.
    const float pop =
        1.0f + 0.25f * std::max(0.0f, 1.0f - std::abs(age - 0.16f) / 0.14f);
    const float grown =
        pop * std::min({age / 0.16f, (kHeartLife - age) / 0.35f, 1.0f});
    const float half =
        kHalf * (0.75f + 0.5f * Unit(Hash(heart.seed, 2))) * grown;
    HeartShape(at, 1.22f * half, right, up, lit_by(kOutline));
    HeartShape(at, half, right, up, lit_by(kRed));
  }
}

}  // namespace nanommo
