#include "client/scenery/atmosphere.h"

#include <array>
#include <cstdint>

#include "google/protobuf/repeated_field.h"

#include "common/content/world.h"

namespace nanommo {

namespace {

std::array<float, 3> Rgb(const google::protobuf::RepeatedField<float>& rgb) {
  if (rgb.size() != 3) {
    return {0.0f, 0.0f, 0.0f};
  }
  return {rgb[0], rgb[1], rgb[2]};
}

}  // namespace

Atmosphere AtmosphereOf(const world::Sky& sky) {
  Atmosphere a = {.sky = Rgb(sky.horizon()),
                  .fog_near = sky.fog_near(),
                  .fog_far = sky.fog_far(),
                  .sun = Rgb(sky.sun()),
                  .sunlight = Rgb(sky.sunlight()),
                  .ambient = Rgb(sky.ambient()),
                  .zenith = Rgb(sky.zenith()),
                  .disc = Rgb(sky.disc()),
                  .clouds = Rgb(sky.clouds()),
                  .stars = sky.stars()};
  if (sky.has_disc_across()) {
    a.disc_size = sky.disc_across();
  }
  if (sky.has_cloudiness()) {
    a.cloudiness = sky.cloudiness();
  }
  return a;
}

Color ColorOf(uint32_t rgba) {
  return {static_cast<unsigned char>(rgba >> 24),
          static_cast<unsigned char>(rgba >> 16),
          static_cast<unsigned char>(rgba >> 8),
          static_cast<unsigned char>(rgba)};
}

Look LookOf(int land) {
  const world::Biome& biome = BiomeOf(land);
  const world::Sea& sea = biome.sea();
  Liquid liquid = {.deep = ColorOf(sea.deep()),
                   .shallow = ColorOf(sea.shallow()),
                   .edge = ColorOf(sea.edge()),
                   .height = sea.height(),
                   .glint = sea.glint(),
                   .emission = sea.emission()};
  if (sea.has_wavelength()) {
    liquid.wavelength = sea.wavelength();
  }
  if (sea.has_pace()) {
    liquid.pace = sea.pace();
  }
  const world::Crust& crust = sea.crust();
  liquid.crust = ColorOf(crust.color());
  liquid.plate = crust.size();
  liquid.seam = ColorOf(crust.seam());
  liquid.seam_glow = crust.glow();
  liquid.seam_width = crust.seam_width();
  liquid.drift = crust.drift();
  liquid.bubbles = crust.bubbles();
  liquid.haze = crust.haze();
  return {.atmosphere = AtmosphereOf(biome.day()),
          .sand = ColorOf(biome.sand()),
          .grass = ColorOf(biome.grass()),
          .rock = ColorOf(biome.rock()),
          .snow = ColorOf(biome.snow()),
          .sea = liquid,
          .trees = ColorOf(biome.trees())};
}

}  // namespace nanommo
