#include "common/content/world.h"

#include <cmath>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "absl/strings/str_cat.h"
#include "common/content/text.h"
#include "common/terrain/lands.h"
#include "google/protobuf/descriptor.h"
#include "google/protobuf/message.h"

namespace nanommo {

namespace {

using google::protobuf::FieldDescriptor;

// How far from the beach's edge the lake's bank can reach, with the noise
// that pushes its shore in and out, in metres.
constexpr float kLakeBeach = 2.25f;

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
// lake.across. Places, and a lake's bed, which is under the sea, can be
// below zero.
absl::Status NoneBelowZero(const google::protobuf::Message& message,
                           std::string_view land, const std::string& path) {
  const google::protobuf::Reflection* reflection = message.GetReflection();
  std::vector<const FieldDescriptor*> fields;
  reflection->ListFields(message, &fields);
  for (const FieldDescriptor* field : fields) {
    if (field->name() == "x" || field->name() == "z" ||
        field->name() == "bed") {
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

// What's wrong with a land, with the defaults filled in, by its place in
// kLands.
absl::Status CheckLand(const world::Land& land, int index) {
  const std::string_view name = kLands[index].name;
  if (const absl::Status sizes = NoneBelowZero(land, name, ""); !sizes.ok()) {
    return sizes;
  }
  if (land.coast().has_stretch() && land.coast().stretch() <= 0.0f) {
    return absl::InvalidArgumentError(
        absl::StrCat(name,
                     " has a coast stretched by 0, which needs to be "
                     "more, or left out for a round island"));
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
  for (const Gate& gate : kGates) {
    const float out = std::hypot(gate.place.x, gate.place.z);
    const float reach = kGateRadius + kArrival;
    if (gate.land == index && out + reach > inside && out - reach < outside) {
      return absl::InvalidArgumentError(
          absl::StrCat(name, "'s town wall, from ", inside, " to ", outside,
                       " m out, runs across its gate at ", gate.place.x, ", ",
                       gate.place.z));
    }
  }
  return absl::OkStatus();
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
  return {
      .wading = land.wading(),
      .clearing = land.clearing(),
      .islet = land.islet(),
      .warp = coast.warp(),
      .stretch = coast.has_stretch() ? coast.stretch() : 1.0f,
      .fjords = coast.fjords(),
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
                   .giants = wood.giants()},
      .town = {.radius = town.radius(),
               .bulge = town.bulge(),
               .bank_low = town.bank_low(),
               .bank_rise = town.bank_rise(),
               .way_in = town.way_in()},
      .trees = {.tall = trees.tall(),
                .giants = trees.giants(),
                .size = size(trees.size()),
                .tall_size = size(trees.tall_size()),
                .giant_size = size(trees.giant_size())},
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
  };
}

}  // namespace

absl::StatusOr<world::World> ParseWorld(std::string_view text) {
  world::World world;
  if (const absl::Status parsed = ParseText(text, world); !parsed.ok()) {
    return parsed;
  }
  if (!world.defaults().name().empty()) {
    return absl::InvalidArgumentError(
        "the defaults are for all lands, and have no name");
  }
  std::set<std::string> named;
  for (const world::Land& land : world.lands()) {
    if (!IsLand(land.name())) {
      return absl::InvalidArgumentError(
          absl::StrCat("there's no land called ", land.name()));
    }
    if (!named.insert(land.name()).second) {
      return absl::InvalidArgumentError(
          absl::StrCat("there are two entries for ", land.name()));
    }
  }
  for (int land = 0; land < static_cast<int>(kLands.size()); ++land) {
    if (const absl::Status checked = CheckLand(LandOf(world, land), land);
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
  return world;
}

world::Land LandOf(const world::World& world, int land) {
  for (const world::Land& entry : world.lands()) {
    if (entry.name() == kLands[land].name) {
      return Merged(world.defaults(), entry);
    }
  }
  world::Land plain = world.defaults();
  plain.set_name(kLands[land].name);
  return plain;
}

IslandShape ShapeOf(const world::World& world, int land) {
  return ShapeFrom(LandOf(world, land));
}

IslandShape PlainShape(const world::World& world) {
  return ShapeFrom(world.defaults());
}

}  // namespace nanommo
