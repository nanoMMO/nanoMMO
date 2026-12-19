#include "common/content/buildings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "absl/strings/str_cat.h"
#include "common/terrain/lands.h"
#include "google/protobuf/descriptor.h"
#include "google/protobuf/message.h"

namespace nanommo {

namespace {

using google::protobuf::FieldDescriptor;

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kDegree = kPi / 180.0f;

// The first stone wall, watchtower, house, well, gatehouse, windmill, stall,
// flag and Christmas tree, which a part a building leaves out comes from.
world::StoneWall FirstStoneWall() {
  world::StoneWall wall;
  wall.set_height(2.6f);
  wall.set_thickness(1.0f);
  wall.set_course(0.42f);
  wall.set_block(0.85f);
  wall.set_merlon(0.6f);
  wall.set_merlon_length(0.8f);
  wall.set_crenel(0.55f);
  wall.set_piers(0.9f);
  wall.set_stone(0x9A9184FF);
  wall.set_mortar(0x5F5A51FF);
  wall.set_moss(0x5E7A38FF);
  wall.set_moss_share(0.2f);
  return wall;
}

world::Tower FirstTower() {
  world::Tower tower;
  tower.set_height(7.0f);
  tower.set_radius(1.8f);
  tower.set_taper(0.12f);
  tower.set_sides(10);
  tower.set_slits(4);
  tower.set_merlons(10);
  tower.set_roof(2.6f);
  tower.set_overhang(0.45f);
  tower.set_stone(0x958C80FF);
  tower.set_roof_color(0x7E3B2CFF);
  tower.set_wood(0x5C4130FF);
  tower.set_pennant(0xC9A43EFF);
  return tower;
}

world::House FirstHouse() {
  world::House house;
  house.set_width(5.0f);
  house.set_depth(4.0f);
  house.set_height(2.6f);
  house.set_pitch(42.0f);
  house.set_overhang(0.4f);
  house.set_hipped(false);
  house.set_timbered(true);
  house.set_windows(2);
  house.set_chimney(0.8f);
  house.set_walls(0xE4D8BCFF);
  house.set_beams(0x4E3626FF);
  house.set_roof(0x8A4B36FF);
  house.set_door(0x6A4226FF);
  house.set_glass(0x2B3440FF);
  house.set_storeys(1);
  house.set_jetty(0.3f);
  house.set_smoke(0xD9D5CEFF);
  return house;
}

world::Well FirstWell() {
  world::Well well;
  well.set_radius(0.9f);
  well.set_height(0.8f);
  well.set_roof(2.3f);
  well.set_stone(0x8E877CFF);
  well.set_roof_color(0x7A4E32FF);
  well.set_wood(0x5C4130FF);
  well.set_water(0x2F5868FF);
  well.set_bucket(0x7A5A3AFF);
  return well;
}

world::Gatehouse FirstGatehouse() {
  world::Gatehouse gatehouse;
  gatehouse.set_way(world::Gatehouse::NONE);
  gatehouse.set_span(3.5f);
  gatehouse.set_height(5.2f);
  gatehouse.set_arch(3.4f);
  gatehouse.set_tower(2.4f);
  gatehouse.set_depth(3.2f);
  gatehouse.set_roof(2.2f);
  gatehouse.set_stone(0x958C80FF);
  gatehouse.set_roof_color(0x7E3B2CFF);
  gatehouse.set_portcullis(0x3A3430FF);
  gatehouse.set_pennant(0xB8382EFF);
  return gatehouse;
}

world::Windmill FirstWindmill() {
  world::Windmill windmill;
  windmill.set_height(7.0f);
  windmill.set_radius(2.2f);
  windmill.set_taper(0.35f);
  windmill.set_sides(8);
  windmill.set_sails(4);
  windmill.set_sail_length(5.0f);
  windmill.set_sail_width(1.1f);
  windmill.set_turns(8.0f);
  windmill.set_body(0xE8E0D0FF);
  windmill.set_cap(0x6B4A34FF);
  windmill.set_wood(0x5C4130FF);
  windmill.set_cloth(0xEFE6D2FF);
  return windmill;
}

world::Stall FirstStall() {
  world::Stall stall;
  stall.set_width(2.8f);
  stall.set_depth(1.8f);
  stall.set_height(2.4f);
  stall.set_stripes(6);
  stall.set_awning(0xB8382EFF);
  stall.set_stripe(0xF0E4C8FF);
  stall.set_wood(0x6B4B32FF);
  for (const uint32_t goods : {0xC0392BFFu, 0x7DA43AFFu, 0xE08A2EFFu}) {
    stall.add_goods(goods);
  }
  return stall;
}

world::Flag FirstFlag() {
  world::Flag flag;
  flag.set_height(6.0f);
  flag.set_fly(1.6f);
  flag.set_drop(0.9f);
  flag.set_tails(2);
  flag.set_cloth(0x2C4C9AFF);
  flag.set_band(0xE2BE4AFF);
  flag.set_pole(0x5C4130FF);
  return flag;
}

world::ChristmasTree FirstChristmasTree() {
  world::ChristmasTree tree;
  tree.set_height(6.5f);
  tree.set_radius(2.2f);
  tree.set_tiers(5);
  tree.set_boughs(9);
  tree.set_bulbs(2);
  tree.set_presents(5);
  tree.set_needles(0x2F5E3AFF);
  tree.set_trunk(0x5C4130FF);
  tree.set_star(0xF2C94CFF);
  for (const uint32_t light :
       {0xFF3B30FFu, 0xFFC83CFFu, 0x3C8CFFFFu, 0x46D26EFFu, 0xFF7AD9FFu}) {
    tree.add_lights(light);
  }
  for (const uint32_t bauble : {0xB8282EFFu, 0xD9B44AFFu, 0xC9D3E0FFu}) {
    tree.add_baubles(bauble);
  }
  for (const uint32_t paper :
       {0xB8382EFFu, 0x2C6E49FFu, 0x2C4C9AFFu, 0xEDE3CBFFu}) {
    tree.add_paper(paper);
  }
  return tree;
}

// The kind's name, as the world file has it.
std::string_view KindOf(const world::Building& building) {
  switch (building.kind_case()) {
    case world::Building::kTower:
      return "tower";
    case world::Building::kHouse:
      return "house";
    case world::Building::kWell:
      return "well";
    case world::Building::kGatehouse:
      return "gatehouse";
    case world::Building::kWindmill:
      return "windmill";
    case world::Building::kStall:
      return "stall";
    case world::Building::kFlag:
      return "flag";
    case world::Building::kChristmasTree:
      return "Christmas tree";
    case world::Building::KIND_NOT_SET:
      break;
  }
  return "building";
}

std::string_view WayName(world::Gatehouse::Way way) {
  switch (way) {
    case world::Gatehouse::NORTH:
      return "north";
    case world::Gatehouse::EAST:
      return "east";
    case world::Gatehouse::SOUTH:
      return "south";
    case world::Gatehouse::WEST:
      return "west";
    default:
      break;
  }
  return "no";
}

// The way in, from 0 for the north one, or -1 for none.
int WayOf(const world::Building& building) {
  const world::Gatehouse::Way way = building.gatehouse().way();
  return building.has_gatehouse() && way != world::Gatehouse::NONE &&
                 way <= world::Gatehouse::WEST
             ? static_cast<int>(way) - 1
             : -1;
}

// The sizes of a kind that can be 0, for none, where the rest need to be
// above it.
bool CanBeZero(std::string_view field) {
  return field == "merlon" || field == "piers" || field == "moss_share" ||
         field == "taper" || field == "roof" || field == "overhang" ||
         field == "chimney" || field == "jetty";
}

// The first size of the message that's 0 where it can't be.
absl::Status SizesAboveZero(const google::protobuf::Message& message,
                            std::string_view what) {
  const google::protobuf::Reflection* reflection = message.GetReflection();
  std::vector<const FieldDescriptor*> fields;
  reflection->ListFields(message, &fields);
  for (const FieldDescriptor* field : fields) {
    if (field->cpp_type() != FieldDescriptor::CPPTYPE_FLOAT ||
        field->is_repeated() || CanBeZero(field->name())) {
      continue;
    }
    const float value = reflection->GetFloat(message, field);
    if (!(value > 0.0f)) {
      return absl::InvalidArgumentError(
          absl::StrCat(what, " has a ", field->name(), " of ", value,
                       ", which needs to be above zero"));
    }
  }
  return absl::OkStatus();
}

absl::Status CountBetween(std::string_view what, std::string_view field,
                          uint32_t count, uint32_t least, uint32_t most) {
  if (count < least || count > most) {
    return absl::InvalidArgumentError(
        absl::StrCat(what, " has ", count, " ", field, ", where its kind has ",
                     least, " to ", most));
  }
  return absl::OkStatus();
}

// What's wrong with the counts and shares of a building with its defaults,
// whose sizes are above zero.
absl::Status CheckShape(const world::Building& filled, std::string_view what) {
  switch (filled.kind_case()) {
    case world::Building::kTower: {
      const world::Tower& tower = filled.tower();
      if (tower.taper() >= 1.0f) {
        return absl::InvalidArgumentError(
            absl::StrCat(what, " tapers to nothing, with a taper of ",
                         tower.taper(), ", which needs to be below 1"));
      }
      for (const absl::Status& status :
           {CountBetween(what, "sides", tower.sides(), 5, 32),
            CountBetween(what, "slits", tower.slits(), 0, 32),
            CountBetween(what, "merlons", tower.merlons(), 0, 48)}) {
        if (!status.ok()) {
          return status;
        }
      }
      break;
    }
    case world::Building::kHouse: {
      const world::House& house = filled.house();
      if (house.pitch() < 10.0f || house.pitch() > 70.0f) {
        return absl::InvalidArgumentError(
            absl::StrCat(what, " has a roof pitched at ", house.pitch(),
                         " degrees, where a roof is from 10 to 70"));
      }
      for (const absl::Status& status :
           {CountBetween(what, "windows", house.windows(), 0, 12),
            CountBetween(what, "storeys", house.storeys(), 1, 4)}) {
        if (!status.ok()) {
          return status;
        }
      }
      break;
    }
    case world::Building::kGatehouse: {
      const world::Gatehouse& gatehouse = filled.gatehouse();
      if (gatehouse.arch() >= gatehouse.height()) {
        return absl::InvalidArgumentError(
            absl::StrCat(what, " has an arch of ", gatehouse.arch(),
                         " m, which needs to be lower than its towers, of ",
                         gatehouse.height(), " m"));
      }
      break;
    }
    case world::Building::kWindmill: {
      const world::Windmill& windmill = filled.windmill();
      if (windmill.taper() >= 1.0f) {
        return absl::InvalidArgumentError(
            absl::StrCat(what, " tapers to nothing, with a taper of ",
                         windmill.taper(), ", which needs to be below 1"));
      }
      for (const absl::Status& status :
           {CountBetween(what, "sides", windmill.sides(), 5, 32),
            CountBetween(what, "sails", windmill.sails(), 2, 8)}) {
        if (!status.ok()) {
          return status;
        }
      }
      break;
    }
    case world::Building::kStall:
      for (const absl::Status& status :
           {CountBetween(what, "stripes", filled.stall().stripes(), 1, 32),
            CountBetween(what, "goods",
                         static_cast<uint32_t>(filled.stall().goods_size()), 0,
                         16)}) {
        if (!status.ok()) {
          return status;
        }
      }
      break;
    case world::Building::kFlag:
      return CountBetween(what, "tails", filled.flag().tails(), 1, 8);
    case world::Building::kChristmasTree: {
      const world::ChristmasTree& tree = filled.christmas_tree();
      for (const absl::Status& status :
           {CountBetween(what, "tiers", tree.tiers(), 2, 12),
            CountBetween(what, "boughs", tree.boughs(), 4, 16),
            CountBetween(what, "bulbs", tree.bulbs(), 0, 4),
            CountBetween(what, "presents", tree.presents(), 0, 12),
            CountBetween(what, "lights",
                         static_cast<uint32_t>(tree.lights_size()), 1, 16),
            CountBetween(what, "baubles",
                         static_cast<uint32_t>(tree.baubles_size()), 0, 16),
            CountBetween(what, "paper",
                         static_cast<uint32_t>(tree.paper_size()), 1, 16)}) {
        if (!status.ok()) {
          return status;
        }
      }
      break;
    }
    default:
      break;
  }
  return absl::OkStatus();
}

// The message of the building's kind, or null for none.
const google::protobuf::Message* KindMessage(const world::Building& building) {
  const google::protobuf::OneofDescriptor* kind =
      building.GetDescriptor()->FindOneofByName("kind");
  const google::protobuf::Reflection* reflection = building.GetReflection();
  const FieldDescriptor* field =
      reflection->GetOneofFieldDescriptor(building, kind);
  return field == nullptr ? nullptr : &reflection->GetMessage(building, field);
}

// A convex outline round the ground a building stands on, in the land, its
// corners going round one way. A gatehouse at a way in covers the way from
// where the wall is at its nearest to where it's at its furthest.
std::vector<Place> Outline(const world::Building& filled,
                           const world::Town& town) {
  const int way = WayOf(filled);
  float x = filled.x();
  float z = filled.z();
  float yaw = filled.facing() * kDegree;
  // How far it reaches across its front, and behind and before its middle.
  float half_x = 0.0f;
  float near = 0.0f;
  float far = 0.0f;
  switch (filled.kind_case()) {
    case world::Building::kHouse:
      half_x = filled.house().width() / 2.0f;
      far = filled.house().depth() / 2.0f;
      break;
    case world::Building::kStall:
      half_x = filled.stall().width() / 2.0f;
      far = filled.stall().depth() / 2.0f;
      break;
    case world::Building::kGatehouse: {
      const world::Gatehouse& gatehouse = filled.gatehouse();
      half_x = gatehouse.span() / 2.0f + gatehouse.tower();
      far = gatehouse.depth() / 2.0f;
      if (way >= 0) {
        yaw = kPi / 2.0f * static_cast<float>(way);
        x = 0.0f;
        z = 0.0f;
        half_x = town.way_in() / 2.0f + gatehouse.tower();
        near = town.radius() * (1.0f - town.bulge()) - far;
        far += town.radius() * (1.0f + town.bulge());
      }
      break;
    }
    default: {
      // A circle, inside the twelve sides round it.
      const std::vector<Footprint> footprints = FootprintsOf(filled, town);
      const float radius = footprints.empty() ? 0.0f : footprints[0].half_x;
      constexpr int kSides = 12;
      const float out = radius / std::cos(kPi / kSides);
      std::vector<Place> corners;
      for (int k = 0; k < kSides; ++k) {
        const float turn = 2.0f * kPi * static_cast<float>(k) / kSides;
        corners.push_back(
            {.x = x + out * std::cos(turn), .z = z + out * std::sin(turn)});
      }
      return corners;
    }
  }
  if (way < 0) {
    near = -far;
  }
  const float right_x = std::cos(yaw);
  const float right_z = std::sin(yaw);
  const float ahead_x = std::sin(yaw);
  const float ahead_z = -std::cos(yaw);
  std::vector<Place> corners;
  for (const auto& [across, ahead] : std::array<std::array<float, 2>, 4>{
           {{-half_x, near}, {half_x, near}, {half_x, far}, {-half_x, far}}}) {
    corners.push_back({.x = x + across * right_x + ahead * ahead_x,
                       .z = z + across * right_z + ahead * ahead_z});
  }
  return corners;
}

// Whether two convex outlines overlap, as no line along one of their sides
// parts them.
bool Overlap(const std::vector<Place>& one, const std::vector<Place>& other) {
  for (const std::vector<Place>* outline : {&one, &other}) {
    for (std::size_t k = 0; k < outline->size(); ++k) {
      const Place& from = (*outline)[k];
      const Place& to = (*outline)[(k + 1) % outline->size()];
      const float normal_x = to.z - from.z;
      const float normal_z = from.x - to.x;
      const auto span = [&](const std::vector<Place>& corners) {
        float least = std::numeric_limits<float>::max();
        float most = std::numeric_limits<float>::lowest();
        for (const Place& corner : corners) {
          const float along = corner.x * normal_x + corner.z * normal_z;
          least = std::min(least, along);
          most = std::max(most, along);
        }
        return std::array<float, 2>{least, most};
      };
      const auto [one_least, one_most] = span(one);
      const auto [other_least, other_most] = span(other);
      if (one_most <= other_least || other_most <= one_least) {
        return false;
      }
    }
  }
  return true;
}

// How far the place is from the outline, or 0 inside it.
float Distance(const std::vector<Place>& outline, float x, float z) {
  // Inside, the place is on the same side of each side, whichever way the
  // corners go round.
  int left = 0;
  int right = 0;
  float nearest = std::numeric_limits<float>::max();
  for (std::size_t k = 0; k < outline.size(); ++k) {
    const Place& from = outline[k];
    const Place& to = outline[(k + 1) % outline.size()];
    const float dx = to.x - from.x;
    const float dz = to.z - from.z;
    const float length = dx * dx + dz * dz;
    const float along = std::clamp(
        length > 0.0f ? ((x - from.x) * dx + (z - from.z) * dz) / length : 0.0f,
        0.0f, 1.0f);
    nearest = std::min(
        nearest, std::hypot(x - from.x - along * dx, z - from.z - along * dz));
    const float cross = dx * (z - from.z) - dz * (x - from.x);
    left += cross >= 0.0f ? 1 : 0;
    right += cross <= 0.0f ? 1 : 0;
  }
  const int sides = static_cast<int>(outline.size());
  return left == sides || right == sides ? 0.0f : nearest;
}

}  // namespace

world::Building Filled(const world::Building& building) {
  world::Building filled = building;
  switch (building.kind_case()) {
    case world::Building::kTower:
      *filled.mutable_tower() = FirstTower();
      filled.mutable_tower()->MergeFrom(building.tower());
      break;
    case world::Building::kHouse:
      *filled.mutable_house() = FirstHouse();
      filled.mutable_house()->MergeFrom(building.house());
      break;
    case world::Building::kWell:
      *filled.mutable_well() = FirstWell();
      filled.mutable_well()->MergeFrom(building.well());
      break;
    case world::Building::kGatehouse:
      *filled.mutable_gatehouse() = FirstGatehouse();
      filled.mutable_gatehouse()->MergeFrom(building.gatehouse());
      break;
    case world::Building::kWindmill:
      *filled.mutable_windmill() = FirstWindmill();
      filled.mutable_windmill()->MergeFrom(building.windmill());
      break;
    case world::Building::kStall: {
      world::Stall& stall = *filled.mutable_stall();
      stall = FirstStall();
      // Goods of its own take the place of the first stall's.
      if (building.stall().goods_size() > 0) {
        stall.clear_goods();
      }
      stall.MergeFrom(building.stall());
      break;
    }
    case world::Building::kFlag:
      *filled.mutable_flag() = FirstFlag();
      filled.mutable_flag()->MergeFrom(building.flag());
      break;
    case world::Building::kChristmasTree: {
      const world::ChristmasTree& own = building.christmas_tree();
      world::ChristmasTree& tree = *filled.mutable_christmas_tree();
      tree = FirstChristmasTree();
      // Colours of its own take the place of the first tree's.
      if (own.lights_size() > 0) {
        tree.clear_lights();
      }
      if (own.baubles_size() > 0) {
        tree.clear_baubles();
      }
      if (own.paper_size() > 0) {
        tree.clear_paper();
      }
      tree.MergeFrom(own);
      break;
    }
    case world::Building::KIND_NOT_SET:
      break;
  }
  return filled;
}

world::StoneWall Filled(const world::StoneWall& wall) {
  world::StoneWall filled = FirstStoneWall();
  filled.MergeFrom(wall);
  return filled;
}

std::vector<Footprint> FootprintsOf(const world::Building& filled,
                                    const world::Town& town) {
  const Footprint at = {
      .x = filled.x(), .z = filled.z(), .yaw = filled.facing() * kDegree};
  const auto round = [&at](float radius) {
    Footprint footprint = at;
    footprint.half_x = radius;
    footprint.round = true;
    return std::vector<Footprint>{footprint};
  };
  const auto square = [&at](float width, float depth) {
    Footprint footprint = at;
    footprint.half_x = width / 2.0f;
    footprint.half_z = depth / 2.0f;
    return std::vector<Footprint>{footprint};
  };
  switch (filled.kind_case()) {
    case world::Building::kTower:
      return round(filled.tower().radius());
    case world::Building::kHouse:
      return square(filled.house().width(), filled.house().depth());
    case world::Building::kWell:
      return round(filled.well().radius());
    case world::Building::kWindmill:
      return round(filled.windmill().radius());
    case world::Building::kStall:
      return square(filled.stall().width(), filled.stall().depth());
    case world::Building::kFlag:
      return round(0.15f);
    case world::Building::kChristmasTree:
      // Players walk under the tips of its lowest boughs.
      return round(0.75f * filled.christmas_tree().radius());
    case world::Building::kGatehouse: {
      const world::Gatehouse& gatehouse = filled.gatehouse();
      const int way = WayOf(filled);
      const float span = way >= 0 ? town.way_in() : gatehouse.span();
      std::vector<Footprint> towers;
      for (const float side : {-1.0f, 1.0f}) {
        const float across = side * (span + gatehouse.tower()) / 2.0f;
        Footprint tower = {.half_x = gatehouse.tower() / 2.0f,
                           .half_z = gatehouse.depth() / 2.0f};
        if (way >= 0) {
          tower.x = across;
          tower.way = way;
        } else {
          tower.x = at.x + across * std::cos(at.yaw);
          tower.z = at.z + across * std::sin(at.yaw);
          tower.yaw = at.yaw;
        }
        towers.push_back(tower);
      }
      return towers;
    }
    case world::Building::KIND_NOT_SET:
      break;
  }
  return {};
}

float WallStops(const world::Town& town, int way) {
  float stops = town.way_in() / 2.0f;
  for (const world::Building& building : town.buildings()) {
    if (WayOf(building) == way) {
      const float tower = Filled(building).gatehouse().tower();
      stops = std::max(stops, town.way_in() / 2.0f + tower - 0.3f);
    }
  }
  return stops;
}

std::string Described(const world::Building& building) {
  if (WayOf(building) >= 0) {
    return absl::StrCat(KindOf(building), " at its ",
                        WayName(building.gatehouse().way()), " way in");
  }
  return absl::StrCat(KindOf(building), " at ", building.x(), ", ",
                      building.z());
}

absl::Status CheckBuildings(const world::Land& land) {
  const std::string_view name = land.name();
  const world::Town& town = land.town();
  if (town.has_stone_wall()) {
    const world::StoneWall wall = Filled(town.stone_wall());
    const std::string what = absl::StrCat(name, "'s stone wall");
    if (const absl::Status sizes = SizesAboveZero(wall, what); !sizes.ok()) {
      return sizes;
    }
    if (wall.moss_share() > 1.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat(what, " has a moss_share of ", wall.moss_share(),
                       ", where a share is from 0 to 1"));
    }
  }
  std::vector<world::Building> filled;
  std::vector<std::vector<Place>> outlines;
  std::set<int> ways;
  const float inside = town.radius() * (1.0f - town.bulge());
  for (const world::Building& building : town.buildings()) {
    const std::string what = absl::StrCat(name, "'s ", Described(building));
    const google::protobuf::Message* kind = KindMessage(building);
    if (kind == nullptr) {
      return absl::InvalidArgumentError(
          absl::StrCat(what,
                       " is of no kind, where it needs one, such as a "
                       "house, a tower or a well"));
    }
    if (town.radius() <= 0.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat(what, " stands in a land without a town"));
    }
    const world::Building full = Filled(building);
    if (const absl::Status sizes = SizesAboveZero(*KindMessage(full), what);
        !sizes.ok()) {
      return sizes;
    }
    if (const absl::Status shape = CheckShape(full, what); !shape.ok()) {
      return shape;
    }
    if (full.has_gatehouse() &&
        full.gatehouse().way() > world::Gatehouse::WEST) {
      return absl::InvalidArgumentError(absl::StrCat(
          what, " stands at a way in numbered ", full.gatehouse().way(),
          ", where the ways are NORTH, EAST, SOUTH and WEST"));
    }
    const int way = WayOf(full);
    if (way >= 0) {
      if (town.way_in() <= 0.0f) {
        return absl::InvalidArgumentError(
            absl::StrCat(what, " stands where the town has no ways in"));
      }
      if (!ways.insert(way).second) {
        return absl::InvalidArgumentError(
            absl::StrCat(what, " stands where another gatehouse does"));
      }
    }
    const std::vector<Place> outline = Outline(full, town);
    if (way < 0) {
      for (const Place& corner : outline) {
        if (std::hypot(corner.x, corner.z) >= inside) {
          return absl::InvalidArgumentError(absl::StrCat(
              what, " reaches past its town's wall at its nearest, ", inside,
              " m out"));
        }
      }
    }
    // New players, and those whose place is gone, start in the middle.
    if (Distance(outline, 0.0f, 0.0f) < 1.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat(what, " stands over the middle, where players start"));
    }
    for (const world::Gate& gate : land.gates()) {
      if (Distance(outline, gate.x(), gate.z()) < kGateRadius + kArrival) {
        return absl::InvalidArgumentError(
            absl::StrCat(what, " stands on the gate at ", gate.x(), ", ",
                         gate.z(), " or where players arrive from it"));
      }
    }
    for (const world::Place& fire : town.campfires()) {
      if (Distance(outline, fire.x(), fire.z()) < 1.2f) {
        return absl::InvalidArgumentError(absl::StrCat(
            what, " stands on the campfire at ", fire.x(), ", ", fire.z()));
      }
    }
    for (std::size_t k = 0; k < outlines.size(); ++k) {
      if (Overlap(outline, outlines[k])) {
        return absl::InvalidArgumentError(
            absl::StrCat(what, " stands in the ", Described(filled[k])));
      }
    }
    filled.push_back(full);
    outlines.push_back(outline);
  }
  return absl::OkStatus();
}

bool NearABuilding(const world::Town& town, float x, float z, float room) {
  return std::ranges::any_of(
      town.buildings(), [&](const world::Building& building) {
        return building.kind_case() != world::Building::KIND_NOT_SET &&
               Distance(Outline(Filled(building), town), x, z) < room;
      });
}

}  // namespace nanommo
