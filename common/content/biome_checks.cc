#include "common/content/biome_checks.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"
#include "google/protobuf/repeated_field.h"

namespace nanommo {

namespace {

absl::Status CheckRgb(const google::protobuf::RepeatedField<float>& rgb,
                      std::string_view biome, std::string_view part,
                      std::string_view field, bool required) {
  if (rgb.size() == 3 || (rgb.empty() && !required)) {
    return absl::OkStatus();
  }
  return absl::InvalidArgumentError(
      absl::StrCat("the ", biome, " biome's ", part, " has ", rgb.size(),
                   " numbers for the ", field, ", where a colour has three"));
}

absl::Status CheckInks(const world::Inks& inks, std::string_view biome,
                       std::string_view part) {
  for (const auto& [rgb, field] : {std::pair{&inks.paper(), "paper ink"},
                                   std::pair{&inks.key(), "key ink"},
                                   std::pair{&inks.ground(), "ground ink"},
                                   std::pair{&inks.earth(), "earth ink"},
                                   std::pair{&inks.foliage(), "foliage ink"},
                                   std::pair{&inks.shadow(), "shadow ink"},
                                   std::pair{&inks.accent(), "accent ink"},
                                   std::pair{&inks.sky(), "sky ink"}}) {
    if (const absl::Status checked = CheckRgb(*rgb, biome, part, field, true);
        !checked.ok()) {
      return checked;
    }
  }
  return absl::OkStatus();
}

absl::Status CheckSky(const world::Sky& sky, std::string_view biome,
                      std::string_view when) {
  const std::string part = absl::StrCat(when, " sky");
  // `sun` is the direction of the sun, which the other times of day compute.
  const bool day = when == "day";
  for (const auto& [rgb, field, required] :
       {std::tuple{&sky.horizon(), "horizon", true},
        std::tuple{&sky.sun(), "sun", day},
        std::tuple{&sky.sunlight(), "sunlight", true},
        std::tuple{&sky.ambient(), "ambient", true},
        std::tuple{&sky.zenith(), "zenith", true},
        std::tuple{&sky.disc(), "disc", true},
        std::tuple{&sky.clouds(), "clouds", true}}) {
    if (const absl::Status checked =
            CheckRgb(*rgb, biome, part, field, required);
        !checked.ok()) {
      return checked;
    }
  }
  if (sky.has_inks()) {
    if (const absl::Status checked = CheckInks(sky.inks(), biome, part);
        !checked.ok()) {
      return checked;
    }
  }
  for (const auto& [share, field] :
       {std::pair{sky.lamps(), "lamps"}, std::pair{sky.pools(), "pools"}}) {
    if (share < 0.0f || share > 1.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", biome, " biome's ", part, " has ", field, " of ",
                       share, ", which go from 0 to 1"));
    }
  }
  if (sky.fog_near() < 0.0f || sky.fog_far() <= sky.fog_near()) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", biome, " biome's ", when, " sky has fog from ", sky.fog_near(),
        " to ", sky.fog_far(), " m, which needs to go out from 0 or more"));
  }
  return absl::OkStatus();
}

absl::Status CheckColor(const google::protobuf::RepeatedField<float>& rgb,
                        std::string_view biome, std::string_view field) {
  if (rgb.empty() || rgb.size() == 3) {
    return absl::OkStatus();
  }
  return absl::InvalidArgumentError(
      absl::StrCat("the ", biome, " biome has ", rgb.size(),
                   " numbers for the ", field, ", where a color has three"));
}

// Checks the values used by rendering.
absl::Status CheckLight(const world::Biome& biome) {
  const std::string& name = biome.name();
  if (biome.has_hues()) {
    if (const absl::Status checked =
            CheckInks(biome.hues(), name, "set of hues");
        !checked.ok()) {
      return checked;
    }
  }
  for (const auto& [rgb, field] :
       {std::pair{&biome.figure_light(), "figure_light"},
        std::pair{&biome.glow().under(), "glow.under"},
        std::pair{&biome.grade().lift(), "grade.lift"},
        std::pair{&biome.grade().gamma(), "grade.gamma"},
        std::pair{&biome.grade().gain(), "grade.gain"},
        std::pair{&biome.night_grade().lift(), "night_grade.lift"},
        std::pair{&biome.night_grade().gamma(), "night_grade.gamma"},
        std::pair{&biome.night_grade().gain(), "night_grade.gain"},
        std::pair{&biome.winter().day_paper(), "winter.day_paper"},
        std::pair{&biome.winter().dusk_paper(), "winter.dusk_paper"},
        std::pair{&biome.aurora().low(), "aurora.low"},
        std::pair{&biome.aurora().high(), "aurora.high"}}) {
    if (const absl::Status checked = CheckColor(*rgb, name, field);
        !checked.ok()) {
      return checked;
    }
  }
  for (const auto& [share, field] :
       {std::pair{biome.winter().crowns(), "winter.crowns"},
        std::pair{biome.grade().vibrance(), "grade.vibrance"},
        std::pair{biome.grade().contrast(), "grade.contrast"},
        std::pair{biome.night_grade().vibrance(), "night_grade.vibrance"},
        std::pair{biome.night_grade().contrast(), "night_grade.contrast"}}) {
    if (share < 0.0f || share > 1.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", name, " biome has a ", field, " of ", share,
                       ", which goes from 0 to 1"));
    }
  }
  if (biome.has_aurora() &&
      (biome.aurora().low().empty() || biome.aurora().strength() <= 0.0f)) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", name,
                     " biome's aurora needs a low color and a strength above "
                     "0"));
  }
  return absl::OkStatus();
}

