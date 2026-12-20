#include "common/content/world.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <map>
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
#include "common/content/text.h"
#include "common/content/trees.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

using google::protobuf::FieldDescriptor;

// In metres, how far in from the wall's line a palisade's rails stand, and
// how far out its logs lean at a player's height.
constexpr float kPalisadeIn = 0.45f;
constexpr float kPalisadeOut = 0.7f;

// How far from the beach's edge the lake's bank can reach, with the noise
// that pushes its shore in and out, in metres.
constexpr float kLakeBeach = 2.25f;

// A fall as the terrain takes it, its facing in radians.
Fall FallOf(const world::Fall& fall) {
  return {.x = fall.x(),
          .z = fall.z(),
          .facing = fall.facing() * std::numbers::pi_v<float> / 180.0f,
          .height = fall.height(),
          .width = fall.width(),
          .pool = fall.pool()};
}

// What's wrong with a land's falls, such as one whose height or width is 0,
// one whose stream is as wide as its pool or wider, which it would fall past
// the sides of, or one whose hill and pool, as far as the corners of its
// hill's top, reach into the middle, the town, a gate or the lake.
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

// The defaults with each part that the land's entry gives in their place.
world::Land Merged(const world::Land& defaults, world::Land given) {
  world::Land merged = defaults;
  const google::protobuf::Reflection* reflection = given.GetReflection();
  std::vector<const FieldDescriptor*> fields;
  reflection->ListFields(given, &fields);
  reflection->SwapFields(&merged, &given, fields);
  return merged;
}

// The first number below zero in the message, with where it is, such as
// lake.across. Places can be below zero, as can the bed of a lake or a
// channel and the sea floor, which are under the sea.
absl::Status NoneBelowZero(const google::protobuf::Message& message,
                           std::string_view land, const std::string& path) {
  const google::protobuf::Reflection* reflection = message.GetReflection();
  std::vector<const FieldDescriptor*> fields;
  reflection->ListFields(message, &fields);
  for (const FieldDescriptor* field : fields) {
    if (field->name() == "x" || field->name() == "z" ||
        field->name() == "facing" || field->name() == "bed" ||
        field->name() == "sea_floor") {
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

// What's wrong with a land's island, with the defaults filled in.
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
  // The terrain divides the distance past a channel's bed by its banks, and
  // a place's share of a leg of its route by the leg's length, which a banks
  // of 0 or two places in a row at one spot leave at 0.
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
  if (land.trees().tall() + land.trees().giants() > 1.0f ||
      land.old_wood().tall() + land.old_wood().giants() > 1.0f) {
    return absl::InvalidArgumentError(absl::StrCat(
        name, " has more than all of its trees growing tall or into giants"));
  }
  const world::Lake& lake = land.lake();
  const world::Town& town = land.town();
  // The wall's nearest and furthest from the middle, as it bulges.
  const float inside = town.radius() * (1.0f - town.bulge());
  const float outside = town.radius() * (1.0f + town.bulge());
  // Where the lake's water and beach can reach, at whatever angle the seed
  // puts it.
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
  if (const absl::Status falls = CheckFalls(land); !falls.ok()) {
    return falls;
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
  // A player who comes through a gate comes out kArrival past its middle,
  // inside the wall and off its bank.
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

// A colour of a sky, as red, green and blue, which `required` says it can't
// leave out.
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
  // The sun's place is the day's alone, as the time of day moves it.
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
  if (sky.fog_near() < 0.0f || sky.fog_far() <= sky.fog_near()) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", biome, " biome's ", when, " sky has fog from ", sky.fog_near(),
        " to ", sky.fog_far(), " m, which needs to go out from 0 or more"));
  }
  return absl::OkStatus();
}

