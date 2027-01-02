#include "common/content/continent.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"
#include "google/protobuf/repeated_ptr_field.h"

#include "common/content/roads.h"
#include "common/content/trees.h"
#include "common/content/world.h"

namespace nanommo {

namespace {

// Meters that a tile's part of a road goes on past the seam.
constexpr float kPastSeam = 6.0f;

int IndexOf(const world::World& world, const std::string& name) {
  const auto land = std::ranges::find(
      world.lands(), name, [](const world::Land& each) { return each.name(); });
  return land == world.lands().end()
             ? -1
             : static_cast<int>(land - world.lands().begin());
}

float SeamAt(const world::Continent& continent, int neck) {
  return continent.tiles(neck + 1).z() - kTileSize / 2.0f;
}

// Both roads as one, for a curve without a kink at the seam.
std::vector<Place> LineOf(const world::Continent::Neck& neck) {
  world::Road whole = neck.north();
  whole.mutable_through()->DeleteSubrange(whole.through_size() - 1, 1);
  whole.MergeFrom(neck.south());
  return CurveOf(whole);
}

std::vector<Place> Between(const std::vector<Place>& line, float north,
                           float south) {
  std::vector<Place> part;
  std::ranges::copy_if(line, std::back_inserter(part),
                       [north, south](const Place& place) {
                         return place.z >= north && place.z <= south;
                       });
  return part;
}

// A neck as one of the two tiles has it.
struct NeckOf {
  const world::Continent::Neck& neck;
  // The tile's part of the road.
  const world::Road& road;
  float seam = 0.0f;
  // The road from one land to the other.
  std::vector<Place> line;
  const world::Continent::Tile& north;
  const world::Continent::Tile& south;
};

// From north to south.
std::vector<NeckOf> NecksOf(const world::World& world, const Tile& tile) {
  std::vector<NeckOf> necks;
  const world::Continent& continent = world.continent();
  for (int k = 0; k < continent.necks_size(); ++k) {
    const world::Continent::Neck& neck = continent.necks(k);
    const float seam = SeamAt(continent, k);
    if (std::abs(tile.middle.z - seam) < kTileSize) {
      necks.push_back(
          {.neck = neck,
           .road = tile.middle.z < seam ? neck.north() : neck.south(),
           .seam = seam,
           .line = LineOf(neck),
           .north = continent.tiles(k),
           .south = continent.tiles(k + 1)});
    }
  }
  return necks;
}

// With a point about each 5 m, as each corner of a tile takes the distance to
// it.
std::vector<Place> Raised(const NeckOf& mine) {
  constexpr std::size_t kEach = 5;
  const std::vector<Place> line =
      Between(mine.line, mine.neck.north_z(), mine.neck.south_z());
  std::vector<Place> points;
  for (std::size_t k = 0; k < line.size(); ++k) {
    if (k % kEach == 0 || k + 1 == line.size() || line[k].z == mine.seam) {
      points.push_back(line[k]);
    }
  }
  return points;
}

NeckRelief ReliefBy(const world::World& world,
                    const world::Continent::Tile& tile,
                    const world::Land& land) {
  const IslandShape shape = ShapeOf(world, IndexOf(world, tile.land()));
  return {.land_seed = land.seed(),
          .middle = {.x = tile.x(), .z = tile.z()},
          .hills = shape.relief.hills,
          .hill_scale = shape.relief.hill_scale,
          .dunes = shape.dunes};
}

// The lands that the trees of a neck are from, with a made up one for each of
// the stretches.
struct Wooded {
  world::Land land;
  float at = 0.0f;
};

std::vector<Wooded> WoodedOf(const world::World& world, const NeckOf& mine) {
  std::vector<Wooded> all;
  const int north = IndexOf(world, mine.north.land());
  const int south = IndexOf(world, mine.south.land());
  all.push_back({.land = LandOf(world, north)});
  for (const world::Continent::Stretch& stretch : mine.neck.stretches()) {
    world::Land between = all.front().land;
    between.clear_old_wood();
    between.mutable_trees()->MergeFrom(stretch.trees());
    *between.mutable_wild() = stretch.wild();
    Named(world, *between.mutable_wild());
    all.push_back({.land = std::move(between), .at = stretch.at()});
  }
  all.push_back({.land = LandOf(world, south), .at = 1.0f});
  return all;
}

// A few points past the seam, for the road to be whole up to it.
std::vector<Place> InTile(const std::vector<Place>& line, const Tile& tile) {
  constexpr float kReach = kTileSize / 2.0f + kPastSeam;
  return Between(line, tile.middle.z - kReach, tile.middle.z + kReach);
}

absl::Status CheckRoad(const world::Road& road, const std::string& where,
                       const world::Continent::Tile& tile) {
  if (road.through_size() < 2 || !(road.width() > 0.0f)) {
    return absl::InvalidArgumentError(absl::StrCat(
        where, " has a road ", road.width(), " m wide through ",
        road.through_size(),
        " places, which needs a width above 0 and two places or more"));
  }
  if (road.lanterns() != 0.0f && road.lanterns() < road.width()) {
    return absl::InvalidArgumentError(
        absl::StrCat(where, " has a road with a lantern each ", road.lanterns(),
                     " m, which needs to be the width or more"));
  }
  for (int k = 0; k < road.through_size(); ++k) {
    const world::Place& place = road.through(k);
    const std::string at =
        absl::StrCat(where, " has a road through ", place.x(), ", ", place.z());
    if (std::max(std::abs(place.x() - tile.x()),
                 std::abs(place.z() - tile.z())) > kTileSize / 2.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat(at, ", which is outside of ", tile.land()));
    }
    if (k > 0 && place.z() <= road.through(k - 1).z()) {
      return absl::InvalidArgumentError(
          absl::StrCat(at, ", which needs to be south of the place before it"));
    }
  }
  return absl::OkStatus();
}

absl::Status CheckNeck(const world::World& world, int index) {
  const world::Continent& continent = world.continent();
  const world::Continent::Neck& neck = continent.necks(index);
  const world::Continent::Tile& north = continent.tiles(index);
  const world::Continent::Tile& south = continent.tiles(index + 1);
  const std::string where =
      absl::StrCat("the neck from ", north.land(), " to ", south.land());
  const auto wrong = [&where](const auto&... parts) {
    return absl::InvalidArgumentError(absl::StrCat(where, parts...));
  };
  if (!(neck.width() > 0.0f) || !(neck.height() > 0.0f)) {
    return wrong(" is ", neck.width(), " m wide and ", neck.height(),
                 " m high, which need to be above 0");
  }
  for (const auto& [road, tile] :
       {std::pair{&neck.north(), &north}, std::pair{&neck.south(), &south}}) {
    if (absl::Status checked = CheckRoad(*road, where, *tile); !checked.ok()) {
      return checked;
    }
  }
  const float seam = SeamAt(continent, index);
  const world::Place& before =
      neck.north().through(neck.north().through_size() - 1);
  const world::Place& after = neck.south().through(0);
  if (before.x() != after.x() || before.z() != seam || after.z() != seam) {
    return wrong(" has roads that end at ", before.x(), ", ", before.z(),
                 " and start at ", after.x(), ", ", after.z(),
                 ", which need to meet at the seam, where z is ", seam);
  }
  const float first = neck.north().through(0).z();
  const float last = neck.south().through(neck.south().through_size() - 1).z();
  if (neck.north_z() < first || neck.north_z() >= seam ||
      neck.south_z() <= seam || neck.south_z() > last) {
    return wrong(" goes from ", neck.north_z(), " to ", neck.south_z(),
                 ", which needs to be along the road from ", first, " to ",
                 last, " and over the seam at ", seam);
  }
  float before_it = 0.0f;
  for (const world::Continent::Stretch& stretch : neck.stretches()) {
    if (!(stretch.at() > before_it) || !(stretch.at() < 1.0f)) {
      return wrong(" has a stretch at ", stretch.at(),
                   ", which needs to be between 0 and 1 and in order");
    }
    before_it = stretch.at();
    if (stretch.wild().empty() || stretch.soil() == 0 ||
        stretch.patches() == 0) {
      return wrong(" has a stretch at ", stretch.at(),
                   ", which needs a species, soil and patches");
    }
    if (absl::Status wild = CheckWild(world, stretch.wild(), where);
        !wild.ok()) {
      return wild;
    }
    const world::Turf& turf = stretch.turf();
    if (turf.cover() < 0.0f || turf.cover() > 1.0f || turf.tall() < 0.0f ||
        turf.tall() > 1.0f || turf.tips_size() > 3) {
      return wrong(" has a stretch at ", stretch.at(),
                   " whose turf has a cover or a share of tall grass out of 0 "
                   "to 1, or more than 3 colors of tips");
    }
  }
  const auto burns = [&world](const world::Continent::Tile& tile) {
    return LandOf(world, IndexOf(world, tile.land())).liquid().burn().afloat() >
           0.0f;
  };
  if (!neck.has_dyke()) {
    return burns(north) == burns(south)
               ? absl::OkStatus()
               : wrong(
                     " has water on one side and lava on the other, which "
                     "need a dyke between them");
  }
  const world::Continent::Dyke& dyke = neck.dyke();
  if (!(dyke.width() > 0.0f) || !(dyke.lowest() > 0.0f) ||
      dyke.highest() < dyke.lowest()) {
    return wrong(" has a dyke ", dyke.width(), " m wide and from ",
                 dyke.lowest(), " to ", dyke.highest(),
                 " m high, which need to be above 0 and go up");
  }
  if (dyke.gap() <= std::max(neck.north().width(), neck.south().width()) ||
      dyke.gap() >= neck.width()) {
    return wrong(" has a dyke with a gap of ", dyke.gap(),
                 " m, which needs to be wider than the road and narrower than "
                 "the neck");
  }
  return absl::OkStatus();
}

}  // namespace

