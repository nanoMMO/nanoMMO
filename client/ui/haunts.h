#ifndef NANOMMO_CLIENT_UI_HAUNTS_H_
#define NANOMMO_CLIENT_UI_HAUNTS_H_

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "client/ui/looks/chart.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"
#include "server/world/monsters.h"

namespace nanommo {

/// The homes of a kind in groups, each with room for a stroll of up to `wander`
/// meters.
std::vector<looks::Haunt> HauntsOf(const std::vector<Home>& homes,
                                   uint32_t kind, float wander);

/// Finds where the monsters live that the quests in progress want killed.
class Haunts {
 public:
  explicit Haunts(const Content& content) : content_(content) {}

  /// In a land by its index into Lands(), whose homes it keeps until it is
  /// asked for another terrain.
  const std::vector<looks::Haunt>& In(const Terrain& terrain, int land,
                                      const protocol::Quests& yours);

 private:
  const Content& content_;
  /// Land and seed of the terrain that homes_ are on.
  std::optional<std::pair<int, uint32_t>> known_;
  std::vector<Home> homes_;
  std::vector<uint32_t> wanted_;
  std::vector<looks::Haunt> haunts_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_HAUNTS_H_
