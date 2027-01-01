#include "common/content/land_checks.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <numbers>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "google/protobuf/descriptor.h"
#include "google/protobuf/message.h"

#include "common/content/biome_checks.h"
#include "common/content/buildings.h"
#include "common/content/castle.h"
#include "common/content/crossing.h"
#include "common/content/dungeon.h"
#include "common/content/roads.h"
#include "common/content/sky_islands.h"
#include "common/content/world.h"
#include "common/terrain/dais.h"
#include "common/terrain/fort.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

namespace {

using google::protobuf::FieldDescriptor;
using Biomes = std::map<std::string, const world::Biome*>;
using LandsByName = std::map<std::string, const world::Land*>;

// Meters from the middle of a lake to dry land on any seed, whose noise moves
// the shore.
float ReachOf(const world::Lake& lake) {
  constexpr float kBeach = 2.25f;
  return lake.across() / 2.0f + kBeach;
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
        field->name() == "castle" || field->name() == "stages") {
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

absl::Status CheckNumbers(const world::Land& land) {
  return NoneBelowZero(land, land.name(), "");
}

absl::Status CheckRelief(const world::Land& land) {
  const std::string_view name = land.name();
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
  if (land.has_dunes() &&
      (land.dunes().apart() <= 0.0f || land.dunes().height() <= 0.0f)) {
    return absl::InvalidArgumentError(absl::StrCat(
        name, " has dunes with a height of ", land.dunes().height(),
        " and an apart of ", land.dunes().apart(),
        ", which both need to be above zero"));
  }
  return absl::OkStatus();
}

absl::Status CheckLiquid(const world::Land& land) {
  if (!land.has_liquid()) {
    return absl::OkStatus();
  }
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
  if (!land.has_jump()) {
    return absl::OkStatus();
  }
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
  if (land.ceiling() <= 0.0f) {
    return absl::OkStatus();
  }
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
        std::pair{flight.town_slope(), "town_slope"},
        std::pair{flight.settle(), "settle"}}) {
    if (value <= 0.0f) {
      return wrong(name, " of ", value, ", which needs to be above 0");
    }
  }
  return absl::OkStatus();
}

absl::Status CheckDash(const world::Land& land) {
  if (!land.has_dash()) {
    return absl::OkStatus();
  }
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

absl::Status CheckLilies(const world::Land& land) {
  const world::Lilies& lilies = land.lake().lilies();
  const std::string where = absl::StrCat(land.name(), " has lake.lilies ");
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

absl::Status CheckKeep(const world::Land& land) {
  return land.has_castle() ? CheckCastle(land.castle(), land.name())
                           : absl::OkStatus();
}

// The terrain divides by the bank width and the length of each segment.
absl::Status CheckChannels(const world::Land& land) {
  const std::string_view name = land.name();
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
  return absl::OkStatus();
}

absl::Status CheckWoods(const world::Land& land) {
  const std::string_view name = land.name();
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
  return absl::OkStatus();
}

absl::Status CheckCorners(const world::Land& land) {
  const std::string_view name = land.name();
  const world::Town& town = land.town();
  if (!town.corners().empty() && town.corners_size() != 4) {
    return absl::InvalidArgumentError(
        absl::StrCat(name, "'s town has ", town.corners_size(),
                     " corners, where a square wall has 4"));
  }
  for (const float corner : town.corners()) {
    if (corner <= 0.0f || corner > town.radius()) {
      return absl::InvalidArgumentError(absl::StrCat(
          name, "'s town has a corner with a radius of ", corner,
          " m, which needs to be above 0 and up to that of the town, ",
          town.radius()));
    }
  }
  return absl::OkStatus();
}

// The seed picks the direction of a lake, which leaves its distance to check.
absl::Status CheckCampfires(const world::Land& land) {
  const world::Lake& lake = land.lake();
  const world::Town& town = land.town();
  for (const world::Place& fire : town.campfires()) {
    const float out = std::hypot(fire.x(), fire.z());
    const std::string where = absl::StrCat(land.name(), " has a campfire at ",
                                           fire.x(), ", ", fire.z());
    if (lake.across() > 0.0f && std::abs(out - lake.out()) < ReachOf(lake)) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", where its lake can be"));
    }
    if (out >= WallToward(town, fire.x(), fire.z()).inside) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", outside its town"));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckTerminals(const world::Land& land) {
  const world::Town& town = land.town();
  for (const world::Terminal& terminal : land.terminals()) {
    const std::string where = absl::StrCat(land.name(), "'s terminal at ",
                                           terminal.x(), ", ", terminal.z());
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
        std::hypot(terminal.x(), terminal.z()) <
            WallToward(town, terminal.x(), terminal.z()).outside) {
      return absl::InvalidArgumentError(absl::StrCat(where, " is in its town"));
    }
    if (land.has_crossing() && std::hypot(terminal.x() - land.crossing().x(),
                                          terminal.z() - land.crossing().z()) <
                                   GuardedBy(land.crossing()).radius) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, " is at its crossing"));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckFalls(const world::Land& land) {
  const world::Town& town = land.town();
  const float middle = std::max(land.clearing(), FarthestWall(town));
  const world::Lake& lake = land.lake();
  for (const world::Fall& given : land.falls()) {
    const Fall fall = FallOf(given);
    const std::string where = absl::StrCat(land.name(), " has a fall at ",
                                           given.x(), ", ", given.z());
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
    if (lake.across() > 0.0f &&
        std::abs(out - lake.out()) < ReachOf(lake) + reach) {
      return absl::InvalidArgumentError(
          absl::StrCat(where, ", whose hill and pool reach ", reach,
                       " m from it, to where its lake can be"));
    }
  }
  return absl::OkStatus();
}