absl::Status CheckContinent(const world::World& world) {
  if (!world.has_continent()) {
    return absl::OkStatus();
  }
  const world::Continent& continent = world.continent();
  const auto wrong = [](const auto&... parts) {
    return absl::InvalidArgumentError(absl::StrCat("the continent ", parts...));
  };
  if (continent.tiles_size() < 2 ||
      continent.necks_size() != continent.tiles_size() - 1) {
    return wrong("has ", continent.tiles_size(), " tiles and ",
                 continent.necks_size(),
                 " necks, which needs two tiles or more and a neck between "
                 "each two");
  }
  if (!(continent.sea_floor() < 0.0f)) {
    return wrong("has a sea_floor at ", continent.sea_floor(),
                 ", which needs to be below 0");
  }
  std::set<std::string> lands;
  for (int k = 0; k < continent.tiles_size(); ++k) {
    const world::Continent::Tile& tile = continent.tiles(k);
    const int index = IndexOf(world, tile.land());
    if (index < 0 || !lands.insert(tile.land()).second) {
      return wrong("has a tile of \"", tile.land(),
                   "\", which isn't in the file or has one already");
    }
    if (world.lands(index).dungeon() || world.lands(index).battle()) {
      return wrong("has a tile of ", tile.land(),
                   ", which players have copies of or a server for");
    }
    // Whole cells, and small enough for a float to have the places in it.
    if (std::fmod(tile.x(), kTileSize) != 0.0f ||
        std::fmod(tile.z(), kTileSize) != 0.0f) {
      return wrong("has ", tile.land(), " at ", tile.x(), ", ", tile.z(),
                   ", which need to be multiples of ", kTileSize);
    }
    if (k > 0 && (tile.x() != continent.tiles(k - 1).x() ||
                  tile.z() != continent.tiles(k - 1).z() + kTileSize)) {
      return wrong("has ", tile.land(), " at ", tile.x(), ", ", tile.z(),
                   ", which needs to be ", kTileSize, " m south of ",
                   continent.tiles(k - 1).land());
    }
  }
  for (int k = 0; k < continent.necks_size(); ++k) {
    if (absl::Status checked = CheckNeck(world, k); !checked.ok()) {
      return checked;
    }
  }
  return absl::OkStatus();
}

