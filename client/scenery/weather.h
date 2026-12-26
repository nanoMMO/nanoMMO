#ifndef NANOMMO_CLIENT_SCENERY_WEATHER_H_
#define NANOMMO_CLIENT_SCENERY_WEATHER_H_

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/scenery/atmosphere.h"
#include "client/scenery/falls.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

struct Bolt {
  Vector3 at;
};

/// In seconds.
inline constexpr float kWeatherEase = 8.0f;

/// What falls from the old weather stops before the new one's starts.
class SkyBlend {
 public:
  /// The first sky, and the first after Reset, is shown at once.
  void Update(float seconds, const protocol::Sky& sent);

  void Reset() { started_ = false; }

  /// At the strength it has left.
  const protocol::Sky& going() const { return going_; }
  /// At the strength it has reached, with the time of day and the wind.
  const protocol::Sky& coming() const { return coming_; }
  /// The one weather that falls and is heard now.
  const protocol::Sky& falling() const { return falling_; }

 private:
  bool started_ = false;
  protocol::Weather from_ = protocol::WEATHER_CLEAR;
  float from_strength_ = 0.0f;
  protocol::Weather to_ = protocol::WEATHER_CLEAR;
  float to_strength_ = 0.0f;
  /// From 0 as the weather turns to 1 once it has.
  float turned_ = 1.0f;
  float wind_x_ = 0.0f;
  float wind_z_ = 0.0f;
  protocol::Sky going_;
  protocol::Sky coming_;
  protocol::Sky falling_;
};

/// Drawing of raindrops. Solid, or long lines in the key and paper inks of the
/// land.
enum class RainStrokes { kFlat, kCarved };

/// Where rain, snow and ash fall to.
struct Landing {
  Vector3 at{};
  /// Whether it's cold enough for snow there.
  bool snows = false;
  /// False in the air over a drop, such as the edge of a floating island.
  bool hits = true;
};

/// `from` is the height of the place that the camera looks at. What falls ends
/// on the highest surface that shelters it (Terrain::Top()), or 15 m below it.
Landing LandingAt(const Terrain& terrain, float x, float z, float from,
                  float snow_line);

/// What falls and glows round the camera, worked out from the clock.
class Weather {
 public:
  Weather();
  ~Weather();

  Weather(const Weather&) = delete;
  Weather& operator=(const Weather&) = delete;

  void Reshade();

  /// Keeps what Scatter() and Heart() have sent off.
  void set_land(const Terrain& terrain, int land);
  /// Removes it.
  void Clear();
  void set_falls(std::vector<Plunge> plunges) { plunges_ = std::move(plunges); }

  /// Where water leaves a roof in the rain, and which way.
  void set_spouts(std::vector<Ray> spouts) { spouts_ = std::move(spouts); }

  /// A film's bolts strike in the same places with the same seed.
  void set_seed(uint32_t seed) { seed_ = seed; }

  void set_wetness(float wetness) { wetness_ = wetness; }

  /// With on false, the ground dries.
  void Update(float seconds, const protocol::Sky& sky, bool on,
              const Camera3D& camera);

  /// A burst of the biome's flakes, or of a share of them for something small.
  void Scatter(Vector3 at, float radius, float height,
               std::optional<Color> theme = std::nullopt, float share = 1.0f);
  /// The same flakes the other way, from the air round it into the body.
  void Gather(Vector3 at, float radius, float height,
              std::optional<Color> theme = std::nullopt);

  /// A heart that rises from there and is gone after a second or two.
  void Heart(Vector3 at);

  /// Draw it after what's solid and the sea, inside BeginMode3D.
  void Draw(const Camera3D& camera, const Atmosphere& atmosphere,
            RainStrokes strokes) const;

  /// From 0 to 1.
  float wetness() const { return wetness_.value_or(0.0f); }

  /// From 0 to 1, after a bolt.
  float flash() const;
  /// The way to the last bolt from there.
  Vector3 StruckFrom(Vector3 at) const;

  /// Adds those of the fireflies.
  void Lights(const Camera3D& camera, const Atmosphere& atmosphere,
              std::vector<PointLight>& lights) const;

  /// The bolts since the last call.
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
    bool gathers = false;
    float share = 1.0f;
  };

  struct Rising {
    Vector3 at;
    float start = 0.0f;
    uint32_t seed = 0;
  };

  void DrawFalling(const Camera3D& camera, const Atmosphere& atmosphere,
                   const Terrain& terrain, Vector3 middle,
                   RainStrokes strokes) const;
  void DrawGlows(const Camera3D& camera, const Terrain& terrain,
                 Vector3 middle) const;
  void DrawSpits(const Camera3D& camera, const Terrain& terrain,
                 Vector3 middle) const;
  void DrawSpouts(const Camera3D& camera, const Atmosphere& atmosphere) const;
  void DrawStrike(const Camera3D& camera) const;
  void DrawSpray(const Camera3D& camera, bool glowing) const;
  void DrawFlakes(const Camera3D& camera, const Atmosphere& atmosphere) const;
  void DrawHearts(Vector3 right, Vector3 up,
                  const std::array<float, 3>& lit) const;
  struct Mote {
    Vector3 at;
    float radius;
    Color color;
    float glow;
  };
  /// Round the camera.
  std::vector<Mote> Motes(const Camera3D& camera,
                          const Atmosphere& atmosphere) const;
  void DrawMotes(const Camera3D& camera, const Atmosphere& atmosphere) const;
  float StrikeLight() const;

  Shader shader_;
  std::optional<Terrain> terrain_;
  world::Climate climate_ = world::CLIMATE_CALM;
  /// Over which rain falls as snow, in meters.
  float snow_line_ = 0.0f;
  bool winter_ = false;
  uint32_t seed_ = 1;
  protocol::Sky sky_;
  bool on_ = true;
  float clock_ = 0.0f;
  /// Unset until the first sky, which starts the ground wet in rain.
  std::optional<float> wetness_;
  /// In seconds.
  float next_bolt_ = 3.0f;
  uint32_t bolts_struck_ = 0;
  Strike strike_;
  std::vector<Bolt> bolts_;
  world::Flakes flakes_;
  world::Motes motes_;
  float bubbles_ = 0.0f;
  Color spit_{};
  std::vector<Plunge> plunges_;
  std::vector<Ray> spouts_;
  Color spray_{};
  bool molten_ = false;
  std::vector<Burst> bursts_;
  std::vector<Rising> hearts_;
  uint32_t scattered_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_WEATHER_H_