// Whether a dais leaves room to walk round it, between its pillars and up its
// stairs, and its posts stand along its sides.
bool Fits(const world::Canyons::Court& court) {
  constexpr float kAround = 3.0f;
  constexpr float kSteepest = 0.6f;
  constexpr float kNarrowest = 2.0f;
  const Dais dais = DaisOf(court);
  return dais.pillar > 0.0f && dais.pillar_height > 0.0f && dais.rise > 0.0f &&
         dais.rise <= kSteepest * dais.run && dais.stairs >= kNarrowest &&
         dais.stairs <= 2.0f * (dais.half - dais.pillar) &&
         (dais.post <= 0.0f ||
          (dais.post_height > 0.0f && dais.beside() <= dais.half)) &&
         std::max(dais.reach(), std::numbers::sqrt2_v<float> * dais.half) +
                 kAround <=
             court.radius();
}

// Whether a fort leaves room to fight in its yard, to pass its gate and to go
// up its stairs.
bool Holds(const Fort& fort) {
  constexpr float kYard = 8.0f;
  constexpr float kSteepest = 0.6f;
  constexpr float kNarrowest = 3.0f;
  constexpr float kOverhead = 3.0f;
  const TurnedBox& yard = fort.yard;
  return fort.thick > 0.0f && fort.lintel >= kOverhead &&
         fort.tall > fort.lintel && fort.tower_tall >= fort.tall &&
         fort.tower >= fort.thick && fort.gate >= kNarrowest &&
         fort.gate / 2.0f + fort.tower < yard.half_wide && fort.rise > 0.0f &&
         fort.rise <= kSteepest * fort.run && fort.stairs >= kNarrowest &&
         fort.stairs <= 2.0f * yard.half_wide && fort.deep > 0.0f &&
         fort.foot() + kYard <= yard.half_deep;
}

absl::Status CheckCanyons(const world::Land& land) {
  if (!land.has_canyons()) {
    return absl::OkStatus();
  }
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
    if (court.has_fort()) {
      if (std::hypot(court.fort().ahead().x(), court.fort().ahead().z()) <=
          0.0f) {
        return wrong("with a fort whose gate faces nowhere");
      }
      if (!Holds(FortOf(court))) {
        return wrong(
            "with a fort whose yard, gate or stairs are too narrow or too "
            "steep");
      }
      continue;
    }
    if (court.radius() <= canyons.ragged()) {
      return wrong("with a court that is closed");
    }
    if (court.has_dais() && !Fits(court)) {
      return wrong("with a dais that is too steep, too narrow or too wide");
    }
  }
  return absl::OkStatus();
}

absl::Status CheckWall(const world::Land& land) {
  const std::string_view name = land.name();
  const world::Town& town = land.town();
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
  const float farthest = FarthestWall(town);
  const world::Lake& lake = land.lake();
  const float shore = lake.out() - ReachOf(lake);
  if (lake.across() > 0.0f && shore <= farthest) {
    return absl::InvalidArgumentError(
        absl::StrCat(name, "'s town, out to ", farthest,
                     " m, runs into its lake, from ", shore, " m out"));
  }
  return absl::OkStatus();
}

