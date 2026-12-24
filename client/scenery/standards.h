#ifndef NANOMMO_CLIENT_SCENERY_STANDARDS_H_
#define NANOMMO_CLIENT_SCENERY_STANDARDS_H_

#include <cstdint>
#include <map>
#include <vector>

#include <raylib.h>

#include "common/content/campus.pb.h"
#include "common/content/factions.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// The holder is a faction's id, or 0 while the warden has it.
struct Banner {
  uint32_t point = 0;
  float x = 0.0f;
  float z = 0.0f;
  uint32_t holder = 0;
  Color color = BLANK;
  factions::Emblem emblem = factions::EMBLEM_NONE;
};

/// In the campus file's order.
std::vector<Banner> Banners(
    const campus::Campus& campus, const protocol::Battle& battle,
    const std::map<uint32_t, factions::Faction>& factions);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_STANDARDS_H_
