#ifndef NANOMMO_CLIENT_STANDARDS_H_
#define NANOMMO_CLIENT_STANDARDS_H_

#include <raylib.h>

#include <cstdint>
#include <map>
#include <vector>

#include "client/cube.h"
#include "common/content/campus.pb.h"
#include "common/content/factions.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// One of Campus Martius's standards as the client shows it: where it stands,
/// from the campus file, the faction that holds it, by its id, or 0 while its
/// warden does, and the colour it's shown in, its holder's, or the board's
/// muted grey for none.
struct Banner {
  uint32_t point = 0;
  float x = 0.0f;
  float z = 0.0f;
  uint32_t holder = 0;
  Color color = BLANK;
};

/// Each of the campus file's standards, in its order, as the battle has who
/// holds them.
std::vector<Banner> Banners(
    const campus::Campus& campus, const protocol::Battle& battle,
    const std::map<uint32_t, factions::Faction>& factions);

/// At each standard, a ring of low stones on flat bases, as round a gate, and
/// in its middle a pole with a bar across its top, from which a cloth hangs
/// in the banner's colour, as a legion's vexillum did.
std::vector<Cube> StandardCubes(const Terrain& terrain,
                                const std::vector<Banner>& banners);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_STANDARDS_H_
