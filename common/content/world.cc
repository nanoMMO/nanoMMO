#include "common/content/world.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <map>
#include <memory>
#include <numbers>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "absl/base/no_destructor.h"
#include "absl/strings/str_cat.h"
#include "google/protobuf/descriptor.h"
#include "google/protobuf/message.h"
#include "google/protobuf/repeated_field.h"

#include "common/content/buildings.h"
#include "common/content/castle.h"
#include "common/content/continent.h"
#include "common/content/crossing.h"
#include "common/content/plants.h"
#include "common/content/roads.h"
#include "common/content/sky_islands.h"
#include "common/content/text.h"
#include "common/content/trees.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

using google::protobuf::FieldDescriptor;

// Meters inside and outside the wall's center line.
constexpr float kPalisadeIn = 0.45f;
constexpr float kPalisadeOut = 0.7f;

// Meters. Maximum displacement of the shore by noise.
constexpr float kLakeBeach = 2.25f;

// Of a landmark's size, the radius without trees round its middle.
constexpr float kLandmarkReach = 0.5f;

Fall FallOf(const world::Fall& fall) {
  return {.x = fall.x(),
          .z = fall.z(),
          .facing = fall.facing() * std::numbers::pi_v<float> / 180.0f,
          .height = fall.height(),
          .width = fall.width(),
          .pool = fall.pool()};
}

absl::Status CheckFalls(const world::Land& land) {
  const std::string_view name = land.name();
  const world::Town& town = land.town();
  const float middle =
      std::max(land.clearing(), town.radius() * (1.0f + town.bulge()));
  const world::Lake& lake = land.lake();
  for (const world::Fall& given : land.falls()) {
    const Fall fall = FallOf(given);
    const std::string where =
        absl::StrCat(name, " has a fall at ", given.x(), ", ", given.z());
    if (fall.height <= 0.0f || fall.width <= 0.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", which needs a height and a width above 0"));
    }
    if (fall.pool <= fall.width) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", ", fall.width, " m wide, into a pool ",
                       fall.pool, " m across, which needs to be wider"));
    }
    const float reach =
        std::max(std::hypot(fall.back(), fall.side()), fall.pool);
    const float out = std::hypot(fall.x, fall.z);
    if (out - reach < middle) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", whose hill and pool reach ", reach,
                       " m from it, into the middle out to ", middle, " m"));
    }
    for (const world::Gate& gate : land.gates()) {
      if (std::hypot(gate.x() - fall.x, gate.z() - fall.z) <
          reach + kGateRadius + kArrival) {
        return absl::InvalidArgumentError(absl::StrCat(
            where, ", whose hill and pool reach ", reach,
            " m from it, over its gate at ", gate.x(), ", ", gate.z()));
      }
    }
    if (lake.across() > 0.0f && std::abs(out - lake.out()) <
                                    lake.across() / 2.0f + kLakeBeach + reach) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", whose hill and pool reach ", reach,
                       " m from it, to where its lake can be"));
    }
  }
  return absl::OkStatus();
}

world::Land Merged(const world::Land& defaults, world::Land given) {
  world::Land merged = defaults;
  const google::protobuf::Reflection* reflection = given.GetReflection();
  std::vector<const FieldDescriptor*> fields;
  reflection->ListFields(given, &fields);
  reflection->SwapFields(&merged, &given, fields);
  return merged;
}