absl::Status CheckTurf(const world::Turf& turf, std::string_view biome) {
  const auto refuse = [&](const auto&... why) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", biome, " biome's turf ", why...));
  };
  for (const auto& [value, field] :
       {std::pair{turf.cover(), "cover"}, std::pair{turf.tall(), "tall"},
        std::pair{turf.lean(), "lean"}, std::pair{turf.shine(), "shine"},
        std::pair{turf.shade(), "shade"},
        std::pair{turf.heads().share(), "heads.share"}}) {
    if (!(value >= 0.0f && value <= 1.0f)) {
      return refuse("has a ", field, " of ", value, ", which goes from 0 to 1");
    }
  }
  if (turf.cover() <= 0.0f) {
    return absl::OkStatus();
  }
  constexpr float kTallest = 3.0f;
  for (const auto& [size, field] :
       {std::pair{&turf.size(), "size"},
        std::pair{&turf.tall_size(), "tall_size"}}) {
    if (!(size->smallest() > 0.0f && size->spread() >= 0.0f &&
          size->smallest() + size->spread() <= kTallest)) {
      return refuse("has blades of a ", field, " from ", size->smallest(),
                    " to ", size->smallest() + size->spread(),
                    " m, which needs to be above 0 and up to ", kTallest);
    }
  }
  if (!(turf.width() > 0.0f)) {
    return refuse("has blades ", turf.width(),
                  " m wide, which needs to be above 0");
  }
  if (!(turf.patch() > 0.0f)) {
    return refuse("has patches ", turf.patch(),
                  " m across, which needs to be above 0");
  }
  if (!(turf.highest() > turf.lowest())) {
    return refuse("grows from ", turf.lowest(), " to ", turf.highest(),
                  " m over the sea, which needs to go up");
  }
  constexpr int kColors = 3;
  if (turf.tips().empty() || turf.tips_size() > kColors) {
    return refuse("has ", turf.tips_size(), " colors of tips, from 1 to ",
                  kColors);
  }
  const world::Heads& heads = turf.heads();
  if (heads.share() > 0.0f &&
      (heads.colors().empty() || heads.colors_size() > kColors)) {
    return refuse("has ", heads.colors_size(), " colors of heads, from 1 to ",
                  kColors);
  }
  if (heads.share() > 0.0f && !(heads.size() > 0.0f && heads.glow() >= 0.0f)) {
    return refuse("has heads ", heads.size(), " m across with a glow of ",
                  heads.glow(),
                  ", which need a size above 0 and a glow of 0 or more");
  }
  return absl::OkStatus();
}

}  // namespace

absl::Status CheckBiome(const world::Biome& biome) {
  const std::string& name = biome.name();
  if (const absl::Status light = CheckLight(biome); !light.ok()) {
    return light;
  }
  if (const absl::Status day = CheckSky(biome.day(), name, "day"); !day.ok()) {
    return day;
  }
  const int times = static_cast<int>(biome.has_dawn()) +
                    static_cast<int>(biome.has_dusk()) +
                    static_cast<int>(biome.has_night());
  if (times != 0 && times != 3) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", name,
        " biome needs a dawn, a dusk and a night for the day to turn, or "
        "none of them"));
  }
  if (times == 3) {
    for (const auto& [sky, when] :
         {std::pair{&biome.dawn(), "dawn"}, std::pair{&biome.dusk(), "dusk"},
          std::pair{&biome.night(), "night"}}) {
      if (const absl::Status checked = CheckSky(*sky, name, when);
          !checked.ok()) {
        return checked;
      }
    }
  }
  if (biome.chord_size() != 3 ||
      std::ranges::any_of(biome.chord(), [](float f) { return f <= 0.0f; })) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", name, " biome's chord needs three notes, in hertz"));
  }
  if (biome.weather().empty() ||
      std::ranges::any_of(biome.weather(), [](const world::Odds& odds) {
        return odds.weight() == 0;
      })) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", name, " biome needs a weather, each with a weight above 0"));
  }
  return CheckTurf(biome.turf(), name);
}

}  // namespace nanommo
