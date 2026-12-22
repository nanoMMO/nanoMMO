#include "client/ui/looks/view.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"

#include "client/ui/looks/hand.h"
#include "client/ui/theme.h"

namespace nanommo::looks {

namespace {

// How many strangers have their names shown, and within how many meters.
constexpr std::size_t kNamed = 6;
constexpr float kNear = 11.0f;

bool Apart(const ImVec4& a, const ImVec4& b) {
  return a.z < b.x || b.z < a.x || a.w < b.y || b.w < a.y;
}

}  // namespace

std::vector<ShownPlate> Settle(const std::vector<Plate>& plates, ImFont* font,
                               float size, const std::vector<ImVec4>& taken) {
  std::vector<ShownPlate> shown;
  for (const Plate& plate : plates) {
    shown.push_back({.plate = &plate});
  }
  const auto rank = [](const ShownPlate& one) {
    return std::pair{one.plate->kind != Plate::Kind::kAlly, one.plate->away};
  };
  std::ranges::sort(shown, {}, rank);
  std::vector<ImVec4> full = taken;
  std::size_t strangers = 0;
  for (ShownPlate& one : shown) {
    const Plate& plate = *one.plate;
    const bool ally = plate.kind == Plate::Kind::kAlly;
    const bool stranger = plate.kind == Plate::Kind::kPlayer &&
                          plate.away < kNear && strangers < kNamed;
    if (!ally && !stranger) {
      continue;
    }
    const ImVec2 extent = Extent(font, size, plate.name);
    const float room = Ui(6.0f);
    const ImVec4 box{plate.at.x - extent.x / 2.0f - room,
                     plate.at.y - extent.y - room,
                     plate.at.x + extent.x / 2.0f + room, plate.at.y + room};
    if (std::ranges::all_of(
            full, [&](const ImVec4& other) { return Apart(box, other); })) {
      one.named = true;
      full.push_back(box);
      strangers += stranger ? 1 : 0;
    }
  }
  // The far ones first, for the near to be over them.
  std::ranges::sort(shown, std::ranges::greater{},
                    [](const ShownPlate& one) { return one.plate->away; });
  return shown;
}

std::string CrowdLine(const std::vector<Plate>& plates) {
  std::map<std::string, int> guilds;
  for (const Plate& plate : plates) {
    if (!plate.guild.empty()) {
      ++guilds[plate.guild];
    }
  }
  const auto most = std::ranges::max_element(
      guilds, {}, [](const auto& guild) { return guild.second; });
  constexpr int kCrowd = 5;
  return most == guilds.end() || most->second < kCrowd
             ? std::string()
             : absl::StrCat(most->second, " of ", most->first, " here");
}

ImVec2 OnMap(const Ground& ground, ImVec2 min, ImVec2 max, float x, float z) {
  const float across = (x - ground.x) / ground.around;
  const float down = (z - ground.z) / ground.around;
  return {(min.x + max.x) / 2.0f + across * (max.x - min.x) / 2.0f,
          (min.y + max.y) / 2.0f + down * (max.y - min.y) / 2.0f};
}

Shore ShoreOf(const Ground& ground, ImVec2 min, ImVec2 max, int cells) {
  Shore shore;
  const auto across = static_cast<std::size_t>(cells + 1);
  std::vector<float> heights(across * across);
  const float step = 2.0f * ground.around / static_cast<float>(cells);
  for (std::size_t j = 0; j < across; ++j) {
    for (std::size_t i = 0; i < across; ++i) {
      heights[j * across + i] = ground.height(
          ground.x - ground.around + static_cast<float>(i) * step,
          ground.z - ground.around + static_cast<float>(j) * step);
    }
  }
  const auto at = [&](std::size_t i, std::size_t j) {
    return ImVec2{min.x + (max.x - min.x) * static_cast<float>(i) /
                              static_cast<float>(cells),
                  min.y + (max.y - min.y) * static_cast<float>(j) /
                              static_cast<float>(cells)};
  };
  for (std::size_t j = 0; j + 1 < across; ++j) {
    for (std::size_t i = 0; i + 1 < across; ++i) {
      const std::array<ImVec2, 4> corners = {at(i, j), at(i + 1, j),
                                             at(i + 1, j + 1), at(i, j + 1)};
      const std::array<float, 4> h = {
          heights[j * across + i], heights[j * across + i + 1],
          heights[(j + 1) * across + i + 1], heights[(j + 1) * across + i]};
      Path wet;
      Path edge;
      for (std::size_t k = 0; k < 4; ++k) {
        const std::size_t next = (k + 1) % 4;
        if (h[k] < 0.0f) {
          wet.push_back(corners[k]);
        }
        if ((h[k] < 0.0f) != (h[next] < 0.0f)) {
          const float share = h[k] / (h[k] - h[next]);
          const ImVec2 crossing{
              corners[k].x + (corners[next].x - corners[k].x) * share,
              corners[k].y + (corners[next].y - corners[k].y) * share};
          wet.push_back(crossing);
          edge.push_back(crossing);
        }
      }
      if (wet.size() >= 3) {
        shore.water.push_back(std::move(wet));
      }
      if (edge.size() >= 2) {
        shore.lines.emplace_back(edge[0], edge[1]);
      }
    }
  }
  return shore;
}

}  // namespace nanommo::looks
