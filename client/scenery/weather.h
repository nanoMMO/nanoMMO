#ifndef NANOMMO_CLIENT_SCENERY_WEATHER_H_
#define NANOMMO_CLIENT_SCENERY_WEATHER_H_

#include <raylib.h>

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "client/scenery/atmosphere.h"
#include "client/scenery/falls.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Where a bolt of lightning struck, for its thunder to come from.
struct Bolt {
  Vector3 at;
};

/// How long the shown weather takes to turn from one weather into the next,
/// or across the whole of its strength, in seconds.
inline constexpr float kWeatherEase = 8.0f;

/// The weather as it's shown, which eases from what it was into what the
/// server last sent, whether a game master or the server's own clock turned
/// it. The clouds, the fog and the light cross from the one going to the one
/// coming over kWeatherEase seconds, while what falls from the one going thins
/// out over the first half of that before what falls from the one coming
/// starts in the second. Rain and a storm fall alike, and cross all the way.
class SkyBlend {
 public:
  /// Moves on by the seconds towards the sky that was sent. The first sky,
  /// and the first after Reset, is shown at once.
  void Update(float seconds, const protocol::Sky& sent);

  /// Shows the next sky at once, as on coming into a land.
  void Reset() { started_ = false; }

  /// The weather that's leaving, at the strength it has left in the sky.
  const protocol::Sky& going() const { return going_; }
  /// The weather that's coming, at the strength it has reached in the sky,
  /// with the time of day and the eased wind, as going() has too.
  const protocol::Sky& coming() const { return coming_; }
  /// One weather at a time, as it falls and as it's heard.
  const protocol::Sky& falling() const { return falling_; }

 private:
  bool started_ = false;
  protocol::Weather from_ = protocol::WEATHER_CLEAR;
  float from_strength_ = 0.0f;
  protocol::Weather to_ = protocol::WEATHER_CLEAR;
  float to_strength_ = 0.0f;
  /// From 0, as the weather turns, to 1, once it has.
  float turned_ = 1.0f;
  float wind_x_ = 0.0f;
  float wind_z_ = 0.0f;
  protocol::Sky going_;
  protocol::Sky coming_;
  protocol::Sky falling_;
};

/// Rain, snow, embers, glows in the dark and lightning, drawn round the camera
/// from the server's sky, and the motes of the land's biome that drift in the
/// air in all weathers. Drops, flakes and embers are worked out from the
/// clock alone, keeping no state between frames.
class Weather {
 public:
  Weather();
  ~Weather();

  Weather(const Weather&) = delete;
  Weather& operator=(const Weather&) = delete;

  void Reshade();

  /// The land's ground, which what falls lands on, and its place in Lands(),
  /// whose biome's climate says what falls there and what glows.
  void set_land(const Terrain& terrain, int land);
  /// Where the land's falls land in their pools, which throw up spray, or
  /// embers from lava, whatever the weather.
  void set_falls(std::vector<Plunge> plunges) { plunges_ = std::move(plunges); }

  /// Where the lightning strikes and how often comes from this, so that a
  /// film's bolts strike where they did the last time.
  void set_seed(uint32_t seed) { seed_ = seed; }

  /// As soaked as this to start with, rather than as wet as the weather
  /// would make it: for a film that starts after the rain.
  void set_wetness(float wetness) { wetness_ = wetness; }

  /// Moves on by the seconds, under the sky, around the camera. Off, nothing
  /// falls or glows, and the ground dries.
  void Update(float seconds, const protocol::Sky& sky, bool on,
              const Camera3D& camera);

  /// Throws off a burst of the land's flakes, in the colours of who they come
  /// from where `theme` gives one, lighter and darker by the flake.
  void Scatter(Vector3 at, float radius, float height,
               std::optional<Color> theme = std::nullopt);

  /// Inside BeginMode3D, after what's solid and the sea, as it's all
  /// see-through.
  void Draw(const Camera3D& camera, const Atmosphere& atmosphere) const;

  /// From dry to soaked, which rain makes it, and the sun dries.
  float wetness() const { return wetness_.value_or(0.0f); }

  /// How bright the sky is from a bolt that's just struck, from 0 to 1.
  float flash() const;

  /// The bolts that struck since the last time, once each.
  std::vector<Bolt> TakeBolts();

 private:
  struct Strike {
    std::vector<Vector3> points;
    std::vector<Vector3> branch;
    float at = -10.0f;
    float near = 1.0f;
  };

  struct Burst {
    Vector3 at;
    float radius = 0.0f;
    float height = 0.0f;
    float start = 0.0f;
    uint32_t seed = 0;
    std::optional<Color> theme;
  };

  void DrawFalling(const Camera3D& camera, const Atmosphere& atmosphere,
                   const Terrain& terrain, Vector3 middle) const;
  void DrawGlows(const Camera3D& camera, const Terrain& terrain,
                 Vector3 middle) const;
  /// The sparks the bubbles on lava or ooze spit as they burst.
  void DrawSpits(const Camera3D& camera, const Terrain& terrain,
                 Vector3 middle) const;
  void DrawStrike(const Camera3D& camera) const;
  /// What the falls throw up where they land, drops and mist off water, and
  /// glowing sparks off lava or ooze, in the pass that blends as they do.
  void DrawSpray(const Camera3D& camera, bool glowing) const;
  void DrawFlakes(const Camera3D& camera, const Atmosphere& atmosphere) const;
  /// The motes, such as pollen, sparks or dust, which catch the light and
  /// thin out in rain and snow.
  void DrawMotes(const Camera3D& camera, const Atmosphere& atmosphere) const;
  float StrikeLight() const;

  Shader shader_;
  std::optional<Terrain> terrain_;
  /// What the land's biome does with its weather.
  world::Climate climate_ = world::CLIMATE_CALM;
  uint32_t seed_ = 1;
  protocol::Sky sky_;
  bool on_ = true;
  /// The seconds the weather's moved on by, which everything falls by.
  float clock_ = 0.0f;
  /// Unset until the first sky, so that rain we come into is already wet.
  std::optional<float> wetness_;
  /// Until the next bolt, in seconds.
  float next_bolt_ = 3.0f;
  uint32_t bolts_struck_ = 0;
  Strike strike_;
  std::vector<Bolt> bolts_;
  world::Flakes flakes_;
  world::Motes motes_;
  /// The share of the sea's spots that bubble, and the colour of the sparks
  /// a bubble spits as it bursts, from the land's look.
  float bubbles_ = 0.0f;
  Color spit_{};
  /// Where the falls land, and the colour of the spray off water.
  std::vector<Plunge> plunges_;
  Color spray_{};
  bool molten_ = false;
  std::vector<Burst> bursts_;
  uint32_t scattered_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_WEATHER_H_
