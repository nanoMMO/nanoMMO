#ifndef NANOMMO_CLIENT_SCENERY_ATMOSPHERE_H_
#define NANOMMO_CLIENT_SCENERY_ATMOSPHERE_H_

#include <array>
#include <cstdint>
#include <optional>

#include <raylib.h>
#include "google/protobuf/repeated_field.h"

#include "common/content/world.h"

namespace nanommo {

/// The sky and the light, which the shaders read each frame.
struct Atmosphere {
  /// At the horizon, which the fog fades into.
  std::array<float, 3> sky = {};
  /// In meters from the camera.
  float fog_near = 0.0f;
  float fog_far = 0.0f;
  std::array<float, 3> sun = {};
  /// Where the light comes from, when that isn't where the disc is.
  std::optional<std::array<float, 3>> light_from;
  std::array<float, 3> sunlight = {};
  std::array<float, 3> ambient = {};
  /// Overhead.
  std::array<float, 3> zenith = {};
  /// The color is past white, and the size is in degrees across.
  std::array<float, 3> disc = {};
  float disc_size = 2.5f;
  /// On the horizon, with swell as a multiple of the width overhead.
  std::array<float, 3> disc_low = {};
  float swell = 2.0f;
  float sky_glow = 1.0f;
  int rays = 0;
  float ray_glow = 0.0f;
  /// 0 for the sun and 1 for the moon, whose phase is new at 0 and full at 0.5.
  float moon = 0.0f;
  float moon_phase = 0.5f;
  float patches = 0.0f;
  /// The share of the land's clouds that are out.
  std::array<float, 3> clouds = {};
  float cloudiness = 0.5f;
  /// How far a ceiling of cloud has closed over the sky, from 0 to 1.
  float overcast = 0.0f;
  /// How dark rain makes the day, up to 0.5, and a storm, up to 1.
  float gloom = 0.0f;
  /// How far fog hides the sky low over the horizon, from 0 to 1.
  float veil = 0.0f;
  float stars = 0.0f;
  /// On the clouds from below, by a low sun or by lava.
  std::array<float, 3> under = {};
  /// Low on the curtains and at their tops, with a strength of 0 for none.
  std::array<float, 3> aurora_low = {};
  std::array<float, 3> aurora_high = {};
  float aurora = 0.0f;
  float rainbow = 0.0f;
  /// How hard it rains, from 0 to 1.
  float raining = 0.0f;
  /// The color of the snow on the leaves, and the share of them under it.
  std::array<float, 4> snowed = {};
  /// The light of a bolt, and the way to it.
  float flash = 0.0f;
  std::array<float, 3> strike = {0.0f, 1.0f, 0.0f};
  /// How far the lamps and the windows are lit, from 0 to 1.
  float lamplight = 0.0f;
  /// The share of the light of lamps, fires and spells that a surface gets.
  std::array<float, 3> near_share{1.0f, 1.0f, 1.0f};
  /// How far sun and shade are apart under broken clouds, from 0 to 1.
  float pools = 0.0f;
  /// From 0 by day to 1 at night.
  float darkness = 0.0f;
  /// From dry at 0 to soaked at 1.
  float wetness = 0.0f;
  /// A print's colors at this hour and those that the land's are matched to, in
  /// the order of Ink in client/render/style.h, with `inked` at 0 for a land
  /// without them.
  std::array<std::array<float, 3>, 8> inks = {};
  std::array<std::array<float, 3>, 8> inks_by_day = {};
  float inked = 0.0f;
  std::array<float, 3> sky_tint = {1.0f, 1.0f, 1.0f};
  std::array<float, 3> ground_tint = {1.0f, 1.0f, 1.0f};
  std::array<float, 3> bounce = {};
  /// The height over the sea at which it thins out to a third, in meters.
  float haze = 0.0f;
  float haze_height = 4.0f;
  /// How far short of white a color still blooms.
  float bloom = 0.25f;
  float soft_bloom = 0.0f;
  float bloom_reach = 1.0f;
  std::array<float, 3> sea_glow = {};
  std::array<float, 3> lift = {0.0f, 0.0f, 0.0f};
  std::array<float, 3> gamma = {1.0f, 1.0f, 1.0f};
  std::array<float, 3> gain = {1.0f, 1.0f, 1.0f};
  float vibrance = 0.0f;
  float contrast = 0.0f;
};

/// With a fog that is full by `sight` meters, and nearer in step with it.
Atmosphere Nearer(Atmosphere atmosphere, float sight);

/// A light such as a campfire's, with the reach in meters.
struct PointLight {
  Vector3 at;
  std::array<float, 3> color;
  float reach;
  /// Whether the land's meshes have it in them, which leaves it to the figures.
  bool painted = false;
  /// Whether plants and grass stay as they are too.
  bool figures_alone = false;
  /// Which of GlowMap's sights it has, or 0 for all round.
  int sight = 0;
};

struct Liquid {
  /// The alpha is how much of the ground it hides.
  Color deep;
  /// The alpha is what it hides at the water's edge.
  Color shallow;
  /// Foam on water, or a crust on lava.
  Color edge;
  /// In meters, from the still surface to the top of a wave.
  float height = 0.0f;
  /// In meters, of the longest of the three waves.
  float wavelength = 10.0f;
  /// 1 is as fast as water's.
  float pace = 1.0f;
  float glint = 0.0f;
  /// At 1, it's as bright as a face turned to a white sun.
  float emission = 0.0f;
  /// The plates that float on lava or ooze, in meters across, or 0 for none.
  Color crust = {};
  float plate = 0.0f;
  /// In meters wide, with the glow past white above 1.
  Color seam = {};
  float seam_glow = 0.0f;
  float seam_width = 0.0f;
  /// In meters a second.
  float drift = 0.0f;
  float bubbles = 0.0f;
  float haze = 0.0f;
};

struct Stones {
  Color color;
  Color top;
  float top_share = 0.0f;
  Color foot;
  float foot_share = 0.0f;
};

/// A land's colors.
/// In meters over the sea, where rock takes over from grass, and snow from
/// rock.
struct Belts {
  /// A `snow` for land, water and sky islands alike.
  static constexpr float kEverywhere = -1000.0f;

  float rock = 12.0f;
  float snow = 40.0f;
};

struct Look {
  Atmosphere atmosphere;
  Color sand;
  Color grass;
  Color rock;
  Color snow;
  Liquid sea;
  Color trees;
  Belts belts = {};
};

/// `paper` replaces the paper ink, unless it's empty.
Atmosphere AtmosphereOf(const world::Sky& sky,
                        const google::protobuf::RepeatedField<float>& paper);

/// The sky by day, with the hues that the land's colors are matched to.
Atmosphere DayOf(const world::Biome& biome);

/// The land is a place in Lands().
Look LookOf(int land);
Belts BeltsOf(int land);

/// Of level ground, which is grass, or snow in winter.
Color LevelColor(const Look& look);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_ATMOSPHERE_H_
