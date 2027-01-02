#ifndef NANOMMO_CLIENT_SCENERY_FIREWORKS_H_
#define NANOMMO_CLIENT_SCENERY_FIREWORKS_H_

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/strokes.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/territory.h"
#include "common/content/fireworks.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Launch of a shell.
struct Rocket {
  /// Name of a firework in data/fireworks.txtpb.
  std::string kind;
  Vector3 from{};
  Vector3 burst{};
  float size = 1.0f;
  /// Direction that a drawing faces. Radians from +z toward +x.
  float yaw = 0.0f;
  uint32_t seed = 0;
  /// Seconds since the launch.
  float age = 0.0f;
  /// By layer, in place of the content's.
  std::vector<Color> colors;
};

/// Shells and their stars, a function of the seconds since the launch, which
/// the game clock counts.
///
/// ```
///   Launch() --> shells_ --Update()--> age
///                   |
///                   +--Gather()--> strokes --Draw()--> reflection, frame
///                   +--Lights()--> GlowMap
///                   +--Shine()---> Atmosphere
///                   +--TakeReports()--> sound
/// ```
class Fireworks {
 public:
  explicit Fireworks(const fireworks::Fireworks& content);

  /// Null for an unknown name.
  const fireworks::Firework* Find(const std::string& name) const;

  /// False for an unknown kind.
  bool Launch(const Rocket& rocket);

  void Update(float seconds);

  void Clear() { shells_.clear(); }
  bool empty() const { return shells_.empty(); }

  /// Vertices of a frame. Without shells it needs no GL context.
  void Gather(const Camera3D& camera);
  void Draw(const Atmosphere& atmosphere);
  int triangles() const { return strokes_ ? strokes_->triangles() : 0; }

  /// Pools of light on the ground under the brightest bursts.
  void Lights(const Grounds& grounds, std::vector<PointLight>& lights) const;

  /// Light of the bursts on the sky, the clouds and the ground around `eye`.
  void Shine(Vector3 eye, Atmosphere& atmosphere) const;

  /// A launch or a burst, for the sound.
  struct Report {
    bool bursts = false;
    /// Whether sparkles follow.
    bool crackles = false;
    Vector3 at{};
    float size = 1.0f;
  };
  std::vector<Report> TakeReports() { return std::exchange(reports_, {}); }

 private:
  struct Shell {
    Rocket rocket;
    const fireworks::Firework* firework = nullptr;
    /// Directions of the stars, by layer.
    std::vector<std::vector<Vector3>> ways;
    /// Seconds until the last star is out.
    float lasts = 0.0f;
  };
  class Brush;

  static Color ColorOf(const Shell& shell, int layer);
  /// RGB of the burst's light now, black before and after.
  static std::array<float, 3> LightOf(const Shell& shell);

  std::map<std::string, fireworks::Firework> kinds_;
  std::vector<Shell> shells_;
  std::vector<Report> reports_;
  std::unique_ptr<Strokes> strokes_;
};

/// Offsets from the burst that the stars of a layer head for, for a radius of
/// 1, in the shell's axes with +z ahead.
std::vector<Vector3> WaysOf(const fireworks::Layer& layer, uint32_t seed);

/// Share of the way that a star has gone, in air that slows it.
float Spread(float age);

/// Offset of a star from the burst. `way` is in meters.
Vector3 StarAt(Vector3 way, float sinks, float age);

/// Height of a climbing shell, as a share of the burst's.
float Climbed(float share);

/// Brightness of a burst by the seconds since, [0, 1].
float Afterglow(float age, float lasts);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_FIREWORKS_H_