absl::Status CheckBiome(const world::Biome& biome) {
  const std::string& name = biome.name();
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

// What's wrong with the lands' names, kinds, biomes and gates.
absl::Status CheckLands(const world::World& world) {
  const world::Land& defaults = world.defaults();
  if (!defaults.name().empty() || defaults.seed() != 0 || defaults.dungeon() ||
      defaults.battle() || !defaults.biome().empty() ||
      !defaults.gates().empty() || defaults.has_minimap()) {
    return absl::InvalidArgumentError(
        "the defaults are for all lands' islands, without a name, seed, "
        "kind, biome, gates or minimap");
  }
  std::set<std::string> biomes;
  for (const world::Biome& biome : world.biomes()) {
    if (biome.name().empty() || !biomes.insert(biome.name()).second) {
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
    }
    if (land.dungeon() && land.gates().empty()) {
      return absl::InvalidArgumentError(absl::StrCat(
          land.name(), " is a dungeon without a gate, which is its way out"));
    }
  }
  return absl::OkStatus();
}

// Each land's biome, by its place in Lands(), which UseWorld sets.
std::vector<world::Biome>& StoredBiomes() {
  static absl::NoDestructor<std::vector<world::Biome>> biomes;
  return *biomes;
}

IslandShape ShapeFrom(const world::Land& land) {
  const auto size = [](const world::Size& size) {
    return Size{.smallest = size.smallest(), .spread = size.spread()};
  };
  const world::Coast& coast = land.coast();
  const world::Volcano& volcano = land.volcano();
  const world::Lake& lake = land.lake();
  const world::OldWood& wood = land.old_wood();
  const world::Town& town = land.town();
  const world::Trees& trees = land.trees();
  const world::Rocks& rocks = land.rocks();
  const world::Relief& relief = land.relief();
  std::vector<Footprint> buildings;
  for (const world::Building& building : town.buildings()) {
    for (const Footprint& footprint : FootprintsOf(Filled(building), town)) {
      buildings.push_back(footprint);
    }
  }
  // A gate's pillars stand in players' way as a building does.
  for (const world::Gate& gate : land.gates()) {
    for (const float sx : {-1.0f, 1.0f}) {
      for (const float sz : {-1.0f, 1.0f}) {
        buildings.push_back({.x = gate.x() + sx * kGatePillars,
                             .z = gate.z() + sz * kGatePillars,
                             .half_x = kGatePillarRadius,
                             .round = true});
      }
    }
  }
  // How far either side of its line the town's wall is in players' way: a
  // palisade's logs, which lean out, and a stone wall's thickness.
  float wall_in = 0.0f;
  float wall_out = 0.0f;
  if (town.has_palisade()) {
    wall_in = kPalisadeIn;
    wall_out = kPalisadeOut;
  } else if (town.has_stone_wall()) {
    wall_in = wall_out = Filled(town.stone_wall()).thickness() / 2.0f;
  }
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
  std::vector<Fall> falls;
  for (const world::Fall& fall : land.falls()) {
    falls.push_back(FallOf(fall));
  }
  const auto weights =
      [](const google::protobuf::RepeatedPtrField<world::Wild>& wild) {
        std::vector<uint32_t> weights;
        for (const world::Wild& grows : wild) {
          weights.push_back(grows.weight());
        }
        return weights;
      };
  // A world without these parts, such as the empty one of a test or tool that
  // reads no world file, keeps the numbers the code had before the file held
  // them, which IslandShape's defaults are.
  const IslandShape plain;
  return {
      .wading = land.wading(),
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
                   .wild = weights(wood.wild())},
      .town = {.radius = town.radius(),
               .bulge = town.bulge(),
               .bank_low = town.bank_low(),
               .bank_rise = town.bank_rise(),
               .way_in = town.way_in(),
               .wall_in = wall_in,
               .wall_out = wall_out},
      .trees = {.tall = trees.tall(),
                .giants = trees.giants(),
                .size = size(trees.size()),
                .tall_size = size(trees.tall_size()),
                .giant_size = size(trees.giant_size()),
                .lowest =
                    land.has_trees() ? trees.lowest() : plain.trees.lowest,
                .highest =
                    land.has_trees() ? trees.highest() : plain.trees.highest},
      .rocks = {.spacing = rocks.spacing(),
                .out = rocks.out(),
                .boulders_out = rocks.boulders_out(),
                .chance = rocks.chance(),
                .steep = rocks.steep(),
                .high = rocks.high(),
                .coast = rocks.coast(),
                .most = rocks.most(),
                .boulders = rocks.boulders(),
                .rocky_boulders = rocks.rocky_boulders()},
      .relief = land.has_relief() ? Relief{.height = relief.height(),
                                           .hills = relief.hills(),
                                           .peaks = relief.peaks(),
                                           .hill_scale = relief.hill_scale(),
                                           .peak_scale = relief.peak_scale(),
                                           .coast_falls = relief.coast_falls(),
                                           .sea_floor = relief.sea_floor(),
                                           .beach_top = relief.beach_top()}
                                  : plain.relief,
      .channels = std::move(channels),
      .falls = std::move(falls),
      .buildings = std::move(buildings),
      .wild = weights(land.wild()),
  };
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
                     .minimap = !entry.has_minimap() || entry.minimap()});
    for (const world::Gate& gate : entry.gates()) {
      gates.push_back({.land = land,
                       .place = {.x = gate.x(), .z = gate.z()},
                       .to = places.at(gate.to())});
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

IslandShape ShapeOf(const world::World& world, int land) {
  return ShapeFrom(LandOf(world, land));
}

IslandShape PlainShape(const world::World& world) {
  return ShapeFrom(world.defaults());
}

}  // namespace nanommo