std::vector<Tile> TilesOf(const world::World& world) {
  std::vector<Tile> tiles;
  for (const world::Continent::Tile& tile : world.continent().tiles()) {
    tiles.push_back({.land = IndexOf(world, tile.land()),
                     .middle = {.x = tile.x(), .z = tile.z()}});
  }
  return tiles;
}

std::optional<Tile> TileOf(const world::World& world, int land) {
  const std::vector<Tile> tiles = TilesOf(world);
  const auto tile = std::ranges::find(tiles, land, &Tile::land);
  return tile == tiles.end() ? std::nullopt : std::optional(*tile);
}

world::Land JoinedLandOf(const world::World& world, int land) {
  world::Land own = LandOf(world, land);
  const std::optional<Tile> tile = TileOf(world, land);
  if (!tile) {
    return own;
  }
  for (const NeckOf& mine : NecksOf(world, *tile)) {
    world::Road& road = *own.add_roads();
    road = mine.road;
    road.clear_through();
    for (const Place& place : InTile(mine.line, *tile)) {
      world::Place& through = *road.add_through();
      through.set_x(place.x - tile->middle.x);
      through.set_z(place.z - tile->middle.z);
    }
    const float beside = 0.5f * mine.neck.width();
    const std::vector<Place> raised = Raised(mine);
    google::protobuf::RepeatedPtrField<world::Landmark>& landmarks =
        *own.mutable_landmarks();
    landmarks.erase(
        std::remove_if(landmarks.begin(), landmarks.end(),
                       [&](const world::Landmark& landmark) {
                         return FromRoute(raised, landmark.x() + tile->middle.x,
                                          landmark.z() + tile->middle.z)
                                    .first < beside + 0.5f * landmark.size();
                       }),
        landmarks.end());
  }
  return own;
}