// Positions, angles and beds below the sea can be negative.
absl::Status NoneBelowZero(const google::protobuf::Message& message,
                           std::string_view land, const std::string& path) {
  const google::protobuf::Reflection* reflection = message.GetReflection();
  std::vector<const FieldDescriptor*> fields;
  reflection->ListFields(message, &fields);
  for (const FieldDescriptor* field : fields) {
    if (field->name() == "x" || field->name() == "z" ||
        field->name() == "facing" || field->name() == "lean" ||
        field->name() == "bed" || field->name() == "sea_floor" ||
        field->name() == "castle") {
      continue;
    }
    const std::string name = path.empty()
                                 ? std::string(field->name())
                                 : absl::StrCat(path, ".", field->name());
    float value = 0.0f;
    if (field->cpp_type() == FieldDescriptor::CPPTYPE_FLOAT &&
        !field->is_repeated()) {
      value = reflection->GetFloat(message, field);
    } else if (field->cpp_type() == FieldDescriptor::CPPTYPE_INT32 &&
               !field->is_repeated()) {
      value = static_cast<float>(reflection->GetInt32(message, field));
    } else if (field->cpp_type() == FieldDescriptor::CPPTYPE_MESSAGE) {
      const int count =
          field->is_repeated() ? reflection->FieldSize(message, field) : 1;
      for (int i = 0; i < count; ++i) {
        const absl::Status inside = NoneBelowZero(
            field->is_repeated()
                ? reflection->GetRepeatedMessage(message, field, i)
                : reflection->GetMessage(message, field),
            land, name);
        if (!inside.ok()) {
          return inside;
        }
      }
    }
    if (value < 0.0f) {
      return absl::InvalidArgumentError(absl::StrCat(
          land, " has a ", name, " of ", value, ", which is below zero"));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckLilies(const world::Lilies& lilies, std::string_view land) {
  const std::string where = absl::StrCat(land, " has lake.lilies ");
  if (lilies.count() > 0 && lilies.colors().empty()) {
    return absl::InvalidArgumentError(
        absl::StrCat(where, "without colors, which need at least one"));
  }
  if (lilies.count() > 0 &&
      (lilies.smallest() <= 0.0f || lilies.largest() < lilies.smallest())) {
    return absl::InvalidArgumentError(absl::StrCat(
        where, "from ", lilies.smallest(), " to ", lilies.largest(),
        " m across, which needs to start above 0 and go up"));
  }
  if (lilies.blooming() > 1.0f) {
    return absl::InvalidArgumentError(
        absl::StrCat(where, "with a blooming of ", lilies.blooming(),
                     ", which is a share up to 1"));
  }
  if (lilies.blooming() > 0.0f && lilies.petals().empty()) {
    return absl::InvalidArgumentError(
        absl::StrCat(where, "in bloom without petals, which need a color"));
  }
  return absl::OkStatus();
}

absl::Status CheckLiquid(const world::Land& land) {
  const world::Liquid& liquid = land.liquid();
  const auto wrong = [&land](const auto&... parts) {
    return absl::InvalidArgumentError(
        absl::StrCat(land.name(), " has a liquid.", parts...));
  };
  if (liquid.floats() <= land.wading()) {
    return wrong("floats of ", liquid.floats(),
                 ", which needs to be deeper than its wading of ",
                 land.wading());
  }
  if (liquid.pace() <= 0.0f || liquid.pace() > 1.0f) {
    return wrong("pace of ", liquid.pace(),
                 ", which needs to be above 0 and at most 1");
  }
  if (liquid.dive() <= 0.0f || liquid.rise() <= 0.0f ||
      liquid.buoyancy() <= 0.0f) {
    return wrong("dive, rise or buoyancy of 0, which would hold a swimmer");
  }
  if (liquid.current().strongest() <= 1.0f || liquid.current().from() <= 0.0f) {
    return wrong("current of ", liquid.current().strongest(), " from ",
                 liquid.current().from(),
                 " m, which needs to be above 1 and to start inside the edge");
  }
  const world::Burn& burn = liquid.burn();
  if (liquid.has_burn() &&
      (burn.afloat() <= 0.0f || burn.dived() < burn.afloat() ||
       burn.dived() > 1.0f || burn.lasts() <= 0.0f)) {
    return wrong(
        "burn that needs lasts above 0, afloat above 0, and dived "
        "from there up to 1");
  }
  return absl::OkStatus();
}

absl::Status CheckJump(const world::Land& land) {
  const world::Jump& jump = land.jump();
  const auto wrong = [&land](const auto&... parts) {
    return absl::InvalidArgumentError(
        absl::StrCat(land.name(), " has a jump.", parts...));
  };
  // Higher ones clear the parapets and walls that close places off.
  constexpr float kHighest = 2.0f;
  if (jump.height() <= 0.0f || jump.height() > kHighest) {
    return wrong("height of ", jump.height(),
                 " m, which needs to be above 0 and at most ", kHighest);
  }
  if (jump.rising() <= 0.0f || jump.falling() <= 0.0f ||
      jump.fastest_fall() <= 0.0f) {
    return wrong("rising, falling or fastest_fall of 0, which would never end");
  }
  if (jump.let_go() < 1.0f) {
    return wrong("let_go of ", jump.let_go(), ", which needs to be at least 1");
  }
  return absl::OkStatus();
}

absl::Status CheckFlight(const world::Land& land) {
  const world::Flight& flight = land.flight();
  const auto wrong = [&land](const auto&... parts) {
    return absl::InvalidArgumentError(
        absl::StrCat(land.name(), " has a flight.", parts...));
  };
  for (const auto& [value, name] :
       {std::pair{flight.steering(), "steering"},
        std::pair{flight.coasting(), "coasting"},
        std::pair{flight.lifting(), "lifting"},
        std::pair{flight.clearance(), "clearance"},
        std::pair{flight.lift(), "lift"}, std::pair{flight.thins(), "thins"},
        std::pair{flight.town_slope(), "town_slope"}}) {
    if (value <= 0.0f) {
      return wrong(name, " of ", value, ", which needs to be above 0");
    }
  }
  return absl::OkStatus();
}

absl::Status CheckDash(const world::Land& land) {
  const world::Dash& dash = land.dash();
  // m/s. The client draws faster moves as teleports, see kLeap in
  // client/net/interpolation.cc.
  constexpr float kFastest = 50.0f;
  if (dash.distance() <= 0.0f || dash.lasts() <= 0.0f ||
      2.0f * dash.distance() / dash.lasts() > kFastest) {
    return absl::InvalidArgumentError(absl::StrCat(
        land.name(), " has a dash of ", dash.distance(), " m in ", dash.lasts(),
        " s, which needs both above 0 and a start of at most ", kFastest,
        " m/s, twice the mean"));
  }
  if (dash.cooldown() < dash.lasts()) {
    return absl::InvalidArgumentError(
        absl::StrCat(land.name(), " has a dash.cooldown of ", dash.cooldown(),
                     ", which needs to be at least as long as the dash"));
  }
  return absl::OkStatus();
}

absl::Status CheckCanyons(const world::Land& land) {
  const world::Canyons& canyons = land.canyons();
  const auto wrong = [&land](std::string_view what) {
    return absl::InvalidArgumentError(
        absl::StrCat(land.name(), " has canyons ", what));
  };
  if (canyons.floor() <= 0.0f || canyons.top() <= canyons.floor() ||
      canyons.cliff() <= 0.0f) {
    return wrong("without a dry floor, a plateau above it or walls");
  }
  if (canyons.has_fires() &&
      (canyons.fires().apart() < 5.0f || canyons.fires().height() < 2.5f)) {
    return wrong("with fires in one another or in the way of a walker");
  }
  for (const world::Canyons::Way& way : canyons.ways()) {
    if (way.width() <= 2.0f * canyons.ragged() || way.through_size() < 2) {
      return wrong("with a way that is closed or leads nowhere");
    }
  }
  for (const world::Canyons::Court& court : canyons.courts()) {
    if (court.radius() <= canyons.ragged()) {
      return wrong("with a court that is closed");
    }
  }
  return absl::OkStatus();
}

absl::Status CheckLand(const world::Land& land) {
  const std::string_view name = land.name();
  if (const absl::Status sizes = NoneBelowZero(land, name, ""); !sizes.ok()) {
    return sizes;
  }
  if (land.coast().has_stretch() && land.coast().stretch() <= 0.0f) {
    return absl::InvalidArgumentError(
        absl::StrCat(name,
                     " has a coast stretched by 0, which needs to be "
                     "more, or left out for a round island"));
  }
  if (land.relief().hill_scale() <= 0.0f ||
      land.relief().peak_scale() <= 0.0f) {
    return absl::InvalidArgumentError(
        absl::StrCat(name, "'s hills and peaks need noise scales above 0"));
  }
  if (land.has_liquid()) {
    if (absl::Status liquid = CheckLiquid(land); !liquid.ok()) {
      return liquid;
    }
  }
  if (land.has_jump()) {
    if (absl::Status jump = CheckJump(land); !jump.ok()) {
      return jump;
    }
  }
  if (land.ceiling() > 0.0f) {
    if (absl::Status flight = CheckFlight(land); !flight.ok()) {
      return flight;
    }
  }
  if (land.has_dash()) {
    if (absl::Status dash = CheckDash(land); !dash.ok()) {
      return dash;
    }
  }
  if (absl::Status lilies = CheckLilies(land.lake().lilies(), name);
      !lilies.ok()) {
    return lilies;
  }
  if (land.has_castle()) {
    if (absl::Status castle = CheckCastle(land.castle(), name); !castle.ok()) {
      return castle;
    }
  }
  // The terrain divides by the bank width and the length of each segment.
  for (const world::Channel& channel : land.channels()) {
    if (channel.banks() <= 0.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat(name, " has a channels.banks of ", channel.banks(),
                       ", which needs to be above zero"));
    }
    for (int k = 1; k < channel.route_size(); ++k) {
      const world::Place& from = channel.route(k - 1);
      const world::Place& to = channel.route(k);
      if (from.x() == to.x() && from.z() == to.z()) {
        return absl::InvalidArgumentError(absl::StrCat(
            name, " has a channels.route with two places in a row at ", to.x(),
            ", ", to.z(), ", which leaves a leg of no length"));
      }
    }
  }
  if (land.has_dunes() &&
      (land.dunes().apart() <= 0.0f || land.dunes().height() <= 0.0f)) {
    return absl::InvalidArgumentError(absl::StrCat(
        name, " has dunes with a height of ", land.dunes().height(),
        " and an apart of ", land.dunes().apart(),
        ", which both need to be above zero"));
  }
  if (land.trees().has_share() &&
      (land.trees().share() < 0.0f || land.trees().share() > 1.0f)) {
    return absl::InvalidArgumentError(
        absl::StrCat(name, " has a trees.share of ", land.trees().share(),
                     ", which isn't from 0 to 1"));
  }
  if (land.trees().tall() + land.trees().giants() > 1.0f ||
      land.old_wood().tall() + land.old_wood().giants() > 1.0f) {
    return absl::InvalidArgumentError(absl::StrCat(
        name, " has more than all of its trees growing tall or into giants"));
  }
  const world::Lake& lake = land.lake();
  const world::Town& town = land.town();
  const float inside = town.radius() * (1.0f - town.bulge());
  const float outside = town.radius() * (1.0f + town.bulge());
  // The seed picks the lake's direction, which leaves its distance to check.
  const float lake_reach = lake.across() / 2.0f + kLakeBeach;
  for (const world::Place& fire : town.campfires()) {
    const float out = std::hypot(fire.x(), fire.z());
    const std::string where =
        absl::StrCat(name, " has a campfire at ", fire.x(), ", ", fire.z());
    if (lake.across() > 0.0f && std::abs(out - lake.out()) < lake_reach) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", where its lake can be"));
    }
    if (out >= inside) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", outside its town"));
    }
  }
  if (const absl::Status buildings = CheckBuildings(land); !buildings.ok()) {
    return buildings;
  }
  if (const absl::Status streets = CheckStreets(land); !streets.ok()) {
    return streets;
  }
  for (const world::Terminal& terminal : land.terminals()) {
    const std::string where =
        absl::StrCat(name, "'s terminal at ", terminal.x(), ", ", terminal.z());
    if (std::abs(terminal.lean()) > 25.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, " leans ", terminal.lean(), " degrees, over 25"));
    }
    if (terminal.sunk() < 0.0f || terminal.sunk() > 0.8f) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, " is ", terminal.sunk(),
                       " m in the ground, which isn't from 0 to 0.8"));
    }
    if (town.radius() > 0.0f &&
        std::hypot(terminal.x(), terminal.z()) < outside) {
      return absl::InvalidArgumentError(absl::StrCat(where, " is in its town"));
    }
    if (land.has_crossing() && std::hypot(terminal.x() - land.crossing().x(),
                                          terminal.z() - land.crossing().z()) <
                                   GuardedBy(land.crossing()).radius) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, " is at its crossing"));
    }
  }
  if (const absl::Status falls = CheckFalls(land); !falls.ok()) {
    return falls;
  }
  if (const absl::Status crossing = CheckCrossing(land); !crossing.ok()) {
    return crossing;
  }
  if (land.has_canyons()) {
    if (absl::Status canyons = CheckCanyons(land); !canyons.ok()) {
      return canyons;
    }
  }
  if (const absl::Status sky = CheckSkyIslands(land); !sky.ok()) {
    return sky;
  }
  if (town.radius() <= 0.0f) {
    return absl::OkStatus();
  }
  if (town.bulge() >= 1.0f) {
    return absl::InvalidArgumentError(absl::StrCat(
        name, "'s town bulges in by its whole radius, to the middle"));
  }
  if (town.has_palisade() &&
      (town.palisade().bundle() < 1 || town.palisade().stake_gap() <= 0.0f)) {
    return absl::InvalidArgumentError(absl::StrCat(
        name,
        "'s palisade needs a log in each bundle, and a gap between them"));
  }
  if (lake.across() > 0.0f && lake.out() - lake_reach <= outside) {
    return absl::InvalidArgumentError(absl::StrCat(
        name, "'s town, out to ", outside, " m, runs into its lake, from ",
        lake.out() - lake_reach, " m out"));
  }
  // The gate and its arrival point have to be clear of the wall.
  for (const world::Gate& gate : land.gates()) {
    const float out = std::hypot(gate.x(), gate.z());
    const float reach = kGateRadius + kArrival;
    if (out + reach > inside && out - reach < outside) {
      return absl::InvalidArgumentError(absl::StrCat(
          name, "'s town wall, from ", inside, " to ", outside,
          " m out, runs across its gate at ", gate.x(), ", ", gate.z()));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckRgb(const google::protobuf::RepeatedField<float>& rgb,
                      std::string_view biome, std::string_view sky,
                      std::string_view field, bool required) {
  if (rgb.size() == 3 || (rgb.empty() && !required)) {
    return absl::OkStatus();
  }
  return absl::InvalidArgumentError(
      absl::StrCat("the ", biome, " biome's ", sky, " sky has ", rgb.size(),
                   " numbers for its ", field, ", where a colour has three"));
}

absl::Status CheckSky(const world::Sky& sky, std::string_view biome,
                      std::string_view when) {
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
            CheckRgb(*rgb, biome, when, field, required);
        !checked.ok()) {
      return checked;
    }
  }
  if (sky.has_inks()) {
    const world::Inks& inks = sky.inks();
    for (const auto& [rgb, field] : {std::pair{&inks.paper(), "paper ink"},
                                     std::pair{&inks.key(), "key ink"},
                                     std::pair{&inks.ground(), "ground ink"},
                                     std::pair{&inks.earth(), "earth ink"},
                                     std::pair{&inks.foliage(), "foliage ink"},
                                     std::pair{&inks.shadow(), "shadow ink"},
                                     std::pair{&inks.accent(), "accent ink"},
                                     std::pair{&inks.sky(), "sky ink"}}) {
      if (const absl::Status checked = CheckRgb(*rgb, biome, when, field, true);
          !checked.ok()) {
        return checked;
      }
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
                   " numbers for its ", field, ", where a color has three"));
}

