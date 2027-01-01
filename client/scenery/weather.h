#ifndef NANOMMO_CLIENT_SCENERY_WEATHER_H_
#define NANOMMO_CLIENT_SCENERY_WEATHER_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <vector>

#include <raylib.h>

#include "client/render/program.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/falls.h"
#include "client/scenery/territory.h"
#include "common/content/world.pb.h"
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

/// The landings of a weather's drops. Each is worked out once per fall, as the
/// surface under a place rarely moves.
class Landings {
 public:
  /// The landing of the drop `i` in its fall number `cycle`, from `lands` if it
  /// isn't kept. The one before is kept as well, for its splash. `from` is as
  /// LandingAt() takes it.
  Landing At(int i, int64_t cycle, float x, float z, float from,
             const std::function<Landing(float x, float z)>& lands);

  void clear() { kept_.clear(); }

 private:
  struct Kept {
    Landing landing;
    float from = std::numeric_limits<float>::infinity();
  };
  /// Two for each drop.
  std::vector<Kept> kept_;
};

/// What falls and glows round the camera, worked out from the clock.
class Weather {
 public:
  Weather();

  void Reshade();

  struct Land {
    /// Outlives the weather or its next set_lands().
    const Terrain* terrain = nullptr;
    /// Index into Lands().
    int land = 0;
    std::vector<Plunge> falls;
    /// Where water leaves a roof in the rain, and which way.
    std::vector<Ray> spouts;
  };
  /// Keeps what Scatter() and Heart() have sent off.
  void set_lands(std::vector<Land> lands);
  /// Removes it.
  void Clear();

  /// A film's bolts strike in the same places with the same seed.
  void set_seed(uint32_t seed) { seed_ = seed; }

  void set_wetness(float wetness) { wetness_ = wetness; }

  /// `land` is the one that `sky` is from. With on false, the ground dries.
  void Update(float seconds, const protocol::Sky& sky, int land, bool on,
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

  /// A land with what its content says of its weather.
  struct Air {
    Land own;
    world::Climate climate = world::CLIMATE_CALM;
    /// Over which rain falls as snow. Meters.
    float snow_line = 0.0f;
    bool winter = false;
    world::Motes motes;
    float bubbles = 0.0f;
    Color spit{};
    Color spray{};
    bool molten = false;
  };

  struct Burst {
    Vector3 at;
    /// Whose flakes it has.
    int land = 0;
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

  /// The land of a place. Null without lands.
  const Air* AirAt(float x, float z) const;
  /// The land that the weather is from. Null if it isn't among them.
  const Air* Falls() const;
  /// LandingAt() in the land of the place.
  Landing Lands(float x, float z, float from) const;

  void DrawFalling(const Camera3D& camera, const Atmosphere& atmosphere,
                   Vector3 middle, RainStrokes strokes) const;
  void DrawGlows(const Camera3D& camera, Vector3 middle) const;
  void DrawSpits(const Camera3D& camera, Vector3 middle) const;
  void DrawSpouts(const Camera3D& camera, const Atmosphere& atmosphere) const;
  void DrawStrike(const Camera3D& camera) const;
  /// Of the lands with lava, or of those with water.
  void DrawSpray(const Camera3D& camera, bool glowing) const;
  void DrawSpray(const Camera3D& camera, const Air& air) const;
  void DrawFlakes(const Camera3D& camera, const Atmosphere& atmosphere) const;
  void DrawHearts(Vector3 right, Vector3 up,
                  const std::array<float, 3>& lit) const;
  struct Mote {
    Vector3 at;
    float radius;
    Color color;
    float glow;
  };
  /// Round the camera. Lands that blend have a part of them each.
  std::vector<Mote> Motes(const Camera3D& camera,
                          const Atmosphere& atmosphere) const;
  /// Adds those of airs_[nth].
  void AddMotes(std::size_t nth, const Camera3D& camera,
                const Atmosphere& atmosphere, std::vector<Mote>& motes) const;
  void DrawMotes(const Camera3D& camera, const Atmosphere& atmosphere) const;
  float StrikeLight() const;

  Program program_;
  std::vector<Air> airs_;
  Grounds grounds_;
  /// Of sky_, an index into Lands().
  int land_ = 0;
  mutable Landings rain_;
  mutable Landings snow_;
  mutable Landings ash_;
  mutable Landings embers_;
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
  std::vector<Burst> bursts_;
  std::vector<Rising> hearts_;
  uint32_t scattered_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_WEATHER_H_
