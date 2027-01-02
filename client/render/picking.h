#ifndef NANOMMO_CLIENT_RENDER_PICKING_H_
#define NANOMMO_CLIENT_RENDER_PICKING_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "common/terrain/ground.h"

namespace nanommo {

/// Meters to an NPC for the F key, and at which a walk to one ends in a talk.
/// The server takes kTalkReach.
inline constexpr float kGreetReach = 3.0f;

/// Whether an NPC has something to say, to teach or to sell, or can be petted.
bool Answers(const Figure& figure);

/// The NPC with an id, or nullptr.
const Figure* NpcIn(const std::vector<Figure>& figures, uint32_t id);

/// The closest hit within `reach` meters of `you`, or nullptr.
const Figure* PickNpc(const std::vector<Figure>& figures, const Ray& ray,
                      Vector3 you, float reach);

/// The closest of those that PickNpc() takes, on the storey of `you` and within
/// `reach` meters of them, or nullptr.
const Figure* NearestNpc(const std::vector<Figure>& figures, const Figure& you,
                         float reach);

/// The closest hit on another player within 30 m of `you`, or nullptr.
const Figure* PickPlayer(const std::vector<Figure>& figures, const Ray& ray,
                         Vector3 you);

/// Same faction as the player in Campus Martius. rival_of is the player's.
bool Ours(const Figure& figure, uint32_t rival_of);

/// The players that this one may attack, as World::Hostile() on the server.
struct Hostility {
  /// Player id in a duel that has started, or 0.
  uint32_t opponent = 0;
  /// The guild at war with the player's, or empty.
  std::string guild;
  /// The player's faction in Campus Martius, or 0.
  uint32_t rival_of = 0;
};
bool Enemy(const Figure& figure, const Hostility& hostility);

/// A living monster or player that a hit of the player would hurt.
bool Attackable(const Figure& figure, const Hostility& hostility);

/// The closest of those that Attackable() takes, on the storey of `you` and
/// within `reach` meters of them, up to the edge of a large one, or nullptr.
const Figure* NearestFoe(std::span<const Figure> figures, const Figure& you,
                         const Hostility& hostility, float reach);

/// Whether `you` can have a figure as the target, which is within the 50 m up
/// to which units show their names.
bool InSight(const Figure& figure, Vector3 you);

/// The closest hit on one of those that Attackable() takes, InSight() of `you`,
/// or nullptr.
const Figure* PickMonster(const std::vector<Figure>& figures, const Ray& ray,
                          Vector3 you, const Hostility& hostility = {});

/// Includes dead figures, excludes the player.
const Figure* PickAnyone(const std::vector<Figure>& figures, const Ray& ray);

bool Picked(const Figure& figure, uint32_t target, uint32_t target_player);

/// Up to the maximum view distance, over the seams of joined lands too.
std::optional<Vector3> PickGround(const WorldGround& ground, const Ray& ray);

/// nullopt if the ray hits land above sea level.
std::optional<Vector3> PickWater(const WorldGround& ground, const Ray& ray);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_PICKING_H_
