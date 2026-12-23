#ifndef NANOMMO_CLIENT_RENDER_PICKING_H_
#define NANOMMO_CLIENT_RENDER_PICKING_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/cube.h"
#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// The closest hit within kTalkReach of `you`, or nullptr.
const Figure* PickNpc(const std::vector<Figure>& figures, const Ray& ray,
                      Vector3 you);

/// Same faction as the player in Campus Martius. rival_of is the player's.
bool Ours(const Figure& figure, uint32_t rival_of);

/// `enemy` is the tag of the guild at war with the player's.
bool Enemy(const Figure& figure, std::string_view enemy, uint32_t rival_of = 0);

/// Includes the duel opponent and enemy players.
const Figure* PickMonster(const std::vector<Figure>& figures, const Ray& ray,
                          uint32_t opponent = 0, std::string_view enemy = {},
                          uint32_t rival_of = 0);

/// Includes dead figures, excludes the player.
const Figure* PickAnyone(const std::vector<Figure>& figures, const Ray& ray);

bool Picked(const Figure& figure, uint32_t target, uint32_t target_player);

/// Up to the maximum view distance.
std::optional<Vector3> PickGround(const Terrain& terrain, const Ray& ray);

/// nullopt if the ray hits land above sea level.
std::optional<Vector3> PickWater(const Terrain& terrain, const Ray& ray);

std::vector<Cube> GroundCubes(const protocol::World& world,
                              const ItemTable& items, const Terrain& terrain);

std::optional<std::size_t> PickCube(const std::vector<Cube>& cubes,
                                    const Ray& ray, Vector3 you);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_PICKING_H_
