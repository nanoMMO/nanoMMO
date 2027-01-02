#include "common/content/plants.h"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "absl/strings/str_cat.h"

#include "common/content/plowed_fields.h"

namespace nanommo {

namespace {

// Meters. Plants have no collision, which limits their size.
constexpr float kLargest = 5.0f;
constexpr float kTightest = 0.3f;

struct Counted {
  uint32_t count;
  uint32_t least;
  uint32_t most;
  std::string_view of;
};

absl::Status CheckShape(const world::Plant& plant, const auto& refuse) {
  Counted counted{.count = 1, .least = 1, .most = 1, .of = ""};
  int colors = 1;
  switch (plant.shape_case()) {
    case world::Plant::kFlower:
      if (plant.flower().stalks() < 1 || plant.flower().stalks() > 9) {
        return refuse("has ", plant.flower().stalks(), " stalks, from 1 to 9");
      }
      if (!(plant.flower().across() > 0.0f)) {
        return refuse("has a head ", plant.flower().across(),
                      " m across, which needs to be above 0");
      }
      counted = {plant.flower().petals(), 1, 12, "petals"};
      if (plant.flower().head() == world::Flower::OPEN) {
        counted.least = 3;
      } else if (plant.flower().head() == world::Flower::TUFT) {
        counted.least = 0;
      }
      colors = plant.flower().colors_size();
      break;
    case world::Plant::kFern:
      counted = {plant.fern().fronds(), 3, 12, "fronds"};
      break;
    case world::Plant::kReeds:
      counted = {plant.reeds().blades(), 3, 24, "blades"};
      break;
    case world::Plant::kBush:
      if (!(plant.bush().bloom() >= 0.0f && plant.bush().bloom() <= 1.0f)) {
        return refuse("has a bloom of ", plant.bush().bloom(),
                      ", which goes from 0 to 1");
      }
      colors = plant.bush().colors_size();
      break;
    case world::Plant::kMushrooms:
      counted = {plant.mushrooms().count(), 1, 9, "mushrooms"};
      colors = plant.mushrooms().caps_size();
      break;
    case world::Plant::kCrystals:
      counted = {plant.crystals().count(), 1, 9, "crystals"};
      colors = plant.crystals().colors_size();
      break;
    case world::Plant::kLitter:
      if (!(plant.litter().across() > 0.0f)) {
        return refuse("lies ", plant.litter().across(),
                      " m across, which needs to be above 0");
      }
      counted = {plant.litter().count(), 1, 40, "pieces"};
      colors = plant.litter().colors_size();
      break;
    case world::Plant::kCandles:
      counted = {plant.candles().count(), 1, 9, "candles"};
      break;
    case world::Plant::kLog:
    case world::Plant::kBones:
    case world::Plant::kCrack:
      break;
    case world::Plant::SHAPE_NOT_SET:
      return refuse("has no shape");
  }
  if (counted.count < counted.least || counted.count > counted.most) {
    return refuse("has ", counted.count, " ", counted.of, ", from ",
                  counted.least, " to ", counted.most);
  }
  if (colors == 0) {
    return refuse("has no colors, which it needs one of at least");
  }
  return absl::OkStatus();
}

absl::Status CheckPlant(const world::Plant& plant, std::string_view biome) {
  const auto refuse = [&](const auto&... why) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", biome, " biome's plant \"", plant.name(), "\" ", why...));
  };
  if (plant.name().empty()) {
    return refuse("has no name");
  }
  for (const auto& [value, field] :
       {std::pair{plant.share(), "share"}, std::pair{plant.drifts(), "drifts"},
        std::pair{plant.blush(), "blush"}}) {
    if (!(value >= 0.0f && value <= 1.0f)) {
      return refuse("has a ", field, " of ", value, ", which goes from 0 to 1");
    }
  }
  const float largest = plant.size().smallest() + plant.size().spread();
  if (!(plant.size().smallest() > 0.0f && plant.size().spread() >= 0.0f &&
        largest <= kLargest)) {
    return refuse("has a size from ", plant.size().smallest(), " to ", largest,
                  " m, which needs to be above 0 and up to ", kLargest);
  }
  if (!(plant.spacing() >= kTightest)) {
    return refuse("grows in squares of ", plant.spacing(), " m, from ",
                  kTightest, " up");
  }
  if (plant.drift() < 0.0f ||
      (plant.drift() > 0.0f && plant.drifts() == 0.0f)) {
    return refuse("grows in drifts ", plant.drift(), " m across that cover ",
                  plant.drifts(),
                  " of the land, which both need to be above 0");
  }
  if (!(plant.highest() > plant.lowest())) {
    return refuse("grows from ", plant.lowest(), " to ", plant.highest(),
                  " m over the sea, which needs to go up");
  }
  if (plant.nearest() < 0.0f ||
      (plant.furthest() != 0.0f && plant.furthest() <= plant.nearest())) {
    return refuse("grows from ", plant.nearest(), " to ", plant.furthest(),
                  " m from a tree, which needs to go up");
  }
  if (plant.glow() < 0.0f || plant.light() < 0.0f ||
      (plant.has_seen() && !(plant.seen() > 0.0f))) {
    return refuse("has a glow of ", plant.glow(), ", a light of ",
                  plant.light(), " m and is seen from ", plant.seen(),
                  " m, where none goes below 0");
  }
  return CheckShape(plant, refuse);
}

absl::Status CheckFloor(const world::Floor& floor, std::string_view biome) {
  for (const auto& [share, field] :
       {std::pair{floor.woods_share(), "woods_share"},
        std::pair{floor.mud_share(), "mud_share"},
        std::pair{floor.soil_share(), "soil_share"},
        std::pair{floor.patches_share(), "patches_share"}}) {
    if (!(share >= 0.0f && share <= 1.0f)) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", biome, " biome's floor has a ", field, " of ",
                       share, ", which goes from 0 to 1"));
    }
  }
  if (floor.patches_share() > 0.0f && !(floor.patch() > 0.0f)) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", biome, " biome's floor has patches ",
                     floor.patch(), " m across, which needs to be above 0"));
  }
  return absl::OkStatus();
}

