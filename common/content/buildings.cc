#include "common/content/buildings.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"
#include "google/protobuf/descriptor.h"
#include "google/protobuf/message.h"

#include "common/content/trees.h"
#include "common/terrain/lands.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

using google::protobuf::FieldDescriptor;

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kDegree = kPi / 180.0f;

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
  wall.set_uneven(0.7f);
  wall.set_worn(0.4f);
  wall.set_batter(0.2f);
  wall.set_footing(0.6f);
  wall.set_repairs(24.0f);
  wall.set_buttresses(26.0f);
  wall.set_drains(30.0f);
  wall.set_brick(0xA8674CFF);
  wall.set_tufts(0.6f);
  wall.set_seed(4343);
  return wall;
}

world::Creeper FirstCreeper() {
  world::Creeper creeper;
  creeper.set_share(0.5f);
  creeper.set_height(3.0f);
  creeper.set_leaf(0.17f);
  creeper.set_density(60.0f);
  for (const uint32_t leaves : {0x2F5A2CFFu, 0x3F7336FFu, 0x5C8F3EFFu}) {
    creeper.add_leaves(leaves);
  }
  creeper.set_stem(0x5B4634FF);
  return creeper;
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
  house.set_depth(4.4f);
  house.set_height(2.5f);
  house.set_pitch(54.0f);
  house.set_overhang(0.45f);
  house.set_hipped(false);
  house.set_timbered(true);
  house.set_windows(2);
  house.set_chimney(1.3f);
  house.set_walls(0xE4D8BCFF);
  house.set_beams(0x4E3626FF);
  house.set_roof(0x8A4B36FF);
  house.set_door(0x6A4226FF);
  house.set_glass(0x2B3440FF);
  house.set_storeys(2);
  house.set_jetty(0.32f);
  house.set_smoke(0xD9D5CEFF);
  house.set_crooked(0.8f);
  house.set_gabled(false);
  house.set_sweep(0.5f);
  house.set_sag(0.26f);
  house.set_dormers(0);
  house.set_shopfront(false);
  house.set_oriel(false);
  house.set_turret(false);
  house.set_stone(0x8E8779FF);
  house.set_passage(0.0f);
  house.set_sign(world::TRADE_NONE);
  house.set_chimneys(1);
  house.set_flowers(0);
  return house;
}

world::ClockTower FirstClockTower() {
  world::ClockTower tower;
  tower.set_width(5.4f);
  tower.set_depth(4.6f);
  tower.set_height(13.0f);
  tower.set_spire(10.5f);
  tower.set_passage(3.2f);
  tower.set_crooked(0.6f);
  tower.set_stone(0x8E8779FF);
  tower.set_walls(0xE4D8BCFF);
  tower.set_beams(0x4E3626FF);
  tower.set_roof(0x46586AFF);
  tower.set_face(0xE0D2AEFF);
  tower.set_hands(0x2A2420FF);
  return tower;
}

world::Lamp FirstLamp() {
  world::Lamp lamp;
  lamp.set_height(3.0f);
  lamp.set_reach(8.0f);
  lamp.set_iron(0x2E2C2EFF);
  lamp.set_glass(0xE8C27AFF);
  return lamp;
}

