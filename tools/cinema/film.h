#ifndef NANOMMO_TOOLS_CINEMA_FILM_H_
#define NANOMMO_TOOLS_CINEMA_FILM_H_

#include <string>
#include <vector>

#include <raylib.h>
#include "absl/status/statusor.h"

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"
#include "tools/cinema/film.pb.h"

namespace nanommo::cinema {

absl::StatusOr<Film> ReadFilm(const std::string& path);

/// Index in Lands().
int LandOf(const Shot& shot);

/// Same terrain as the server's first world.
Terrain TerrainOf(const world::World& world, int land);

/// 1 for real time, 0.25 for four times slower.
float SpeedAt(const Shot& shot, float seconds);

/// Maps film time to game time.
class Clock {
 public:
  explicit Clock(const Shot& shot) : shot_(shot), game_(shot.from()) {}

  /// Returns the game time that passed.
  float Advance(float seconds);

  float film() const { return film_; }
  float game() const { return game_; }

 private:
  const Shot& shot_;
  float film_ = 0.0f;
  float game_ = 0.0f;
};

Vector3 Place(const Point& point, const Terrain& terrain);

/// tall selects the camera for portrait video.
Camera3D CameraAt(const Shot& shot, float seconds, bool tall,
                  const Terrain& terrain);

/// Players and living monsters that stand in a building, tree, boulder or
/// terminal, one line each with the first game time.
std::vector<std::string> Overlaps(const Shot& shot, const Content& content,
                                  const Terrain& terrain);

/// Turns the height of players placed with `sea` or `island` into one above the
/// ground.
void Level(const Shot& shot, const Terrain& terrain, protocol::World& world);

/// Simulates a shot. Walks, charges, skills and hits.
class Stage {
 public:
  Stage(const Shot& shot, const Content& content);

  /// game must not decrease between calls.
  protocol::World At(float game);

 private:
  struct Foe {
    Monster spec;
    Vector2 at;
    float yaw = 0.0f;
    uint32_t hits = 1;
    bool fallen = false;
    protocol::Motion motion = protocol::MOTION_IDLE;
    /// Knockback path.
    Vector2 pushed_from{};
    Vector2 pushed_to{};
    float pushed_at = -1.0f;
    /// Meters over the ground, and m/s.
    float height = 0.0f;
    float rise = 0.0f;
  };

  struct Hit {
    float lands = 0.0f;
    float push = 0.0f;
    float lift = 0.0f;
  };

  struct Blow {
    float lasts = 0.0f;
    std::vector<Hit> hits;
    float reach = 0.0f;
    bool all = false;
    float arc = 0.0f;
    float blast = 0.0f;
  };
  Blow BlowOf(const Player& player, const Cast& cast) const;

  Vector2 PlayerAt(int player, float game) const;

  void Step(float from, float to);
  void Land(int player, const Cast& cast, const Hit& hit, float game);

  const Shot& shot_;
  const Content& content_;
  DashRules dash_;
  std::vector<Foe> foes_;
  float now_ = 0.0f;
};

}  // namespace nanommo::cinema

#endif  // NANOMMO_TOOLS_CINEMA_FILM_H_
