#ifndef NANOMMO_CLIENT_SCENERY_ATMOSPHERE_H_
#define NANOMMO_CLIENT_SCENERY_ATMOSPHERE_H_

#include <raylib.h>

#include <array>
#include <cstdint>

#include "common/content/world.h"

namespace nanommo {

/// The sky and the light, which the shaders read each frame.
struct Atmosphere {
  /// The background, which the fog fades into.
  std::array<float, 3> sky;
  /// In metres from the camera: the fog starts at the first, and hides
  /// everything past the second.
  float fog_near;
  float fog_far;
  /// Towards the sun.
  std::array<float, 3> sun;
  /// What the sun adds to a face that's turned to it.
  std::array<float, 3> sunlight;
  /// What a face gets even when it's turned away from the sun.
  std::array<float, 3> ambient;
  /// Overhead, where the sky is deepest. `sky` is its colour at the horizon,
  /// which the fog fades into.
  std::array<float, 3> zenith;
  /// The sun's disc, brighter than white so that the bloom spreads it, and
  /// how wide it looks across, in degrees.
  std::array<float, 3> disc;
  float disc_size = 2.5f;
  /// The disc's colour on the horizon, which `disc` turns into as it sinks,
  /// how many times as wide as overhead it is there, and how strongly the sky
  /// round it takes its colour then.
  std::array<float, 3> disc_low = {};
  float swell = 2.0f;
  float sky_glow = 1.0f;
  /// How many rays turn round the sun, and how bright they are.
  int rays = 0;
  float ray_glow = 0.0f;
  /// Whether the disc is the moon, from the sun at 0 to the moon at 1, how
  /// far through its nights it is, from new at 0 through full at 0.5, and how
  /// dark the patches on its face are.
  float moon = 0.0f;
  float moon_phase = 0.5f;
  float patches = 0.0f;
  /// The clouds, where the sun's on them, and how many of the land's clouds
  /// are out, from none to all of them.
  std::array<float, 3> clouds;
  float cloudiness = 0.5f;
  /// How many of the stars show, from none in the day to all of them on a
  /// clear night.
  float stars = 0.0f;
  /// How far the windows of the town's buildings are lit from inside, from
  /// none by day to all of them at night.
  float lamplight = 0.0f;
  /// How wet the ground is after rain, from dry to soaked: darker, and
  /// shining where the light comes off it.
  float wetness = 0.0f;
  /// What the ambient light takes from the sky on a face turned up and from
  /// the ground on a face turned down, and the sunlight the ground bounces up
  /// on top, which give shadows a colour of their own.
  std::array<float, 3> sky_tint = {1.0f, 1.0f, 1.0f};
  std::array<float, 3> ground_tint = {1.0f, 1.0f, 1.0f};
  std::array<float, 3> bounce = {};
  /// The light along the edges of figures, monsters and trees.
  std::array<float, 3> rim = {};
  /// The haze in hollows, from none, and how high over the sea it thins out
  /// to a third, in metres.
  float haze = 0.0f;
  float haze_height = 4.0f;
  /// How much of the bloom goes on the frame, how far short of white a colour
  /// still blooms, and how wide it spreads, where 1 is the bloom's own.
  float bloom = 0.25f;
  float soft_bloom = 0.0f;
  float bloom_reach = 1.0f;
  /// The light a glowing sea, such as lava, casts on what's low beside it.
  std::array<float, 3> sea_glow = {};
  /// The colour grade of the whole frame, which lifts the shadows, bends the
  /// middle tones and scales the whole, channel by channel.
  std::array<float, 3> lift = {0.0f, 0.0f, 0.0f};
  std::array<float, 3> gamma = {1.0f, 1.0f, 1.0f};
  std::array<float, 3> gain = {1.0f, 1.0f, 1.0f};
};

/// A light that falls on what's near it, such as a campfire's or a skill's
/// glow, out to `reach` metres.
struct PointLight {
  Vector3 at;
  std::array<float, 3> color;
  float reach;
};

/// How many of the point lights nearest the camera the world's shader takes.
inline constexpr int kPointLights = 8;

/// What a land's sea is made of: its colours, its waves and its light.
struct Liquid {
  /// Out where it's deep. Its alpha is how much of the ground it hides.
  Color deep;
  /// Where it's shallow, near the shore. Its alpha is how much of the ground
  /// it hides at the water's edge, and the deep colour's alpha takes over
  /// further out.
  Color shallow;
  /// Along the line where it meets the ground: foam on water, a crust on lava.
  Color edge;
  /// In metres, from the still surface to the top of a wave.
  float height = 0.0f;
  /// In metres, from the top of a wave to the next, of the longest of its
  /// three waves.
  float wavelength = 10.0f;
  /// How fast its waves go, where 1 is as fast as water's.
  float pace = 1.0f;
  /// How much of the sun and the sky it reflects to the eye, which also
  /// brings out the light the waves gather on the ground in the shallows.
  float glint = 0.0f;
  /// The light it gives off of its own, at a wave's middle height, added to
  /// the sun's, where 1 is as bright as a face turned to a white sun. The top
  /// of a wave gives off four times that, and the bottom none.
  float emission = 0.0f;
  /// Plates of crust that float on lava or ooze, their colour, with alpha as
  /// how much they hide, and how wide one is across in metres, none at 0.
  Color crust = {};
  float plate = 0.0f;
  /// The molten seams between the plates, how bright they glow, past white
  /// above 1, and how wide one is in metres.
  Color seam = {};
  float seam_glow = 0.0f;
  float seam_width = 0.0f;
  /// In metres a second, how fast the plates drift with the flow.
  float drift = 0.0f;
  /// The share of the spots where bubbles rise that swell and burst.
  float bubbles = 0.0f;
  /// How much the air over it shimmers with the heat, where 1 wobbles what's
  /// behind it by a few pixels.
  float haze = 0.0f;
};

/// How a land's rocks and boulders look, colour by colour, from its entry in
/// the world file (StonesOf).
struct Stones {
  /// Their own colour, which each face's is a little lighter or darker than.
  Color color;
  /// What grows or shines in patches on the faces that look up, such as moss,
  /// and how much of a face it covers, from none to all of it.
  Color top;
  float top_share = 0.0f;
  /// What their faces take on near the ground, such as earth, or the glow of
  /// lava under black rock, and how much.
  Color foot;
  float foot_share = 0.0f;
};

/// A land's colours: its atmosphere, and the colours that go into its meshes.
struct Look {
  Atmosphere atmosphere;
  Color sand;
  Color grass;
  Color rock;
  Color snow;
  Liquid sea;
  /// Multiplies the colours of the trees' faces.
  Color trees;
};

/// An atmosphere from a sky of the world file, with the defaults of what it
/// leaves out.
Atmosphere AtmosphereOf(const world::Sky& sky);

/// A colour of the world file, as 0xRRGGBBAA.
Color ColorOf(uint32_t rgba);

/// The look of the land, by its place in Lands(), from its biome in the world
/// file.
Look LookOf(int land);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_ATMOSPHERE_H_
