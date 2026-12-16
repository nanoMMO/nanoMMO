#ifndef NANOMMO_CLIENT_SCENERY_LOBBY_H_
#define NANOMMO_CLIENT_SCENERY_LOBBY_H_

#include <raylib.h>

#include <vector>

#include "client/render/cube.h"
#include "common/content/campus.pb.h"
#include "common/terrain/terrain.h"
#include "server/world/walking.h"

namespace nanommo {

/// A faction's lobby in Campus Martius as the client draws it, the campus
/// file's room at the middle of the land on a cobbled floor above the highest
/// ground inside it.
class Lobby {
 public:
  /// Builds the room of the campus file's `lobby`, in the colours of its
  /// `lobby_look`, over the terrain.
  Lobby(const campus::Campus& campus, const Terrain& terrain);
  ~Lobby();

  Lobby(const Lobby&) = delete;
  Lobby& operator=(const Lobby&) = delete;

  /// Whether the place is within the room's walls, where players stand on
  /// its floor.
  bool Inside(float x, float z) const;

  /// The walls and columns, which hold the player's own predicted steps as
  /// the server's hold them.
  const Built& built() const { return built_; }
  /// The height of the floor, in metres.
  float floor() const { return floor_; }
  /// The floor, walls and columns, for the renderer to draw.
  const std::vector<Cube>& cubes() const { return cubes_; }

 private:
  Built built_;
  float floor_ = 0.0f;
  Texture2D pebbles_{};
  Texture2D cobbles_{};
  Texture2D stone_{};
  std::vector<Cube> cubes_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_LOBBY_H_
