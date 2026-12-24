#include "client/scenery/standards.h"

#include <cstdint>
#include <map>
#include <vector>

#include "client/ui/battle_board.h"
#include "common/content/campus.h"

namespace nanommo {

namespace {

constexpr Color kNobodys{181, 162, 151, 255};

}  // namespace

std::vector<Banner> Banners(
    const campus::Campus& campus, const protocol::Battle& battle,
    const std::map<uint32_t, factions::Faction>& factions) {
  std::vector<Banner> banners;
  for (const auto& [id, holder] : Standards(battle, campus)) {
    const campus::Point* point = PointOf(campus, id);
    const auto faction = factions.find(holder);
    banners.push_back(
        {.point = id,
         .x = point->x(),
         .z = point->z(),
         .holder = holder,
         .color = faction != factions.end() ? GetColor(faction->second.color())
                                            : kNobodys,
         .emblem = faction != factions.end() ? faction->second.emblem()
                                             : factions::EMBLEM_NONE});
  }
  return banners;
}

}  // namespace nanommo
