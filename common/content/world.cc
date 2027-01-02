#include "common/content/world.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <map>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/base/no_destructor.h"
#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "google/protobuf/descriptor.h"
#include "google/protobuf/message.h"
#include "google/protobuf/repeated_field.h"

#include "common/content/buildings.h"
#include "common/content/castle.h"
#include "common/content/continent.h"
#include "common/content/crossing.h"
#include "common/content/dungeon.h"
#include "common/content/land_checks.h"
#include "common/content/plants.h"
#include "common/content/plowed_fields.h"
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

// Of a landmark's size, the radius without trees round its middle.
constexpr float kLandmarkReach = 0.5f;

// The pile of stones at the foot of a waymark, and the height of its staff.
constexpr float kWaymarkRadius = 0.5f;
constexpr float kWaymarkTop = 2.1f;

// The course of the wall alone.
Town WallOf(const world::Town& town) {
  Town wall{.radius = town.radius(), .bulge = town.bulge()};
  if (town.corners_size() == std::ssize(wall.corners)) {
    std::ranges::copy(town.corners(), wall.corners.begin());
  }
  return wall;
}

world::Land Merged(const world::Land& defaults, world::Land given) {
  world::Land merged = defaults;
  const google::protobuf::Reflection* reflection = given.GetReflection();
  std::vector<const FieldDescriptor*> fields;
  reflection->ListFields(given, &fields);
  reflection->SwapFields(&merged, &given, fields);
  return merged;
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
    if (!HasPillars(land, gate)) {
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
  std::ranges::transform(land.plowed_fields(), std::back_inserter(buildings),
                         PlowOf);
  for (const world::Waymark& waymark : land.waymarks()) {
    buildings.push_back({.x = waymark.x(),
                         .z = waymark.z(),
                         .half_x = kWaymarkRadius,
                         .round = true,
                         .clear = true,
                         .top = kWaymarkTop,
                         .carries = false});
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
          .wades = flight.wades(),
          .settle = flight.settle(),
          .rest = flight.rest()};
}

Town TownFrom(const world::Town& town) {
  Town from = WallOf(town);
  from.bank_low = town.bank_low();
  from.bank_rise = town.bank_rise();
  from.way_in = town.way_in();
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
                              .even = court.even() || court.has_fort(),
                              .yard = court.has_fort()
                                          ? std::optional(FortOf(court).yard)
                                          : std::nullopt});
  }
  return canyons;
}

LandTable Joined(LandTable table, const std::vector<Tile>& tiles) {
  for (const Tile& tile : tiles) {
    Land& land = table.lands.at(static_cast<std::size_t>(tile.land));
    land.joined = true;
    land.middle = tile.middle;
  }
  for (Gate& gate : table.gates) {
    const Place& middle = table.lands[gate.land].middle;
    gate.place.x += middle.x;
    gate.place.z += middle.z;
  }
  return table;
}

}  // namespace

Fall FallOf(const world::Fall& fall) {
  return {.x = fall.x(),
          .z = fall.z(),
          .facing = fall.facing() * std::numbers::pi_v<float> / 180.0f,
          .height = fall.height(),
          .width = fall.width(),
          .pool = fall.pool()};
}

Dais DaisOf(const world::Canyons::Court& court) {
  const world::Dais& dais = court.dais();
  return {.middle = {.x = court.x(), .z = court.z()},
          .half = dais.half(),
          .rise = dais.rise(),
          .stairs = dais.stairs(),
          .run = dais.run(),
          .pillar = dais.pillar(),
          .pillar_height = dais.pillar_height(),
          .post = dais.post(),
          .post_height = dais.post_height()};
}

Fort FortOf(const world::Canyons::Court& court) {
  const world::Fort& fort = court.fort();
  // Without sines, which differ between machines.
  const float x = fort.ahead().x();
  const float z = fort.ahead().z();
  const float length = std::sqrt(x * x + z * z);
  Fort built{.yard = {.middle = {.x = court.x(), .z = court.z()},
                      .half_wide = fort.wide() / 2.0f,
                      .half_deep = fort.length() / 2.0f},
             .thick = fort.thick(),
             .tall = fort.tall(),
             .gate = fort.gate(),
             .lintel = fort.lintel(),
             .tower = fort.tower(),
             .tower_tall = fort.tower_tall(),
             .rise = fort.rise(),
             .deep = fort.deep(),
             .stairs = fort.stairs(),
             .run = fort.run()};
  if (length > 0.0f) {
    built.yard.ahead = {x / length, z / length};
  }
  return built;
}