absl::Status CheckFlyers(const world::Flyers& flyers,
                         const std::set<std::string_view>& plants,
                         std::string_view biome) {
  const auto refuse = [&](const auto&... why) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ", biome, " biome's flyers \"", flyers.name(), "\" ", why...));
  };
  if (flyers.name().empty() || flyers.colors().empty()) {
    return refuse("need a name and a color");
  }
  if (flyers.count() < 1 || flyers.count() > 12) {
    return refuse("come in groups of ", flyers.count(), ", from 1 to 12");
  }
  for (const auto& [value, field] :
       {std::pair{flyers.span(), "span"}, std::pair{flyers.circle(), "circle"},
        std::pair{flyers.high(), "high"}, std::pair{flyers.pace(), "pace"},
        std::pair{flyers.beat(), "beat"}}) {
    if (!(value > 0.0f)) {
      return refuse("have a ", field, " of ", value,
                    ", which needs to be above 0");
    }
  }
  if (flyers.startle() < 0.0f || flyers.body() < 0.0f) {
    return refuse("have a startle of ", flyers.startle(), " and a body of ",
                  flyers.body(), ", where neither goes below 0");
  }
  for (const std::string& plant : flyers.among()) {
    if (!plants.contains(plant)) {
      return refuse("gather round \"", plant,
                    "\", which is none of the land's plants");
    }
  }
  if (flyers.among().empty() && !(flyers.highest() > flyers.lowest())) {
    return refuse("gather from ", flyers.lowest(), " to ", flyers.highest(),
                  " m over the sea, which needs to go up");
  }
  return absl::OkStatus();
}

