#ifndef NANOMMO_CLIENT_ATMOSPHERE_H_
#define NANOMMO_CLIENT_ATMOSPHERE_H_

#include <raylib.h>

#include <array>

#include "common/terrain/lands.h"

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
  /// The clouds, where the sun's on them, and how many of the land's clouds
  /// are out, from none to all of them.
  std::array<float, 3> clouds;
  float cloudiness = 0.5f;
  /// How many of the stars show, from none in the day to all of them on a
  /// clear night.
  float stars = 0.0f;
  /// How wet the ground is after rain, from dry to soaked: darker, and
  /// shining where the light comes off it.
  float wetness = 0.0f;
};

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
};

/// How a land's rocks and boulders look, colour by colour.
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
  Stones stones;
};

constexpr Look kMeadows = {
    .atmosphere = {.sky = {0.6f, 0.77f, 0.92f},
                   .fog_near = 45.0f,
                   .fog_far = 150.0f,
                   .sun = {0.55f, 0.75f, 0.35f},
                   .sunlight = {0.75f, 0.68f, 0.55f},
                   .ambient = {0.4f, 0.44f, 0.52f},
                   .zenith = {0.3f, 0.5f, 0.84f},
                   .disc = {4.0f, 3.7f, 3.1f},
                   .disc_size = 3.0f,
                   .clouds = {1.0f, 1.0f, 1.0f},
                   .cloudiness = 0.55f},
    .sand = {214, 196, 140, 255},
    .grass = {106, 162, 70, 255},
    .rock = {128, 120, 112, 255},
    .snow = {238, 240, 245, 255},
    // Clear and turquoise over the sand, and deep blue further out.
    .sea = {.deep = {20, 70, 130, 240},
            .shallow = {35, 140, 160, 150},
            .edge = {245, 250, 252, 215},
            .height = 0.45f,
            .wavelength = 10.0f,
            .pace = 1.0f,
            .glint = 0.6f},
    .trees = WHITE,
    // Grey, with moss on their tops and earth at their feet.
    .stones = {.color = {128, 120, 112, 255},
               .top = {84, 118, 52, 255},
               .top_share = 0.6f,
               .foot = {98, 88, 72, 255},
               .foot_share = 0.35f},
};

constexpr Look kAshlands = {
    .atmosphere = {.sky = {0.46f, 0.22f, 0.13f},
                   .fog_near = 35.0f,
                   .fog_far = 130.0f,
                   .sun = {0.6f, 0.45f, -0.4f},
                   .sunlight = {1.0f, 0.55f, 0.3f},
                   .ambient = {0.36f, 0.28f, 0.28f},
                   // A red sun in the smoke, under clouds of ash.
                   .zenith = {0.22f, 0.1f, 0.08f},
                   .disc = {4.0f, 1.4f, 0.5f},
                   .disc_size = 5.0f,
                   .clouds = {0.42f, 0.33f, 0.3f},
                   .cloudiness = 0.8f},
    .sand = {60, 54, 52, 255},
    .grass = {124, 112, 104, 255},
    .rock = {84, 74, 72, 255},
    .snow = {196, 84, 40, 255},
    // Lava, thick and slow, which cools to a crust at the shore.
    .sea = {.deep = {255, 130, 30, 255},
            .shallow = {190, 60, 20, 255},
            .edge = {40, 24, 22, 255},
            .height = 0.3f,
            .wavelength = 12.0f,
            .pace = 0.25f,
            .emission = 0.35f},
    .trees = {58, 46, 42, 255},
    // Black glass, glossy where a face looks up, and red at the foot, over
    // the heat underneath.
    .stones = {.color = {30, 27, 30, 255},
               .top = {74, 74, 90, 255},
               .top_share = 0.45f,
               .foot = {150, 42, 18, 255},
               .foot_share = 0.45f},
};

constexpr Look kCrypt = {
    .atmosphere = {.sky = {0.13f, 0.11f, 0.18f},
                   .fog_near = 20.0f,
                   .fog_far = 90.0f,
                   .sun = {0.3f, 0.9f, 0.2f},
                   .sunlight = {0.45f, 0.42f, 0.6f},
                   .ambient = {0.26f, 0.24f, 0.32f},
                   // Night, with a pale moon in place of a sun.
                   .zenith = {0.04f, 0.03f, 0.08f},
                   .disc = {1.6f, 1.7f, 2.2f},
                   .disc_size = 2.5f,
                   .clouds = {0.24f, 0.22f, 0.3f},
                   .cloudiness = 0.35f},
    .sand = {70, 66, 74, 255},
    .grass = {88, 92, 84, 255},
    .rock = {104, 98, 112, 255},
    .snow = {150, 146, 160, 255},
    // A glowing green ooze.
    .sea = {.deep = {40, 200, 150, 255},
            .shallow = {30, 120, 90, 255},
            .edge = {150, 240, 190, 255},
            .height = 0.3f,
            .wavelength = 8.0f,
            .pace = 0.4f,
            .glint = 0.3f,
            .emission = 0.3f},
    .trees = {70, 64, 80, 255},
    // Cold, with a pale lichen.
    .stones = {.color = {104, 98, 112, 255},
               .top = {120, 140, 126, 255},
               .top_share = 0.3f,
               .foot = {70, 66, 74, 255},
               .foot_share = 0.35f},
};

// Trodden grass and dust under a bronze light, where the factions meet.
constexpr Look kCampus = {
    .atmosphere = {.sky = {0.8f, 0.68f, 0.5f},
                   .fog_near = 55.0f,
                   .fog_far = 170.0f,
                   .sun = {-0.5f, 0.6f, 0.45f},
                   .sunlight = {1.0f, 0.8f, 0.52f},
                   .ambient = {0.42f, 0.38f, 0.34f},
                   .zenith = {0.36f, 0.46f, 0.66f},
                   .disc = {4.0f, 3.2f, 2.2f},
                   .disc_size = 3.5f,
                   .clouds = {1.0f, 0.9f, 0.76f},
                   .cloudiness = 0.35f},
    .sand = {200, 172, 124, 255},
    .grass = {148, 150, 82, 255},
    .rock = {142, 118, 94, 255},
    .snow = {236, 228, 210, 255},
    .sea = {.deep = {40, 98, 138, 230},
            .shallow = {50, 150, 150, 90},
            .edge = {240, 236, 222, 215},
            .height = 0.4f,
            .wavelength = 10.0f,
            .pace = 1.0f,
            .glint = 0.6f},
    .trees = {206, 196, 160, 255},
    // Warm and dusty, with a dry lichen.
    .stones = {.color = {142, 118, 94, 255},
               .top = {168, 160, 104, 255},
               .top_share = 0.25f,
               .foot = {124, 104, 80, 255},
               .foot_share = 0.3f},
};

/// In the order of the lands.
constexpr std::array<Look, 4> kLooks = {kMeadows, kAshlands, kCrypt, kCampus};
static_assert(kLooks.size() == kLands.size(), "each land needs its look");

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_ATMOSPHERE_H_
