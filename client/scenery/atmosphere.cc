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

Atmosphere AtmosphereOf(const world::Sky& sky,
                        const google::protobuf::RepeatedField<float>& paper) {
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
  if (sky.has_inks()) {
    const world::Inks& inks = sky.inks();
    a.inks = {Rgb(paper.empty() ? inks.paper() : paper),
              Rgb(inks.key()),
              Rgb(inks.ground()),
              Rgb(inks.earth()),
              Rgb(inks.foliage()),
              Rgb(inks.shadow()),
              Rgb(inks.accent()),
              Rgb(inks.sky())};
    a.inks_by_day = a.inks;
    a.inked = 1.0f;
  }
  return a;
}

Belts BeltsOf(int land) {
  const world::Biome& biome = BiomeOf(land);
  Belts belts;
  if (biome.rock_from() > 0.0f) {
    belts.rock = biome.rock_from();
  }
  if (biome.snow_from() > 0.0f) {
    belts.snow = biome.snow_from();
  }
  if (biome.has_winter()) {
    belts.snow = Belts::kEverywhere;
  }
  return belts;
}

Color LevelColor(const Look& look) {
  return look.belts.snow <= Belts::kEverywhere ? look.snow : look.grass;
}

Look LookOf(int land) {
  const world::Biome& biome = BiomeOf(land);
  const world::Sea& sea = biome.sea();
  Liquid liquid = {.deep = GetColor(sea.deep()),
                   .shallow = GetColor(sea.shallow()),
                   .edge = GetColor(sea.edge()),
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
  liquid.crust = GetColor(crust.color());
  liquid.plate = crust.size();
  liquid.seam = GetColor(crust.seam());
  liquid.seam_glow = crust.glow();
  liquid.seam_width = crust.seam_width();
  liquid.drift = crust.drift();
  liquid.bubbles = crust.bubbles();
  liquid.haze = crust.haze();
  const world::Winter& winter = biome.winter();
  return {.atmosphere = AtmosphereOf(biome.day(), winter.day_paper()),
          .sand = GetColor(biome.sand()),
          .grass = GetColor(biome.grass()),
          .rock = GetColor(biome.rock()),
          .snow = GetColor(biome.has_winter() ? winter.snow() : biome.snow()),
          .sea = liquid,
          .trees = GetColor(biome.trees()),
          .belts = BeltsOf(land)};
}

}  // namespace nanommo
