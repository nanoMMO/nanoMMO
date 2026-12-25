#include "common/content/fireworks.h"

#include <cstdint>
#include <set>
#include <string_view>
#include <utility>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"

#include "common/content/text.h"

namespace nanommo {

namespace {

absl::Status CheckLayer(const fireworks::Layer& layer) {
  for (const auto& [name, value] :
       {std::pair{"reach", layer.reach()}, std::pair{"lasts", layer.lasts()},
        std::pair{"tail", layer.tail()}, std::pair{"wide", layer.wide()}}) {
    if (value <= 0.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat(name, " is ", value, ", where it has to be over 0"));
    }
  }
  if (layer.stars() == 0 || layer.color() == 0) {
    return absl::InvalidArgumentError("a layer has no stars or no color");
  }
  const bool drawn = layer.shape() == fireworks::Layer::DRAWING;
  if (drawn == layer.lines().empty()) {
    return absl::InvalidArgumentError(
        "a DRAWING needs lines, and other shapes have none");
  }
  for (const fireworks::Line& line : layer.lines()) {
    if (line.points_size() < 2) {
      return absl::InvalidArgumentError("a line has fewer than two points");
    }
  }
  return absl::OkStatus();
}

}  // namespace

absl::StatusOr<fireworks::Fireworks> ParseFireworks(std::string_view text) {
  fireworks::Fireworks file;
  if (const absl::Status parsed = ParseText(text, file); !parsed.ok()) {
    return parsed;
  }
  std::set<std::string_view> names;
  for (const fireworks::Firework& firework : file.fireworks()) {
    const auto refuse = [&](std::string_view why) {
      return absl::InvalidArgumentError(
          absl::StrCat("in the firework \"", firework.name(), "\", ", why));
    };
    if (firework.name().empty() || !names.insert(firework.name()).second) {
      return refuse("the name is empty or taken");
    }
    if (firework.radius() <= 0.0f || firework.climbs() <= 0.0f) {
      return refuse("the radius and climbs have to be over 0");
    }
    uint32_t stars = 0;
    for (const fireworks::Layer& layer : firework.layers()) {
      if (const absl::Status checked = CheckLayer(layer); !checked.ok()) {
        return refuse(checked.message());
      }
      stars += layer.stars();
    }
    if (stars == 0 || stars > kMostStars) {
      return refuse(
          absl::StrCat("there are ", stars, " stars, not 1 to ", kMostStars));
    }
  }
  return file;
}

}  // namespace nanommo
