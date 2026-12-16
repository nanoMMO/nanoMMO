#ifndef NANOMMO_CLIENT_SCENERY_LOBBY_H_
#define NANOMMO_CLIENT_SCENERY_LOBBY_H_

#include <raylib.h>

#include <vector>

#include "client/render/cube.h"
#include "common/content/campus.pb.h"
#include "common/terrain/terrain.h"
#include "server/world/walking.h"

namespace nanommo {

class Lobby {
 public:
  Lobby(const campus::Campus& campus, const Terrain& terrain);
  ~Lobby();

  Lobby(const Lobby&) = delete;
  Lobby& operator=(const Lobby&) = delete;

  bool Inside(float x, float z) const;

  const Built& built() const { return built_; }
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