WallRange WallToward(const world::Town& town, float x, float z) {
  const float side = WallOf(town).Side({.x = x, .z = z});
  return {.inside = side * (1.0f - town.bulge()),
          .outside = side * (1.0f + town.bulge())};
}

float FarthestWall(const world::Town& town) { return WallOf(town).Farthest(); }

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
  if (const absl::Status continent = CheckContinent(world); !continent.ok()) {
    return continent;
  }
  if (const absl::Status plants = CheckPlants(world); !plants.ok()) {
    return plants;
  }
  if (const absl::Status pastures = CheckPastures(world); !pastures.ok()) {
    return pastures;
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
  LandTable apart;
  std::vector<world::Biome>& looks = StoredBiomes();
  looks.clear();
  for (int land = 0; land < world.lands_size(); ++land) {
    const world::Land& entry = world.lands(land);
    apart.lands.push_back({.name = entry.name(),
                           .seed = entry.seed(),
                           .dungeon = entry.dungeon(),
                           .battle = entry.battle(),
                           .minimap = !entry.has_minimap() || entry.minimap(),
                           .proper = entry.proper()});
    for (const world::Gate& gate : entry.gates()) {
      apart.gates.push_back({.land = land,
                             .place = {.x = gate.x(), .z = gate.z()},
                             .to = places.at(gate.to()),
                             .facing = FacingOf(entry, gate),
                             .pillars = HasPillars(entry, gate)});
    }
    const auto biome = biomes.find(entry.biome());
    looks.push_back(biome == biomes.end() ? world::Biome() : *biome->second);
  }
  LandTable joined = Joined(apart, TilesOf(world));
  SetLands(std::move(apart), std::move(joined));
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
  move_all(*land.mutable_plowed_fields());
  move_all(*land.mutable_waymarks());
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
  for (dungeon::Stage& stage : *land.mutable_stages()) {
    move_all(*stage.mutable_devices());
    if (stage.has_back()) {
      move(*stage.mutable_back());
    }
  }
  if (land.has_canyons()) {
    for (world::Canyons::Way& way : *land.mutable_canyons()->mutable_ways()) {
      move_all(*way.mutable_through());
    }
    move_all(*land.mutable_canyons()->mutable_courts());
  }
  return land;
}

Grove GroveOf(const world::Land& land) {
  Grove grove{.trees = TreeSizesOf(land, IslandShape()),
              .wild = WeightsOf(land.wild()),
              .wild_heights = HeightsOf(land.wild())};
  // An old wood has all of the tall ones.
  if (land.old_wood().across() > 0.0f) {
    grove.trees.tall = 0.0f;
    grove.trees.giants = 0.0f;
  }
  return grove;
}

IslandShape ShapeOf(const world::Land& land) {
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
  std::ranges::transform(land.plowed_fields(), std::back_inserter(landmarks),
                         GroundOf);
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
    BlockDevices(land, storeys.back());
  }
  for (const world::Canyons::Court& court : land.canyons().courts()) {
    if (court.has_fort()) {
      storeys.push_back(PlanOf(FortOf(court), land.canyons().floor()));
    }
    if (!court.has_dais()) {
      continue;
    }
    // Level ground, since its rubble would come through the stairs.
    constexpr float kLevel = 0.5f;
    constexpr float kFade = 2.0f;
    const Dais dais = DaisOf(court);
    const float floor = land.canyons().floor();
    pads.push_back({.x = court.x(),
                    .z = court.z(),
                    .radius = dais.reach() + kLevel,
                    .height = floor,
                    .fade = kFade});
    storeys.push_back(PlanOf(dais, floor));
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
               .dry = lake.dry(),
               .ragged = lake.ragged()},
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

IslandShape ShapeOf(const world::World& world, int land) {
  return ShapeOf(LandOf(world, land));
}

IslandShape PlainShape(const world::World& world) {
  return ShapeOf(world.defaults());
}

}  // namespace nanommo