world::Prop FirstProp(world::Prop::Kind kind) {
  world::Prop prop;
  prop.set_kind(kind);
  prop.set_count(3);
  prop.set_wood(0x74512FFF);
  switch (kind) {
    case world::Prop::PLANTER:
      prop.set_color(0xD85A6AFF);
      break;
    case world::Prop::SACKS:
      prop.set_color(0xBFA676FF);
      break;
    default:
      prop.set_color(0xC98A34FF);
      break;
  }
  return prop;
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

world::Fountain FirstFountain() {
  world::Fountain fountain;
  fountain.set_radius(3.6f);
  fountain.set_rim(0.5f);
  fountain.set_ornament(world::Fountain::HERON);
  fountain.set_coins(60);
  fountain.set_moss_share(0.45f);
  fountain.set_stone(0x9A9385FF);
  fountain.set_moss(0x5F7442FF);
  fountain.set_tiles(0x3E6A70FF);
  fountain.set_metal(0x7A6A44FF);
  for (const auto& [radius, height] : {std::pair{1.7f, 1.75f}, {0.9f, 2.9f}}) {
    world::Fountain::Bowl& bowl = *fountain.add_bowls();
    bowl.set_radius(radius);
    bowl.set_height(height);
  }
  return fountain;
}

world::Automaton FirstAutomaton() {
  world::Automaton automaton;
  automaton.set_lift(0.0f);
  automaton.set_across(1.6f);
  automaton.set_deep(0.0f);
  return automaton;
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
    case world::Building::kFountain:
      return "fountain";
    case world::Building::kAutomaton:
      return "automaton";
    case world::Building::kTree:
      return "tree";
    case world::Building::kClockTower:
      return "clock tower";
    case world::Building::kLamp:
      return "lamp";
    case world::Building::kProp:
      return "prop";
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

// 0 for north, then clockwise. -1 without a gatehouse in the wall.
int WayOf(const world::Building& building) {
  const world::Gatehouse::Way way = building.gatehouse().way();
  return building.has_gatehouse() && way != world::Gatehouse::NONE &&
                 way <= world::Gatehouse::WEST
             ? static_cast<int>(way) - 1
             : -1;
}

// Fields where 0 turns the feature off.
bool CanBeZero(std::string_view field) {
  return field == "merlon" || field == "piers" || field == "moss_share" ||
         field == "uneven" || field == "worn" || field == "batter" ||
         field == "footing" || field == "repairs" || field == "buttresses" ||
         field == "drains" || field == "tufts" || field == "share" ||
         field == "taper" || field == "roof" || field == "overhang" ||
         field == "chimney" || field == "jetty" || field == "crooked" ||
         field == "sweep" || field == "sag" || field == "passage" ||
         field == "lift" || field == "deep";
}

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

absl::Status ShareBelow(std::string_view what, std::string_view field,
                        float share, float most) {
  if (share > most) {
    return absl::InvalidArgumentError(absl::StrCat(
        what, " has a ", field, " of ", share, ", where the most is ", most));
  }
  return absl::OkStatus();
}

// Minimum width of the wall on each side of a passage. Meters.
constexpr float kPier = 0.6f;

absl::Status CheckPassage(std::string_view what, float passage, float width) {
  if (passage > 0.0f && width - passage < 2.0f * kPier) {
    return absl::InvalidArgumentError(
        absl::StrCat(what, " has a passage of ", passage, " m through its ",
                     width, " m, where each side needs ", kPier, " m"));
  }
  return absl::OkStatus();
}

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
            CountBetween(what, "storeys", house.storeys(), 1, 4),
            CountBetween(what, "dormers", house.dormers(), 0, 4),
            CountBetween(what, "chimneys", house.chimneys(), 0, 4),
            ShareBelow(what, "crooked", house.crooked(), 1.5f),
            ShareBelow(what, "sweep", house.sweep(), 1.0f),
            CheckPassage(what, house.passage(), house.width())}) {
        if (!status.ok()) {
          return status;
        }
      }
      if (house.passage() > 0.0f &&
          (house.shopfront() || house.storeys() < 2)) {
        return absl::InvalidArgumentError(
            absl::StrCat(what,
                         " has a passage, which needs a floor over it "
                         "and no shopfront"));
      }
      if (!world::Trade_IsValid(house.sign())) {
        return absl::InvalidArgumentError(
            absl::StrCat(what, " has a sign numbered ", house.sign(),
                         ", which is no trade"));
      }
      break;
    }
    case world::Building::kClockTower:
      for (const absl::Status& status :
           {ShareBelow(what, "crooked", filled.clock_tower().crooked(), 1.5f),
            CheckPassage(what, filled.clock_tower().passage(),
                         filled.clock_tower().width())}) {
        if (!status.ok()) {
          return status;
        }
      }
      break;
    case world::Building::kFountain: {
      const world::Fountain& fountain = filled.fountain();
      if (!world::Fountain::Ornament_IsValid(fountain.ornament())) {
        return absl::InvalidArgumentError(
            absl::StrCat(what, " has an ornament numbered ",
                         fountain.ornament(), ", which is no ornament"));
      }
      float wider = fountain.radius();
      float lower = fountain.rim();
      for (const world::Fountain::Bowl& bowl : fountain.bowls()) {
        if (!(bowl.radius() > 0.0f && bowl.radius() < 0.8f * wider &&
              bowl.height() > lower + 0.4f)) {
          return absl::InvalidArgumentError(absl::StrCat(
              what, " has a bowl of ", bowl.radius(), " m at ", bowl.height(),
              " m, where the water falls 0.4 m or more into one that is a "
              "quarter wider"));
        }
        wider = bowl.radius();
        lower = bowl.height();
      }
      for (const absl::Status& status :
           {CountBetween(what, "bowls", fountain.bowls_size(), 1, 4),
            CountBetween(what, "coins", fountain.coins(), 0, 200),
            ShareBelow(what, "moss_share", fountain.moss_share(), 1.0f)}) {
        if (!status.ok()) {
          return status;
        }
      }
      break;
    }
    case world::Building::kProp:
      if (!world::Prop::Kind_IsValid(filled.prop().kind())) {
        return absl::InvalidArgumentError(absl::StrCat(
            what, " is of no kind of prop, with ", filled.prop().kind()));
      }
      return CountBetween(what, "count", filled.prop().count(), 1, 6);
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
    default:
      break;
  }
  return absl::OkStatus();
}