// Checks the values used by rendering.
absl::Status CheckLight(const world::Biome& biome) {
  const std::string& name = biome.name();
  for (const auto& [rgb, field] :
       {std::pair{&biome.glow().under(), "glow.under"},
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
        " biome needs a dawn, a dusk and a night for its day to turn, or "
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
  return absl::OkStatus();
}

absl::Status CheckLands(const world::World& world) {
  const world::Land& defaults = world.defaults();
  if (!defaults.name().empty() || defaults.seed() != 0 || defaults.dungeon() ||
      defaults.battle() || !defaults.biome().empty() ||
      !defaults.gates().empty() || defaults.has_crossing() ||
      defaults.has_minimap()) {
    return absl::InvalidArgumentError(
        "the defaults are for all lands' islands, without a name, seed, "
        "kind, biome, gates, crossing or minimap");
  }
  std::map<std::string, const world::Biome*> biomes;
  for (const world::Biome& biome : world.biomes()) {
    if (biome.name().empty() || !biomes.emplace(biome.name(), &biome).second) {
      return absl::InvalidArgumentError(
          absl::StrCat("a biome has the name \"", biome.name(),
                       "\", which is empty or another's"));
    }
    if (const absl::Status checked = CheckBiome(biome); !checked.ok()) {
      return checked;
    }
  }
  if (world.lands().empty()) {
    return absl::InvalidArgumentError("the world has no lands");
  }
  std::map<std::string, const world::Land*> lands;
  int battles = 0;
  for (const world::Land& land : world.lands()) {
    if (land.name().empty() || !lands.emplace(land.name(), &land).second) {
      return absl::InvalidArgumentError(
          absl::StrCat("a land has the name \"", land.name(),
                       "\", which is empty or another's"));
    }
    if (!biomes.contains(land.biome())) {
      return absl::InvalidArgumentError(
          absl::StrCat(land.name(), " has a biome \"", land.biome(),
                       "\" that isn't in the file"));
    }
    if (land.dungeon() && land.battle()) {
      return absl::InvalidArgumentError(absl::StrCat(
          land.name(),
          " is a dungeon and the battle land, which can't be both"));
    }
    battles += static_cast<int>(land.battle());
  }
  const world::Land& first = world.lands(0);
  if (first.dungeon() || first.battle()) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the first land, ", first.name(),
        ", is where new players start, which a dungeon or the battle land "
        "can't be"));
  }
  if (battles != 1) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the factions need one land to fight in, and the world has ", battles));
  }
  for (const world::Land& land : world.lands()) {
    for (const world::Gate& gate : land.gates()) {
      const auto to = lands.find(gate.to());
      if (to == lands.end() || gate.to() == land.name()) {
        return absl::InvalidArgumentError(
            absl::StrCat(land.name(), " has a gate to \"", gate.to(),
                         "\", which isn't another land in the file"));
      }
      if (std::ranges::none_of(to->second->gates(),
                               [&](const world::Gate& back) {
                                 return back.to() == land.name();
                               })) {
        return absl::InvalidArgumentError(
            absl::StrCat(land.name(), "'s gate to ", gate.to(),
                         " has no gate back from there"));
      }
      if (const world::Magic& magic = biomes.at(to->second->biome())->magic();
          magic.strands() == 0 || magic.shade() == 0 || magic.sparks() == 0) {
        return absl::InvalidArgumentError(absl::StrCat(
            "the ", to->second->biome(),
            " biome's magic needs the colors of its strands, shade and sparks, "
            "for the gate from ",
            land.name()));
      }
    }
    if (land.dungeon() && land.gates().empty()) {
      return absl::InvalidArgumentError(absl::StrCat(
          land.name(), " is a dungeon without a gate, which is its way out"));
    }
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

absl::Status CheckGrass(const world::World& world) {
  std::set<std::string> bare;
  for (const world::Biome& biome : world.biomes()) {
    if (const absl::Status turf = CheckTurf(biome.turf(), biome.name());
        !turf.ok()) {
      return turf;
    }
    if (biome.turf().cover() <= 0.0f) {
      bare.insert(biome.name());
    }
  }
  for (int i = 0; i < world.lands_size(); ++i) {
    const world::Land land = LandOf(world, i);
    for (const world::Pasture& pasture : land.pastures()) {
      const std::string where = absl::StrCat(land.name(), " has a pasture at ",
                                             pasture.x(), ", ", pasture.z());
      if (pasture.grass() == world::Pasture::NONE) {
        return absl::InvalidArgumentError(
            absl::StrCat(where, ", whose grass is BARE, LOW or TALL"));
      }
      if (!(pasture.across() > 0.0f)) {
        return absl::InvalidArgumentError(
            absl::StrCat(where, ", ", pasture.across(),
                         " m across, which needs to be above 0"));
      }
      if (bare.contains(land.biome())) {
        return absl::InvalidArgumentError(
            absl::StrCat(where, ", while the ", land.biome(),
                         " biome has no turf to grow there"));
      }
    }
  }
  return absl::OkStatus();
}

std::vector<world::Biome>& StoredBiomes() {
  static absl::NoDestructor<std::vector<world::Biome>> biomes;
  return *biomes;
}

// What stands in the way of players, without the castle.
std::vector<Footprint> StandingOn(const world::Land& land) {
  const world::Town& town = land.town();
  std::vector<Footprint> buildings;
  for (const world::Building& building : town.buildings()) {
    for (const Footprint& footprint : FootprintsOf(Filled(building), town)) {
      buildings.push_back(footprint);
    }
  }
  for (const world::Gate& gate : land.gates()) {
    if (land.has_crossing() && AtCrossing(land.crossing(), gate)) {
      continue;
    }
    const GateAxes axes{.x = gate.x(), .z = gate.z()};
    for (const float sx : {-1.0f, 1.0f}) {
      for (const float sz : {-1.0f, 1.0f}) {
        const Place pillar = axes.At(sx * kGatePillars, sz * kGatePillars);
        buildings.push_back({.x = pillar.x,
                             .z = pillar.z,
                             .half_x = kGatePillarRadius,
                             .round = true,
                             .top = kGatePillarTop,
                             .carries = false});
      }
    }
  }
  if (land.has_crossing()) {
    std::ranges::move(FootprintsOf(land), std::back_inserter(buildings));
  }
  return buildings;
}

std::vector<HouseRoom> RoomsOf(const world::Town& town) {
  std::vector<HouseRoom> rooms;
  for (const world::Building& building : town.buildings()) {
    if (const std::optional<HouseRoom> room = RoomOf(Filled(building))) {
      rooms.push_back(*room);
    }
  }
  return rooms;
}

std::vector<Channel> ChannelsOf(const world::Land& land) {
  std::vector<Channel> channels;
  for (const world::Channel& channel : land.channels()) {
    std::vector<Place> route;
    for (const world::Place& place : channel.route()) {
      route.push_back({.x = place.x(), .z = place.z()});
    }
    channels.push_back({.narrowest = channel.narrowest(),
                        .widest = channel.widest(),
                        .banks = channel.banks(),
                        .bed = channel.bed(),
                        .route = std::move(route),
                        .ford = channel.ford()});
  }
  return channels;
}

std::vector<uint32_t> WeightsOf(
    const google::protobuf::RepeatedPtrField<world::Wild>& wild) {
  std::vector<uint32_t> weights;
  for (const world::Wild& grows : wild) {
    weights.push_back(grows.weight());
  }
  return weights;
}

std::vector<float> HeightsOf(
    const google::protobuf::RepeatedPtrField<world::Wild>& wild) {
  std::vector<float> heights;
  for (const world::Wild& grows : wild) {
    const world::Wild filled = Filled(grows);
    heights.push_back(filled.has_fir() ? filled.fir().height()
                                       : filled.broadleaf().height());
  }
  return heights;
}

Size SizeFrom(const world::Size& size) {
  return {.smallest = size.smallest(), .spread = size.spread()};
}

// `plain` has the defaults for tests whose world lacks these fields.
SwimRules SwimRulesOf(const world::Land& land, const IslandShape& plain) {
  const world::Liquid& liquid = land.liquid();
  return {.floats = liquid.floats(),
          .pace = land.has_liquid() ? liquid.pace() : plain.liquid.pace,
          .dive = liquid.dive(),
          .rise = liquid.rise(),
          .buoyancy = liquid.buoyancy(),
          .current = liquid.current().strongest(),
          .current_from = liquid.current().from(),
          .burn = liquid.burn().afloat(),
          .burn_dived = liquid.burn().dived(),
          .burn_lasts = liquid.burn().lasts()};
}

JumpRules JumpRulesOf(const world::Land& land, const IslandShape& plain) {
  const world::Jump& jump = land.jump();
  return {.height = jump.height(),
          .rising = land.has_jump() ? jump.rising() : plain.jump.rising,
          .falling = land.has_jump() ? jump.falling() : plain.jump.falling,
          .let_go = jump.let_go(),
          .fastest_fall = jump.fastest_fall(),
          .steering = jump.steering(),
          .coasting = jump.coasting(),
          .early = jump.early(),
          .late = jump.late()};
}

FlightRules FlightRulesOf(const world::Land& land) {
  const world::Flight& flight = land.flight();
  return {.ceiling = land.ceiling(),
          .steering = flight.steering(),
          .coasting = flight.coasting(),
          .lifting = flight.lifting(),
          .clearance = flight.clearance(),
          .lift = flight.lift(),
          .thins = flight.thins(),
          .over_town = flight.over_town(),
          .town_slope = flight.town_slope(),
          .wades = flight.wades()};
}

Town TownFrom(const world::Town& town) {
  Town from{.radius = town.radius(),
            .bulge = town.bulge(),
            .bank_low = town.bank_low(),
            .bank_rise = town.bank_rise(),
            .way_in = town.way_in()};
  if (town.has_palisade()) {
    from.wall_in = kPalisadeIn;
    from.wall_out = kPalisadeOut;
    const world::Size& stake = town.palisade().stake();
    from.wall_height = stake.smallest() + 0.5f * stake.spread();
  } else if (town.has_stone_wall()) {
    const world::StoneWall wall = Filled(town.stone_wall());
    from.wall_in = from.wall_out = wall.thickness() / 2.0f;
    from.wall_height = wall.height();
  }
  return from;
}

TreeSizes TreeSizesOf(const world::Land& land, const IslandShape& plain) {
  const world::Trees& trees = land.trees();
  return {.tall = trees.tall(),
          .giants = trees.giants(),
          .size = SizeFrom(trees.size()),
          .tall_size = SizeFrom(trees.tall_size()),
          .giant_size = SizeFrom(trees.giant_size()),
          .lowest = land.has_trees() ? trees.lowest() : plain.trees.lowest,
          .highest = land.has_trees() ? trees.highest() : plain.trees.highest,
          .share = trees.has_share() ? trees.share() : plain.trees.share};
}

RockScatter RockScatterOf(const world::Land& land) {
  const world::Rocks& rocks = land.rocks();
  return {.spacing = rocks.spacing(),
          .out = rocks.out(),
          .boulders_out = rocks.boulders_out(),
          .chance = rocks.chance(),
          .steep = rocks.steep(),
          .high = rocks.high(),
          .coast = rocks.coast(),
          .most = rocks.most(),
          .boulders = rocks.boulders(),
          .rocky_boulders = rocks.rocky_boulders()};
}

Relief ReliefOf(const world::Land& land, const IslandShape& plain) {
  if (!land.has_relief()) {
    return plain.relief;
  }
  const world::Relief& relief = land.relief();
  return {.height = relief.height(),
          .hills = relief.hills(),
          .peaks = relief.peaks(),
          .hill_scale = relief.hill_scale(),
          .peak_scale = relief.peak_scale(),
          .coast_falls = relief.coast_falls(),
          .sea_floor = relief.sea_floor(),
          .beach_top = relief.beach_top()};
}

Canyons CanyonsOf(const world::Canyons& from) {
  Canyons canyons{.floor = from.floor(),
                  .top = from.top(),
                  .cliff = from.cliff(),
                  .ragged = from.ragged()};
  for (const world::Canyons::Way& way : from.ways()) {
    Canyons::Way& cut =
        canyons.ways.emplace_back(Canyons::Way{.half = way.width() / 2.0f});
    for (const world::Place& place : way.through()) {
      cut.through.push_back({.x = place.x(), .z = place.z()});
    }
  }
  for (const world::Canyons::Court& court : from.courts()) {
    canyons.courts.push_back({.middle = {.x = court.x(), .z = court.z()},
                              .radius = court.radius(),
                              .even = court.even()});
  }
  return canyons;
}

IslandShape ShapeFrom(const world::Land& land) {
  const world::Coast& coast = land.coast();
  const world::Volcano& volcano = land.volcano();
  const world::Lake& lake = land.lake();
  const world::OldWood& wood = land.old_wood();
  std::vector<Terminal> terminals;
  for (const world::Terminal& terminal : land.terminals()) {
    terminals.push_back({.x = terminal.x(), .z = terminal.z()});
  }
  std::vector<LandmarkGround> landmarks;
  for (const world::Landmark& landmark : land.landmarks()) {
    landmarks.push_back({.x = landmark.x(),
                         .z = landmark.z(),
                         .reach = kLandmarkReach * landmark.size()});
  }
  std::vector<Pad> pads =
      land.has_castle() ? PadsOf(land.castle()) : std::vector<Pad>();
  if (land.has_crossing()) {
    std::ranges::move(PadsOf(land.crossing()), std::back_inserter(pads));
  }
  std::vector<Fall> falls;
  for (const world::Fall& fall : land.falls()) {
    falls.push_back(FallOf(fall));
  }
  std::vector<StoreyPlan> storeys;
  if (land.has_castle()) {
    storeys.push_back(PlanOf(land.castle()).walk);
  }
  std::vector<Bridge> bridges;
  for (const RoadBridge& bridge : BridgesOf(land)) {
    bridges.push_back(bridge.deck);
  }
  // Defaults for tests whose world lacks these fields.
  const IslandShape plain;
  return {
      .wading = land.wading(),
      .liquid = SwimRulesOf(land, plain),
      .jump = JumpRulesOf(land, plain),
      .flight = FlightRulesOf(land),
      .dash = {.distance = land.dash().distance(),
               .lasts = land.dash().lasts(),
               .cooldown = land.dash().cooldown()},
      .clearing = land.clearing(),
      .clearing_fade =
          land.has_clearing_fade() ? land.clearing_fade() : plain.clearing_fade,
      .clearing_flat =
          land.has_clearing_flat() ? land.clearing_flat() : plain.clearing_flat,
      .islet = land.islet(),
      .causeway = land.has_causeway()
                      ? Causeway{.width = land.causeway().width(),
                                 .height = land.causeway().height()}
                      : plain.causeway,
      .warp = coast.warp(),
      .stretch = coast.has_stretch() ? coast.stretch() : 1.0f,
      .skerries = coast.skerries(),
      .ridges = land.ridges(),
      .dunes = {.height = land.dunes().height(),
                .apart = land.dunes().apart(),
                .turn = land.dunes().facing() / 360.0f},
      .cone_x = volcano.x(),
      .cone_z = volcano.z(),
      .cone = volcano.height(),
      .crater = volcano.crater(),
      .terraces = land.terraces(),
      .ring = land.ring(),
      .lake = {.across = lake.across(),
               .out = lake.out(),
               .beach = lake.beach(),
               .bed = lake.bed(),
               .dry = lake.dry()},
      .old_wood = {.across = wood.across(),
                   .out = wood.out(),
                   .tall = wood.tall(),
                   .giants = wood.giants(),
                   .wild = WeightsOf(wood.wild()),
                   .wild_heights = HeightsOf(wood.wild())},
      .town = TownFrom(land.town()),
      .trees = TreeSizesOf(land, plain),
      .rocks = RockScatterOf(land),
      .relief = ReliefOf(land, plain),
      .channels = ChannelsOf(land),
      .falls = std::move(falls),
      .sky_islands = SkyIslandsOf(land),
      .crag = land.has_castle() ? CragOf(land.castle()) : Crag(),
      .canyons = CanyonsOf(land.canyons()),
      .pads = std::move(pads),
      .crossing = land.has_crossing() ? GuardedBy(land.crossing()) : Crossing(),
      .storeys = std::move(storeys),
      .bridges = std::move(bridges),
      .rooms = RoomsOf(land.town()),
      .buildings = StandingOn(land),
      .terminals = std::move(terminals),
      .landmarks = std::move(landmarks),
      .wild = WeightsOf(land.wild()),
      .wild_heights = HeightsOf(land.wild()),
  };
}

// The heights are those of the default world seed.
absl::Status CheckBridges(const world::Land& land) {
  constexpr uint32_t kWorldSeed = 1;
  constexpr float kNarrowest = 1.6f;
  constexpr float kShortest = 6.0f;
  constexpr float kLongest = 48.0f;
  constexpr float kSteepest = 0.6f;
  constexpr float kStraight = 1.0f;
  constexpr float kDry = 0.4f;
  constexpr float kClearance = 1.5f;
  constexpr float kApart = 4.0f;
  constexpr float kFromTown = 3.0f;
  const std::vector<RoadBridge> bridges = BridgesOf(land);
  for (int road = 0; road < land.roads_size(); ++road) {
    if (land.roads(road).has_bridge() &&
        std::ranges::none_of(bridges, [road](const RoadBridge& bridge) {
          return bridge.road == road;
        })) {
      const world::Place& first = land.roads(road).through(0);
      return absl::InvalidArgumentError(absl::StrCat(
          land.name(), " has a road from ", first.x(), ", ", first.z(),
          " with a bridge, which crosses no channel with a route"));
    }
  }
  if (bridges.empty()) {
    return absl::OkStatus();
  }
  const IslandShape shape = ShapeFrom(land);
  const auto ground = [&](float x, float z) {
    return NaturalHeight(kWorldSeed + land.seed(), shape, {.x = x, .z = z});
  };
  const float town = land.town().radius() * (1.0f + land.town().bulge());
  for (std::size_t k = 0; k < bridges.size(); ++k) {
    Bridge deck = bridges[k].deck;
    const std::string where =
        absl::StrCat(land.name(), " has a bridge from ", deck.from_x, ", ",
                     deck.from_z, " to ", deck.to_x, ", ", deck.to_z);
    if (deck.width < kNarrowest) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", ", deck.width,
                       " m wide, which needs to be at least ", kNarrowest));
    }
    const float length = deck.length();
    if (length < kShortest || length > kLongest) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", ", length, " m long, which needs to be from ",
                       kShortest, " to ", kLongest));
    }
    if (!bridges[k].whole) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", where its road ends on the way over"));
    }
    if (bridges[k].bend > kStraight) {
      return absl::InvalidArgumentError(absl::StrCat(
          where, ", which its road leaves by ", bridges[k].bend,
          " m on the way over, where ", kStraight, " is the most"));
    }
    if (deck.Steepest() > kSteepest) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", which climbs ", deck.Steepest(),
                       " m a meter, where a walker manages ", kSteepest));
    }
    deck.from_height = ground(deck.from_x, deck.from_z);
    deck.to_height = ground(deck.to_x, deck.to_z);
    if (const float low = std::min(deck.from_height, deck.to_height);
        low < kDry) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", with an end ", low,
                       " m over the sea, which needs to be at least ", kDry));
    }
    if (const float over = deck.Height(length / 2.0f); over < kClearance) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", ", over,
                       " m over the water in the middle, which needs to be at "
                       "least ",
                       kClearance));
    }
    constexpr float kStep = 0.5f;
    for (int i = 0; static_cast<float>(i) * kStep < length; ++i) {
      const auto [x, z] = deck.At(static_cast<float>(i) * kStep, 0.0f);
      if (land.town().radius() > 0.0f && std::hypot(x, z) < town + kFromTown) {
        return absl::InvalidArgumentError(
            absl::StrCat(where, ", which reaches the wall of its town"));
      }
      for (std::size_t other = 0; other < k; ++other) {
        if (bridges[other].deck.Away(x, z, 0.0f) < deck.width + kApart) {
          return absl::InvalidArgumentError(
              absl::StrCat(where, ", which runs into another"));
        }
      }
    }
  }
  return absl::OkStatus();
}

}  // namespace

