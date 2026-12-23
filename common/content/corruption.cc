#include "common/content/corruption.h"

#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "absl/strings/str_cat.h"

#include "common/content/text.h"

namespace nanommo {

namespace {

absl::Status CheckRange(std::string_view name, const corruption::Range& range) {
  if (range.least() <= 0.0f || range.most() < range.least()) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ", name, " of the ground goes from ", range.least(),
                     " to ", range.most()));
  }
  return absl::OkStatus();
}

absl::Status CheckGround(const corruption::Ground& ground) {
  if (ground.lands().empty()) {
    return absl::InvalidArgumentError("a ground is for no land");
  }
  for (const auto& [name, range] : {std::pair{"radius", ground.radius()},
                                    std::pair{"rests_s", ground.rests_s()},
                                    std::pair{"stays_s", ground.stays_s()}}) {
    if (const absl::Status checked = CheckRange(name, range); !checked.ok()) {
      return checked;
    }
  }
  if (ground.radius().most() > kMostBlighted) {
    return absl::InvalidArgumentError(
        absl::StrCat("a patch of ground is ", ground.radius().most(),
                     " meters in radius, over ", kMostBlighted));
  }
  if (ground.rises_s() <= 0.0f) {
    return absl::InvalidArgumentError(
        "the ground comes up in no time, where rises_s needs seconds");
  }
  if (ground.hurts() < 0.0f || ground.hurts() > kMostHurt) {
    return absl::InvalidArgumentError(absl::StrCat(
        "the ground takes ", ground.hurts(),
        " of the health at a time, which isn't from 0 to ", kMostHurt));
  }
  if (ground.hurts() > 0.0f && ground.hurts_ms() < kSoonestHurtMs) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ground hurts each ", ground.hurts_ms(), " ms, under ",
                     kSoonestHurtMs));
  }
  if (ground.fog() < 0.0f || ground.fog() > 1.0f) {
    return absl::InvalidArgumentError(
        absl::StrCat("the ground has fog with a chance of ", ground.fog(),
                     ", which isn't from 0 to 1"));
  }
  return absl::OkStatus();
}

}  // namespace

absl::StatusOr<corruption::Corruption> ParseCorruption(std::string_view text) {
  corruption::Corruption file;
  const absl::Status parsed = ParseText(text, file);
  if (!parsed.ok()) {
    return parsed;
  }
  const corruption::Creatures& creatures = file.creatures();
  if (creatures.chance() < 0.0f || creatures.chance() > 1.0f) {
    return absl::InvalidArgumentError(
        absl::StrCat("a creature is corrupted with a chance of ",
                     creatures.chance(), ", which isn't from 0 to 1"));
  }
  if (creatures.chance() > 0.0f) {
    for (const auto& [name, factor] :
         {std::pair{"health", creatures.health()},
          std::pair{"damage", creatures.damage()},
          std::pair{"reward", creatures.reward()}}) {
      if (factor < 1.0f) {
        return absl::InvalidArgumentError(
            absl::StrCat("the ", name, " of a corrupted creature is times ",
                         factor, ", which is less than 1"));
      }
    }
  }
  std::set<std::string_view> lands;
  for (const corruption::Ground& ground : file.grounds()) {
    if (const absl::Status checked = CheckGround(ground); !checked.ok()) {
      return checked;
    }
    for (const std::string& land : ground.lands()) {
      if (!lands.insert(land).second) {
        return absl::InvalidArgumentError(
            absl::StrCat("two grounds are for ", land));
      }
    }
  }
  return file;
}

}  // namespace nanommo
