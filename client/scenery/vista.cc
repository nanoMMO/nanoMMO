#include "client/scenery/vista.h"

#include <array>
#include <cstdint>
#include <string>

#include <raylib.h>

#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// Gives the worlds that nanoMMO's own servers run a land that suits them.
constexpr int kSuits = 1482;

constexpr std::array<Vista, 8> kVistas = {{
    // Ash under a low sun, with embers on the air.
    {.light = {255, 158, 58, 255},
     .low = {0.52f, 0.17f, 0.06f},
     .high = {0.10f, 0.03f, 0.08f},
     .sun = {0.030f, 0.112f, 0.023f, 0.42f},
     .sun_color = {1.25f, 0.62f, 0.22f},
     .far = {0.25f, 0.09f, 0.08f},
     .near = {0.055f, 0.022f, 0.035f},
     .ground = {0.10f, 0.04f, 0.04f},
     .ridges = {0.21f, 1.5f, 0.0f, 0.0f},
     .air = {0.35f, 0.0f, 0.0f, 0.7f},
     .flakes = {1.9f, 0.75f, 0.2f, -0.55f}},
    // Snow peaks over a frozen lake, under the northern lights.
    {.light = {96, 178, 255, 255},
     .low = {0.20f, 0.36f, 0.60f},
     .high = {0.008f, 0.02f, 0.10f},
     .sun = {-0.045f, 0.200f, 0.010f, 0.2f},
     .sun_color = {0.85f, 0.95f, 1.15f},
     .far = {0.10f, 0.17f, 0.31f},
     .near = {0.035f, 0.065f, 0.14f},
     .ground = {0.22f, 0.33f, 0.50f},
     .ridges = {0.23f, 1.2f, 0.42f, 0.0f},
     .air = {0.62f, 1.0f, 0.85f, 0.0f},
     .flakes = {0.75f, 0.85f, 1.0f, 0.42f}},
    // Spires in the mist, by moonlight.
    {.light = {166, 116, 255, 255},
     .low = {0.23f, 0.11f, 0.40f},
     .high = {0.015f, 0.006f, 0.06f},
     .sun = {0.030f, 0.150f, 0.020f, 0.4f},
     .sun_color = {0.95f, 0.82f, 1.2f},
     .far = {0.11f, 0.06f, 0.21f},
     .near = {0.022f, 0.014f, 0.055f},
     .ground = {0.05f, 0.03f, 0.09f},
     .ridges = {0.27f, 2.6f, 0.0f, 0.0f},
     .air = {0.25f, 1.2f, 0.0f, 0.5f},
     .flakes = {0.65f, 0.38f, 1.3f, -0.10f}},
    // Firs round a lake at dawn, with fireflies.
    {.light = {92, 226, 156, 255},
     .low = {0.34f, 0.48f, 0.30f},
     .high = {0.03f, 0.13f, 0.17f},
     .sun = {-0.030f, 0.118f, 0.014f, 0.4f},
     .sun_color = {1.15f, 1.05f, 0.55f},
     .far = {0.10f, 0.22f, 0.19f},
     .near = {0.012f, 0.05f, 0.04f},
     .ground = {0.05f, 0.13f, 0.06f},
     .ridges = {0.15f, 1.1f, 0.0f, 1.0f},
     .air = {0.70f, 0.0f, 0.0f, 0.4f},
     .flakes = {0.9f, 1.5f, 0.35f, -0.06f}},
    // Cherry petals over hills at sunset.
    {.light = {255, 104, 132, 255},
     .low = {0.54f, 0.20f, 0.20f},
     .high = {0.14f, 0.06f, 0.20f},
     .sun = {0.022f, 0.092f, 0.026f, 0.4f},
     .sun_color = {1.25f, 0.58f, 0.42f},
     .far = {0.30f, 0.13f, 0.21f},
     .near = {0.085f, 0.03f, 0.07f},
     .ground = {0.18f, 0.06f, 0.09f},
     .ridges = {0.15f, 1.0f, 0.0f, 0.45f},
     .air = {0.60f, 0.0f, 0.0f, 0.8f},
     .flakes = {1.05f, 0.48f, 0.60f, 0.24f}},
    // Dunes under a great pale sun.
    {.light = {255, 214, 104, 255},
     .low = {0.58f, 0.40f, 0.20f},
     .high = {0.11f, 0.19f, 0.32f},
     .sun = {-0.020f, 0.128f, 0.028f, 0.35f},
     .sun_color = {1.2f, 0.98f, 0.58f},
     .far = {0.44f, 0.26f, 0.14f},
     .near = {0.20f, 0.10f, 0.05f},
     .ground = {0.36f, 0.22f, 0.10f},
     .ridges = {0.13f, 0.8f, 0.0f, 0.0f},
     .air = {0.0f, 0.0f, 0.0f, 0.3f},
     .flakes = {0.9f, 0.65f, 0.32f, 0.03f}},
    // Islands in a bright sea.
    {.light = {72, 214, 220, 255},
     .low = {0.27f, 0.50f, 0.52f},
     .high = {0.02f, 0.16f, 0.34f},
     .sun = {0.036f, 0.142f, 0.013f, 0.35f},
     .sun_color = {1.15f, 1.1f, 0.85f},
     .far = {0.12f, 0.30f, 0.36f},
     .near = {0.03f, 0.12f, 0.12f},
     .ground = {0.02f, 0.20f, 0.27f},
     .ridges = {0.13f, 2.6f, 0.0f, 0.3f},
     .air = {0.60f, 0.0f, 0.0f, 1.0f},
     .flakes = {0.6f, 0.85f, 0.85f, -0.04f}},
    // Peaks in a sea of cloud, by starlight.
    {.light = {206, 214, 255, 255},
     .low = {0.33f, 0.36f, 0.56f},
     .high = {0.01f, 0.015f, 0.07f},
     .sun = {-0.035f, 0.175f, 0.021f, 0.45f},
     .sun_color = {1.0f, 1.0f, 1.15f},
     .far = {0.17f, 0.19f, 0.33f},
     .near = {0.06f, 0.07f, 0.15f},
     .ground = {0.24f, 0.26f, 0.42f},
     .ridges = {0.20f, 1.9f, 0.25f, 0.0f},
     .air = {0.30f, 1.3f, 0.0f, 1.0f},
     .flakes = {0.65f, 0.7f, 1.0f, 0.05f}},
}};

}  // namespace

const Vista& VistaOf(const std::string& world) {
  uint32_t sum = 2166136261u;
  for (const char letter : world) {
    sum = (sum ^ static_cast<unsigned char>(letter)) * 16777619u;
  }
  return kVistas[Hash(sum, kSuits, 3) % kVistas.size()];
}

}  // namespace nanommo