absl::StatusOr<world::World> ParseWorld(std::string_view text) {
  world::World world;
  if (const absl::Status parsed = ParseText(text, world); !parsed.ok()) {
    return parsed;
  }
  if (const absl::Status lands = CheckLands(world); !lands.ok()) {
    return lands;
  }
  if (const absl::Status trees = CheckTrees(world); !trees.ok()) {
    return trees;
  }
  for (int land = 0; land < world.lands_size(); ++land) {
    if (const absl::Status checked = CheckLand(LandOf(world, land));
        !checked.ok()) {
      return checked;
    }
    if (const absl::Status bridges = CheckBridges(LandOf(world, land));
        !bridges.ok()) {
      return bridges;
    }
  }
  if (const absl::Status continent = CheckContinent(world); !continent.ok()) {
    return continent;
  }
  if (const absl::Status plants = CheckPlants(world); !plants.ok()) {
    return plants;
  }
  if (const absl::Status grass = CheckGrass(world); !grass.ok()) {
    return grass;
  }
  return world;
}

absl::StatusOr<world::World> ReadWorld(const std::string& folder) {
  const std::string path = absl::StrCat(folder, "/world.txtpb");
  const absl::StatusOr<std::string> text = ReadFile(path);
  if (!text.ok()) {
    return text.status();
  }
  absl::StatusOr<world::World> world = ParseWorld(*text);
  if (!world.ok()) {
    return absl::InvalidArgumentError(
        absl::StrCat(path, ", ", world.status().message()));
  }
  UseWorld(*world);
  return world;
}

