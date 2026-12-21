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

/// Its place in Lands().
int LandOf(const Shot& shot);

/// As the server builds it for the first world.
Terrain TerrainOf(const world::World& world, int land);

/// 1 for as fast as the film, and 0.25 for four times slower.
float SpeedAt(const Shot& shot, float seconds);

/// The game's clock against the film's.
class Clock {
 public:
  explicit Clock(const Shot& shot) : shot_(shot), game_(shot.from()) {}

  /// Returns how far the game moved.
  float Advance(float seconds);

  float film() const { return film_; }
  float game() const { return game_; }

 private:
  const Shot& shot_;
  float film_ = 0.0f;
  float game_ = 0.0f;
};

Vector3 Place(const Point& point, const Terrain& terrain);

/// `tall` takes the camera for a tall picture.
Camera3D CameraAt(const Shot& shot, float seconds, bool tall,
                  const Terrain& terrain);

/// Plays a shot, with its walks, charges, skills and hits.
class Stage {
 public:
  Stage(const Shot& shot, const Content& content);

  /// `game` can't be before the last one.
  protocol::World At(float game);

 private:
  struct Foe {
    Monster spec;
    Vector2 at;
    float yaw = 0.0f;
    uint32_t hits = 1;
    bool fallen = false;
    protocol::Motion motion = protocol::MOTION_IDLE;
    /// While it's knocked back.
    Vector2 pushed_from{};
    Vector2 pushed_to{};
    float pushed_at = -1.0f;
  };

  struct Blow {
    float lasts = 0.0f;
    float lands = 0.0f;
    float reach = 0.0f;
    bool all = false;
    float push = 0.0f;
    float arc = 0.0f;
  };
  Blow BlowOf(const Player& player, const Cast& cast) const;

  Vector2 PlayerAt(int player, float game) const;

  void Step(float from, float to);
  void Land(int player, const Cast& cast, float game);

  const Shot& shot_;
  const Content& content_;
  std::vector<Foe> foes_;
  float now_ = 0.0f;
};

}  // namespace nanommo::cinema

#endif  // NANOMMO_TOOLS_CINEMA_FILM_H_
