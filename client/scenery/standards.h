#ifndef NANOMMO_CLIENT_SCENERY_STANDARDS_H_
#define NANOMMO_CLIENT_SCENERY_STANDARDS_H_

#include <cstdint>
#include <map>
#include <vector>

#include <raylib.h>

#include "client/render/cube.h"
#include "common/content/campus.pb.h"
#include "common/content/factions.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The holder is a faction's id, or 0 while the warden has it.
struct Banner {
  uint32_t point = 0;
  float x = 0.0f;
  float z = 0.0f;
  uint32_t holder = 0;
  Color color = BLANK;
};

/// In the campus file's order.
std::vector<Banner> Banners(
    const campus::Campus& campus, const protocol::Battle& battle,
    const std::map<uint32_t, factions::Faction>& factions);

/// A ring of low stones at each standard, round a pole with its holder's cloth.
std::vector<Cube> StandardCubes(const Terrain& terrain,
                                const std::vector<Banner>& banners);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_STANDARDS_H_