void UseWorld(const world::World& world) {
  std::map<std::string, int> places;
  for (int land = 0; land < world.lands_size(); ++land) {
    places.emplace(world.lands(land).name(), land);
  }
  std::map<std::string, const world::Biome*> biomes;
  for (const world::Biome& biome : world.biomes()) {
    biomes.emplace(biome.name(), &biome);
  }
  std::vector<Land> lands;
  std::vector<Gate> gates;
  std::vector<world::Biome>& looks = StoredBiomes();
  looks.clear();
  for (int land = 0; land < world.lands_size(); ++land) {
    const world::Land& entry = world.lands(land);
    lands.push_back({.name = entry.name(),
                     .seed = entry.seed(),
                     .dungeon = entry.dungeon(),
                     .battle = entry.battle(),
                     .minimap = !entry.has_minimap() || entry.minimap(),
                     .proper = entry.proper()});
    for (const world::Gate& gate : entry.gates()) {
      gates.push_back({.land = land,
                       .place = {.x = gate.x(), .z = gate.z()},
                       .to = places.at(gate.to()),
                       .facing = FacingOf(entry, gate)});
    }
    const auto biome = biomes.find(entry.biome());
    looks.push_back(biome == biomes.end() ? world::Biome() : *biome->second);
  }
  SetLands(std::move(lands), std::move(gates));
}

