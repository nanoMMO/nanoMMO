#ifndef NANOMMO_CLIENT_SCENERY_LOBBY_H_
#define NANOMMO_CLIENT_SCENERY_LOBBY_H_

#include <vector>

#include <raylib.h>

#include "client/render/cube.h"
#include "common/content/campus.pb.h"
#include "common/terrain/terrain.h"
#include "server/world/walking.h"

namespace nanommo {

/// A faction's lobby in Campus Martius, on a floor over the highest ground.
class Lobby {
 public:
  Lobby(const campus::Campus& campus, const Terrain& terrain);
  ~Lobby();

  Lobby(const Lobby&) = delete;
  Lobby& operator=(const Lobby&) = delete;

  bool Inside(float x, float z) const;

  /// The walls and columns, for the player's predicted steps.
  const Built& built() const { return built_; }
  /// In meters.
  float floor() const { return floor_; }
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