IslandShape JoinedShapeOf(const world::World& world, int land) {
  IslandShape shape = ShapeOf(world, land);
  const std::optional<Tile> tile = TileOf(world, land);
  if (!tile) {
    return shape;
  }
  TileJoin& join = shape.join;
  join.land = tile->land;
  join.middle = tile->middle;
  join.land_seed = world.lands(land).seed();
  for (const NeckOf& mine : NecksOf(world, *tile)) {
    const world::Continent::Dyke& dyke = mine.neck.dyke();
    const std::vector<Wooded> wooded = WoodedOf(world, mine);
    std::vector<Grove> groves;
    for (const Wooded& between : wooded) {
      groves.push_back(GroveOf(between.land));
      groves.back().at = between.at;
    }
    join.seams.push_back(
        {.z = mine.seam,
         .sea_floor = world.continent().sea_floor(),
         .neck = {.line = Raised(mine),
                  .width = mine.neck.width(),
                  .height = mine.neck.height()},
         .dyke = {.width = dyke.width(),
                  .lowest = dyke.lowest(),
                  .highest = dyke.highest(),
                  .gap = dyke.gap()},
         .north = ReliefBy(world, mine.north, wooded.front().land),
         .south = ReliefBy(world, mine.south, wooded.back().land),
         .groves = std::move(groves)});
    join.roads.push_back({.half = 0.5f * mine.road.width(),
                          .through = InTile(mine.line, *tile)});
  }
  return shape;
}

std::vector<Terrain> JoinedTerrainsOf(const world::World& world,
                                      uint32_t seed) {
  std::vector<Terrain> terrains;
  for (const Tile& tile : TilesOf(world)) {
    terrains.emplace_back(seed + world.lands(tile.land).seed(),
                          JoinedShapeOf(world, tile.land), tile.middle);
  }
  return terrains;
}

std::vector<GroveWild> GroveWildsOf(const world::World& world, int land) {
  std::vector<GroveWild> wilds;
  if (const std::optional<Tile> tile = TileOf(world, land)) {
    int seam = 0;
    for (const NeckOf& mine : NecksOf(world, *tile)) {
      int grove = 0;
      for (const Wooded& between : WoodedOf(world, mine)) {
        for (const world::Wild& wild : between.land.wild()) {
          wilds.push_back({.wild = wild, .seam = seam, .grove = grove});
        }
        ++grove;
      }
      ++seam;
    }
  }
  return wilds;
}

}  // namespace nanommo