const google::protobuf::Message* KindMessage(const world::Building& building) {
  const google::protobuf::OneofDescriptor* kind =
      building.GetDescriptor()->FindOneofByName("kind");
  const google::protobuf::Reflection* reflection = building.GetReflection();
  const FieldDescriptor* field =
      reflection->GetOneofFieldDescriptor(building, kind);
  return field == nullptr ? nullptr : &reflection->GetMessage(building, field);
}

// Convex outline of the building on the ground, corners in order.
// A circle is approximated by twelve sides.
std::vector<Place> Circle(float x, float z, float radius) {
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

// Empty for what hangs on a wall.
std::vector<Place> Outline(const world::Building& filled,
                           const world::Town& town) {
  const int way = WayOf(filled);
  float x = filled.x();
  float z = filled.z();
  float yaw = filled.facing() * kDegree;
  float half_x = 0.0f;
  float near = 0.0f;
  float far = 0.0f;
  switch (filled.kind_case()) {
    case world::Building::kHouse:
      half_x = filled.house().width() / 2.0f;
      far = filled.house().depth() / 2.0f;
      near = -far;
      if (filled.house().passage() <= 0.0f) {
        far += HouseFront::kStoopOut;
      }
      break;
    case world::Building::kClockTower:
      half_x = filled.clock_tower().width() / 2.0f;
      far = filled.clock_tower().depth() / 2.0f;
      break;
    case world::Building::kStall:
      half_x = filled.stall().width() / 2.0f;
      far = filled.stall().depth() / 2.0f;
      break;
    case world::Building::kAutomaton:
      if (filled.automaton().lift() > 0.0f) {
        return {};
      }
      if (filled.automaton().deep() > 0.0f) {
        half_x = filled.automaton().across() / 2.0f;
        far = filled.automaton().deep() / 2.0f;
        break;
      }
      return Circle(x, z, filled.automaton().across() / 2.0f);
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
      if (const Place reach = PropReach(filled.prop());
          filled.has_prop() && reach.z > 0.0f) {
        half_x = reach.x;
        far = reach.z;
        break;
      }
      const std::vector<Footprint> footprints = FootprintsOf(filled, town);
      return Circle(x, z, footprints.empty() ? 0.0f : footprints[0].half_x);
    }
  }
  if (way < 0 && near == 0.0f) {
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

// Separating axis test.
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

float Distance(const std::vector<Place>& outline, float x, float z) {
  // Point in convex polygon, by the ccw() test of
  // https://algs4.cs.princeton.edu/91primitives/.
  int left = 0;
  int right = 0;
  float nearest = std::numeric_limits<float>::max();
  if (outline.empty()) {
    return nearest;
  }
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
    case world::Building::kFountain: {
      world::Fountain& fountain = *filled.mutable_fountain();
      fountain = FirstFountain();
      if (building.fountain().bowls_size() > 0) {
        fountain.clear_bowls();
      }
      fountain.MergeFrom(building.fountain());
      break;
    }
    case world::Building::kAutomaton:
      *filled.mutable_automaton() = FirstAutomaton();
      filled.mutable_automaton()->MergeFrom(building.automaton());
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
    case world::Building::kTree:
      *filled.mutable_tree() = Filled(building.tree());
      break;
    case world::Building::kClockTower:
      *filled.mutable_clock_tower() = FirstClockTower();
      filled.mutable_clock_tower()->MergeFrom(building.clock_tower());
      break;
    case world::Building::kLamp:
      *filled.mutable_lamp() = FirstLamp();
      filled.mutable_lamp()->MergeFrom(building.lamp());
      break;
    case world::Building::kProp:
      *filled.mutable_prop() = FirstProp(building.prop().kind());
      filled.mutable_prop()->MergeFrom(building.prop());
      break;
    case world::Building::KIND_NOT_SET:
      break;
  }
  for (world::Decoration& decoration : *filled.mutable_decorations()) {
    decoration = Filled(decoration);
  }
  return filled;
}

world::StoneWall Filled(const world::StoneWall& wall) {
  world::StoneWall filled = FirstStoneWall();
  if (wall.has_creeper()) {
    *filled.mutable_creeper() = FirstCreeper();
    if (wall.creeper().leaves_size() > 0) {
      filled.mutable_creeper()->clear_leaves();
    }
  }
  filled.MergeFrom(wall);
  return filled;
}

uint32_t QuirksOf(const world::Building& filled, LocalPlace at) {
  if (filled.has_house() && filled.house().seed() != 0) {
    return filled.house().seed();
  }
  return Hash(4711, static_cast<int32_t>(std::lround(at.x * 100.0f)),
              static_cast<int32_t>(std::lround(at.z * 100.0f)));
}

HouseFront FrontOf(const world::Building& filled, uint32_t quirks) {
  const world::House& house = filled.house();
  const float half = house.width() / 2.0f;
  const uint32_t roll = Hash(quirks, 11, 0);
  const float side = roll % 2 == 0 ? -1.0f : 1.0f;
  constexpr float kCorner = 0.3f;
  constexpr float kBetween = 0.35f;
  if (!house.shopfront()) {
    const float room = half - kCorner - HouseFront::kStoop / 2.0f;
    return {.door =
                roll / 2 % 3 == 0 ? 0.0f : side * std::min(0.4f * half, room)};
  }
  HouseFront front;
  front.door = side * (half - kCorner - HouseFront::kDoor / 2.0f);
  const float from = kCorner - half;
  const float to = half - kCorner - HouseFront::kDoor - kBetween;
  front.bay = side * (from + to) / 2.0f;
  front.bay_width = std::max(to - from, 0.0f);
  return front;
}

float DoorHigh(const world::House& filled) {
  return HouseFront::kPlinth + std::min(1.95f, 0.8f * filled.height()) - 0.05f;
}

namespace {

// Of a building that lies where the content has it.
uint32_t OwnQuirks(const world::Building& filled) {
  return QuirksOf(filled, {.x = filled.x(), .z = filled.z()});
}

}  // namespace

std::optional<HouseRoom> RoomOf(const world::Building& filled) {
  // Between the walls, for a body to turn in.
  constexpr float kLeast = 2.4f;
  const world::House& house = filled.house();
  const float lintel = DoorHigh(house) - HouseFront::kFloor;
  if (!filled.has_house() || house.passage() > 0.0f ||
      std::min(house.width(), house.depth()) - 2.0f * HouseRoom::kWall <
          kLeast ||
      lintel < Storeys::kHead) {
    return std::nullopt;
  }
  return HouseRoom{.x = filled.x(),
                   .z = filled.z(),
                   .yaw = filled.facing() * kDegree,
                   .half_x = house.width() / 2.0f,
                   .half_z = house.depth() / 2.0f,
                   .door = FrontOf(filled, OwnQuirks(filled)).door,
                   .opening = HouseFront::kOpening,
                   .lintel = lintel,
                   .floor = HouseFront::kFloor,
                   .ceiling = HouseFront::kPlinth + house.height() -
                              HouseFront::kJoists - HouseFront::kFloor,
                   .stoop = HouseFront::kStoop / 2.0f,
                   .stoop_out = HouseFront::kStoopOut,
                   .top = TallOf(filled)};
}

Place PropReach(const world::Prop& filled) {
  const auto count = static_cast<float>(filled.count());
  switch (filled.kind()) {
    case world::Prop::CART:
      return {.x = 0.75f, .z = 1.5f};
    case world::Prop::BENCH:
      return {.x = 0.9f, .z = 0.3f};
    case world::Prop::NOTICE_BOARD:
      return {.x = 1.1f, .z = 0.2f};
    case world::Prop::WOODPILE:
      return {.x = 1.0f, .z = 0.4f};
    case world::Prop::PLANTER:
      return {.x = 0.6f, .z = 0.28f};
    default:
      return {.x = 0.22f + 0.2f * std::sqrt(count)};
  }
}

float PropTop(const world::Prop& filled) {
  switch (filled.kind()) {
    case world::Prop::BARRELS:
      return 0.8f;
    case world::Prop::CRATES:
      return 0.4f;
    case world::Prop::SACKS:
      return 0.45f;
    case world::Prop::CART:
      return 1.05f;
    case world::Prop::BENCH:
      return 0.47f;
    case world::Prop::WOODPILE:
      return 1.35f;
    case world::Prop::PLANTER:
      return 0.5f;
    default:
      return 0.0f;
  }
}

float TallOf(const world::Building& filled) {
  // Of ornaments, awnings and the plinth of a house.
  constexpr float kTrim = 0.5f;
  switch (filled.kind_case()) {
    case world::Building::kTower: {
      const world::Tower& tower = filled.tower();
      // A roof is on posts over the battlements.
      constexpr float kPosts = 2.3f;
      constexpr float kMerlons = 1.0f;
      return tower.height() +
             (tower.roof() > 0.0f ? kPosts + tower.roof() : kMerlons);
    }
    case world::Building::kHouse: {
      const world::House& house = filled.house();
      // Largest share of the first storey's height, and jut to each side.
      constexpr float kStorey = 1.02f;
      constexpr float kJut = 0.6f * 1.2f;
      const float upper = static_cast<float>(house.storeys()) - 1.0f;
      const float jut = kJut * house.jetty() * std::max(upper, 0.0f);
      const float across = house.hipped()
                               ? std::min(house.width(), house.depth())
                           : house.gabled() ? house.width()
                                            : house.depth();
      return kTrim + house.height() * (1.0f + kStorey * std::max(upper, 0.0f)) +
             (across / 2.0f + jut) * std::tan(house.pitch() * kDegree);
    }
    case world::Building::kClockTower:
      return filled.clock_tower().height() + filled.clock_tower().spire() +
             kTrim;
    case world::Building::kLamp:
      return filled.lamp().height() + kTrim;
    case world::Building::kProp: {
      constexpr float kBoard = 2.4f;
      const float top = PropTop(filled.prop());
      return top > 0.0f ? top : kBoard;
    }
    case world::Building::kWell:
      return filled.well().height() + filled.well().roof() + kTrim;
    case world::Building::kFountain: {
      const world::Fountain& fountain = filled.fountain();
      constexpr float kHeron = 1.8f;
      float tall = fountain.rim();
      for (const world::Fountain::Bowl& bowl : fountain.bowls()) {
        tall = std::max(tall, bowl.height());
      }
      return tall + kTrim +
             (fountain.ornament() == world::Fountain::HERON ? kHeron : 0.0f);
    }
    case world::Building::kAutomaton:
      return filled.automaton().lift() + 3.5f;
    case world::Building::kWindmill:
      return filled.windmill().height() + filled.windmill().sail_length();
    case world::Building::kStall:
      return filled.stall().height() + kTrim;
    case world::Building::kFlag:
      return filled.flag().height() + kTrim;
    case world::Building::kTree:
      return filled.tree().has_fir() ? filled.tree().fir().height()
                                     : filled.tree().broadleaf().height();
    case world::Building::kGatehouse:
      return filled.gatehouse().height() +
             std::max(filled.gatehouse().roof(), kTrim);
    case world::Building::KIND_NOT_SET:
      break;
  }
  return 0.0f;
}

namespace {

// Those without a top are closed.
std::vector<Footprint> OutlinesOf(const world::Building& filled,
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
  // `across` is to the building's right, `ahead` in front of it.
  const auto part = [&at](float across, float ahead, float half_x,
                          float half_z) {
    return Footprint{
        .x = at.x + across * std::cos(at.yaw) + ahead * std::sin(at.yaw),
        .z = at.z + across * std::sin(at.yaw) - ahead * std::cos(at.yaw),
        .half_x = half_x,
        .half_z = half_z,
        .yaw = at.yaw};
  };
  const auto piers = [&part](float width, float depth, float passage) {
    const float wide = (width - passage) / 4.0f;
    const float across = passage / 2.0f + wide;
    return std::vector<Footprint>{part(-across, 0.0f, wide, depth / 2.0f),
                                  part(across, 0.0f, wide, depth / 2.0f)};
  };
  switch (filled.kind_case()) {
    case world::Building::kTower:
      return round(filled.tower().radius());
    case world::Building::kHouse: {
      const world::House& house = filled.house();
      if (house.passage() > 0.0f) {
        return piers(house.width(), house.depth(), house.passage());
      }
      std::vector<Footprint> footprints = square(house.width(), house.depth());
      const HouseFront front = FrontOf(filled, OwnQuirks(filled));
      footprints.push_back(
          part(front.door, house.depth() / 2.0f + HouseFront::kStoopOut / 2.0f,
               HouseFront::kStoop / 2.0f, HouseFront::kStoopOut / 2.0f));
      for (Footprint& footprint : footprints) {
        footprint.hollow = RoomOf(filled).has_value();
      }
      if (front.bay_width > 0.0f) {
        footprints.push_back(
            part(front.bay, house.depth() / 2.0f + HouseFront::kBayOut / 2.0f,
                 front.bay_width / 2.0f, HouseFront::kBayOut / 2.0f));
      }
      return footprints;
    }
    case world::Building::kClockTower: {
      const world::ClockTower& tower = filled.clock_tower();
      return tower.passage() > 0.0f
                 ? piers(tower.width(), tower.depth(), tower.passage())
                 : square(tower.width(), tower.depth());
    }
    case world::Building::kLamp:
      return round(0.16f);
    case world::Building::kProp: {
      const world::Prop& prop = filled.prop();
      const Place reach = PropReach(prop);
      std::vector<Footprint> footprints =
          reach.z > 0.0f ? square(2.0f * reach.x, 2.0f * reach.z)
                         : round(reach.x);
      footprints.front().top = PropTop(prop);
      if (prop.kind() == world::Prop::BENCH) {
        Footprint back = part(0.0f, -0.2f, 0.88f, 0.04f);
        back.top = 0.95f;
        back.room = 0.1f;
        footprints.push_back(back);
      }
      if (prop.kind() == world::Prop::CRATES && prop.count() > 2) {
        Footprint stacked = round(0.3f).front();
        stacked.top = 0.7f;
        stacked.room = 0.1f;
        footprints.push_back(stacked);
      }
      return footprints;
    }
    case world::Building::kWell: {
      const world::Well& well = filled.well();
      std::vector<Footprint> footprints = round(well.radius());
      // A roof leaves too little headroom over the rim.
      footprints.front().top = well.roof() > 0.0f ? 0.0f : well.height() + 0.1f;
      return footprints;
    }
    case world::Building::kFountain: {
      // The rim carries, around the water.
      constexpr float kWall = 0.42f;
      const world::Fountain& fountain = filled.fountain();
      std::vector<Footprint> footprints = round(fountain.radius());
      footprints.front().top = fountain.rim();
      Footprint water = round(fountain.radius() - kWall).front();
      water.room = 0.0f;
      footprints.push_back(water);
      return footprints;
    }
    case world::Building::kAutomaton: {
      const world::Automaton& automaton = filled.automaton();
      if (automaton.lift() > 0.0f) {
        return {};
      }
      std::vector<Footprint> stands =
          automaton.deep() > 0.0f ? square(automaton.across(), automaton.deep())
                                  : round(automaton.across() / 2.0f);
      stands[0].clear = true;
      return stands;
    }
    case world::Building::kWindmill:
      return round(filled.windmill().radius());
    case world::Building::kStall:
      return square(filled.stall().width(), filled.stall().depth());
    case world::Building::kFlag:
      return round(0.15f);
    case world::Building::kTree:
      // Players can walk under the lowest branches of a fir.
      return round(filled.tree().has_fir()
                       ? 0.75f * filled.tree().fir().radius()
                       : Terrain::TrunkReach(
                             {.scale = filled.tree().broadleaf().height() /
                                       kTreeHeight}));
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

}  // namespace

std::vector<Footprint> FootprintsOf(const world::Building& filled,
                                    const world::Town& town) {
  std::vector<Footprint> footprints = OutlinesOf(filled, town);
  for (Footprint& footprint : footprints) {
    if (footprint.top <= 0.0f) {
      footprint.top = TallOf(filled);
      footprint.carries = false;
    }
  }
  return footprints;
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

absl::Status CheckStoneWall(const world::StoneWall& wall,
                            std::string_view what) {
  if (absl::Status sizes = SizesAboveZero(wall, what); !sizes.ok()) {
    return sizes;
  }
  const std::pair<std::string_view, float> shares[] = {
      {"moss_share", wall.moss_share()},
      {"uneven", wall.uneven()},
      {"worn", wall.worn()},
      {"creeper share", wall.creeper().share()}};
  for (const auto& [field, share] : shares) {
    if (!(share >= 0.0f && share <= 1.0f)) {
      return absl::InvalidArgumentError(
          absl::StrCat(what, " has a ", field, " of ", share,
                       ", where a share is from 0 to 1"));
    }
  }
  if (!(wall.batter() >= 0.0f && wall.batter() < wall.thickness())) {
    return absl::InvalidArgumentError(
        absl::StrCat(what, " has a batter of ", wall.batter(),
                     " m, which needs to be from 0 to its thickness of ",
                     wall.thickness(), " m"));
  }
  if (wall.has_creeper()) {
    return SizesAboveZero(wall.creeper(), absl::StrCat(what, "'s creeper"));
  }
  return absl::OkStatus();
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
    if (const absl::Status wall = CheckStoneWall(
            Filled(town.stone_wall()), absl::StrCat(name, "'s stone wall"));
        !wall.ok()) {
      return wall;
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
    if (const absl::Status worn = CheckDecorations(full, what); !worn.ok()) {
      return worn;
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

absl::Status CheckStreets(const world::Land& land) {
  const world::Town& town = land.town();
  const std::string whose = absl::StrCat(land.name(), "'s town");
  if (town.snow() > 1.0f) {
    return absl::InvalidArgumentError(absl::StrCat(
        whose, " has ", town.snow(), " of snow, where a share is from 0 to 1"));
  }
  const world::Paving& paving = town.paving();
  if (paving.lanes_size() + paving.squares_size() > 0 &&
      paving.cobble() < 0.2f) {
    return absl::InvalidArgumentError(
        absl::StrCat(whose, " is paved with cobbles of ", paving.cobble(),
                     " m, where the smallest are 0.2 m"));
  }
  for (const world::Lane& lane : paving.lanes()) {
    if (lane.width() <= 0.0f || lane.route_size() < 2) {
      return absl::InvalidArgumentError(
          absl::StrCat(whose, " has a lane ", lane.width(), " m wide through ",
                       lane.route_size(),
                       " places, where a lane needs a width and two places"));
    }
  }
  for (const world::Garland& garland : town.garlands()) {
    const std::string what =
        absl::StrCat(whose, " has a string of lights from ", garland.from().x(),
                     ", ", garland.from().z());
    if (garland.height() - garland.sag() < 2.5f) {
      return absl::InvalidArgumentError(absl::StrCat(
          what, " that hangs down to ", garland.height() - garland.sag(),
          " m, where a rider needs 2.5 m"));
    }
    if (garland.bulbs() < 1 || garland.bulbs() > 60 ||
        garland.colors_size() < 1 || garland.colors_size() > 16) {
      return absl::InvalidArgumentError(absl::StrCat(
          what, " with ", garland.bulbs(), " bulbs in ", garland.colors_size(),
          " colors, where it has 1 to 60 bulbs in 1 to 16 colors"));
    }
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