// The plants along the foot of the town's wall are the biome's.
absl::Status CheckVerges(const world::World& world, const world::Land& land) {
  for (const world::Verge& verge : land.town().stone_wall().verges()) {
    if (!(verge.spacing() > 0.0f)) {
      return absl::InvalidArgumentError(absl::StrCat(
          land.name(), "'s stone wall has \"", verge.plant(), "\" each ",
          verge.spacing(), " m along it, which needs to be above 0"));
    }
    const bool known =
        std::ranges::any_of(world.biomes(), [&](const world::Biome& biome) {
          return biome.name() == land.biome() &&
                 std::ranges::any_of(biome.plants(),
                                     [&](const world::Plant& plant) {
                                       return plant.name() == verge.plant();
                                     });
        });
    if (!known) {
      return absl::InvalidArgumentError(
          absl::StrCat(land.name(), "'s stone wall has \"", verge.plant(),
                       "\" along it, which is none of the plants of the ",
                       land.biome(), " biome"));
    }
  }
  return absl::OkStatus();
}

}  // namespace

absl::Status CheckPlantLook(const world::Plant& plant) {
  const auto refuse = [&](const auto&... why) {
    return absl::InvalidArgumentError(
        absl::StrCat("the plant \"", plant.name(), "\" ", why...));
  };
  if (!(plant.size().smallest() > 0.0f)) {
    return refuse("has no size");
  }
  return CheckShape(plant, refuse);
}

absl::Status CheckPlants(const world::World& world) {
  for (const world::Biome& biome : world.biomes()) {
    std::set<std::string_view> names;
    for (const world::Plant& plant : biome.plants()) {
      if (absl::Status checked = CheckPlant(plant, biome.name());
          !checked.ok()) {
        return checked;
      }
      if (!names.insert(plant.name()).second) {
        return absl::InvalidArgumentError(absl::StrCat(
            "the ", biome.name(), " biome has two plants called \"",
            plant.name(), "\""));
      }
    }
    if (absl::Status checked = CheckFloor(biome.floor(), biome.name());
        !checked.ok()) {
      return checked;
    }
    for (const world::Flyers& flyers : biome.flyers()) {
      if (absl::Status checked = CheckFlyers(flyers, names, biome.name());
          !checked.ok()) {
        return checked;
      }
    }
  }
  for (const world::Land& land : world.lands()) {
    if (absl::Status checked = CheckVerges(world, land); !checked.ok()) {
      return checked;
    }
    if (absl::Status checked = CheckPlowedFields(world, land); !checked.ok()) {
      return checked;
    }
    for (const world::Road& road : land.roads()) {
      if (road.through_size() < 2 || !(road.width() > 0.0f)) {
        return absl::InvalidArgumentError(absl::StrCat(
            land.name(), " has a road ", road.width(), " m wide through ",
            road.through_size(),
            " places, which needs a width above 0 and two places or more"));
      }
      if (road.lanterns() != 0.0f && road.lanterns() < road.width()) {
        return absl::InvalidArgumentError(absl::StrCat(
            land.name(), " has a road with a lantern each ", road.lanterns(),
            " m, which needs to be the width or more"));
      }
    }
    for (const world::Landmark& landmark : land.landmarks()) {
      const uint32_t ribs = landmark.carcass().ribs();
      if (landmark.kind_case() == world::Landmark::KIND_NOT_SET ||
          !(landmark.size() > 0.0f) ||
          (landmark.has_columns() && !(landmark.columns().across() > 0.0f)) ||
          (landmark.has_carcass() && (ribs < 3 || ribs > 12))) {
        return absl::InvalidArgumentError(absl::StrCat(
            land.name(), " has a landmark at ", landmark.x(), ", ",
            landmark.z(),
            ", which needs a kind, a size and a width above 0, and from 3 to "
            "12 pairs of ribs in a carcass"));
      }
    }
  }
  return absl::OkStatus();
}

}  // namespace nanommo
