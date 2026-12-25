#ifndef NANOMMO_CLIENT_SCENERY_LOBBY_H_
#define NANOMMO_CLIENT_SCENERY_LOBBY_H_

#include <vector>

#include "client/render/camera.h"
#include "client/scenery/castle/model.h"
#include "common/content/campus.pb.h"
#include "common/content/factions.pb.h"
#include "common/terrain/terrain.h"
#include "server/world/walking.h"

namespace nanommo {

/// A faction's lobby in Campus Martius, on a floor over the highest ground and
/// the columns on it.
class Lobby {
 public:
  Lobby(const campus::Campus& campus, const Terrain& terrain);

  bool Inside(float x, float z) const;

  /// The walls and columns, for the player's predicted steps.
  const Built& built() const { return built_; }
  /// In meters.
  float floor() const { return floor_; }

  /// With the flags of the faction.
  CastleModel Model(const factions::Faction& faction) const;
  /// The walls and the vault over the aisle, for the camera.
  std::vector<Bulk> Bulks() const;

 private:
  campus::Campus campus_;
  Built built_;
  float floor_ = 0.0f;
  float bottom_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_LOBBY_H_