const world::Biome& BiomeOf(int land) {
  const std::vector<world::Biome>& biomes = StoredBiomes();
  if (land < 0 || land >= std::ssize(biomes)) {
    static const absl::NoDestructor<world::Biome> kNone;
    return *kNone;
  }
  return biomes[static_cast<std::size_t>(land)];
}

int BattleLandOf(const world::World& world) {
  for (int land = 0; land < world.lands_size(); ++land) {
    if (world.lands(land).battle()) {
      return land;
    }
  }
  return -1;
}

world::Land LandOf(const world::World& world, int land) {
  world::Land own = land < 0 || land >= world.lands_size()
                        ? world.defaults()
                        : Merged(world.defaults(), world.lands(land));
  Named(world, own);
  return own;
}

world::Land LandAt(world::Land land, Place middle) {
  const auto move = [middle](auto& at) {
    at.set_x(at.x() + middle.x);
    at.set_z(at.z() + middle.z);
  };
  const auto move_all = [&move](auto& places) {
    std::ranges::for_each(places, move);
  };
  if (land.has_volcano()) {
    move(*land.mutable_volcano());
  }
  if (land.has_town()) {
    world::Town& town = *land.mutable_town();
    move_all(*town.mutable_campfires());
    move_all(*town.mutable_buildings());
    if (town.has_paving()) {
      for (world::Lane& lane : *town.mutable_paving()->mutable_lanes()) {
        move_all(*lane.mutable_route());
      }
      move_all(*town.mutable_paving()->mutable_squares());
    }
    for (world::Garland& garland : *town.mutable_garlands()) {
      move(*garland.mutable_from());
      move(*garland.mutable_to());
    }
  }
  move_all(*land.mutable_gates());
  for (world::Channel& channel : *land.mutable_channels()) {
    move_all(*channel.mutable_route());
  }
  move_all(*land.mutable_falls());
  move_all(*land.mutable_pastures());
  for (world::Road& road : *land.mutable_roads()) {
    move_all(*road.mutable_through());
  }
  move_all(*land.mutable_landmarks());
  if (land.has_crossing()) {
    move(*land.mutable_crossing());
    move_all(*land.mutable_crossing()->mutable_signposts());
  }
  move_all(*land.mutable_terminals());
  move_all(*land.mutable_sky_islands());
  if (land.has_castle()) {
    // The rest of its plan is from its center.
    move(*land.mutable_castle());
  }
  if (land.has_canyons()) {
    for (world::Canyons::Way& way : *land.mutable_canyons()->mutable_ways()) {
      move_all(*way.mutable_through());
    }
    move_all(*land.mutable_canyons()->mutable_courts());
  }
  return land;
}

IslandShape ShapeOf(const world::World& world, int land) {
  return ShapeFrom(LandOf(world, land));
}

IslandShape PlainShape(const world::World& world) {
  return ShapeFrom(world.defaults());
}

}  // namespace nanommo