// A gate and the place where players arrive have to be clear of the wall.
absl::Status CheckGates(const world::Land& land) {
  const world::Town& town = land.town();
  if (town.radius() <= 0.0f) {
    return absl::OkStatus();
  }
  for (const world::Gate& gate : land.gates()) {
    const float out = std::hypot(gate.x(), gate.z());
    const float reach = kGateRadius + kArrival;
    const auto [inside, outside] = WallToward(town, gate.x(), gate.z());
    if (out + reach > inside && out - reach < outside) {
      return absl::InvalidArgumentError(absl::StrCat(
          land.name(), "'s town wall, from ", inside, " to ", outside,
          " m out, runs across its gate at ", gate.x(), ", ", gate.z()));
    }
  }
  return absl::OkStatus();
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
  const IslandShape shape = ShapeOf(land);
  const auto ground = [&](float x, float z) {
    return NaturalHeight(kWorldSeed + land.seed(), shape, {.x = x, .z = z});
  };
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
      if (land.town().radius() > 0.0f &&
          std::hypot(x, z) <
              WallToward(land.town(), x, z).outside + kFromTown) {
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

absl::Status CheckDefaults(const world::Land& defaults) {
  if (!defaults.name().empty() || defaults.seed() != 0 || defaults.dungeon() ||
      defaults.battle() || !defaults.biome().empty() ||
      !defaults.gates().empty() || defaults.has_crossing() ||
      defaults.has_minimap()) {
    return absl::InvalidArgumentError(
        "the defaults are for all lands' islands, without a name, seed, "
        "kind, biome, gates, crossing or minimap");
  }
  return absl::OkStatus();
}

absl::StatusOr<Biomes> BiomesOf(const world::World& world) {
  Biomes biomes;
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
  return biomes;
}

absl::StatusOr<LandsByName> NamesOf(const world::World& world,
                                    const Biomes& biomes) {
  LandsByName lands;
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
  }
  return lands;
}

// Open lands, dungeons and the one that the factions fight in.
absl::Status CheckKinds(const world::World& world) {
  int battles = 0;
  for (const world::Land& land : world.lands()) {
    if (land.dungeon() && land.battle()) {
      return absl::InvalidArgumentError(absl::StrCat(
          land.name(),
          " is a dungeon and the battle land, which can't be both"));
    }
    if (land.open_s() > 0 && !land.dungeon()) {
      return absl::InvalidArgumentError(absl::StrCat(
          land.name(), " has an open_s, which only a dungeon can have"));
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
  return absl::OkStatus();
}

// Gates lead to another land of the file and back.
absl::Status CheckWays(const world::Land& land, const LandsByName& lands,
                       const Biomes& biomes) {
  for (const world::Gate& gate : land.gates()) {
    const auto to = lands.find(gate.to());
    if (to == lands.end() || gate.to() == land.name()) {
      return absl::InvalidArgumentError(
          absl::StrCat(land.name(), " has a gate to \"", gate.to(),
                       "\", which isn't another land in the file"));
    }
    if (std::ranges::none_of(to->second->gates(), [&](const world::Gate& back) {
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
  return absl::OkStatus();
}

}  // namespace

absl::Status CheckLands(const world::World& world) {
  if (absl::Status defaults = CheckDefaults(world.defaults()); !defaults.ok()) {
    return defaults;
  }
  const absl::StatusOr<Biomes> biomes = BiomesOf(world);
  if (!biomes.ok()) {
    return biomes.status();
  }
  if (world.lands().empty()) {
    return absl::InvalidArgumentError("the world has no lands");
  }
  const absl::StatusOr<LandsByName> lands = NamesOf(world, *biomes);
  if (!lands.ok()) {
    return lands.status();
  }
  if (absl::Status kinds = CheckKinds(world); !kinds.ok()) {
    return kinds;
  }
  for (const world::Land& land : world.lands()) {
    if (absl::Status ways = CheckWays(land, *lands, *biomes); !ways.ok()) {
      return ways;
    }
  }
  return absl::OkStatus();
}

absl::Status CheckLand(const world::Land& land) {
  // In this order, as later checks calculate with the numbers of earlier ones.
  for (const auto& check :
       {CheckNumbers,   CheckRelief,    CheckLiquid,  CheckJump,
        CheckFlight,    CheckDash,      CheckLilies,  CheckKeep,
        CheckStages,    CheckChannels,  CheckWoods,   CheckCorners,
        CheckCampfires, CheckBuildings, CheckStreets, CheckTerminals,
        CheckFalls,     CheckCrossing,  CheckCanyons, CheckSkyIslands,
        CheckWall,      CheckGates,     CheckBridges}) {
    if (absl::Status sound = check(land); !sound.ok()) {
      return sound;
    }
  }
  return absl::OkStatus();
}

absl::Status CheckPastures(const world::World& world) {
  std::set<std::string> bare;
  for (const world::Biome& biome : world.biomes()) {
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

}  // namespace nanommo
