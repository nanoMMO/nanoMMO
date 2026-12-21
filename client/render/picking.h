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

/// The player stands at you, and the NPC has to be near enough to talk to.
const Figure* PickNpc(const std::vector<Figure>& figures, const Ray& ray,
                      Vector3 you);

/// On our side in Campus Martius, where rival_of is our faction.
bool Ours(const Figure& figure, uint32_t rival_of);

/// enemy is the guild at war with ours.
bool Enemy(const Figure& figure, std::string_view enemy, uint32_t rival_of = 0);

/// An opponent in a duel or an enemy counts as a monster.
const Figure* PickMonster(const std::vector<Figure>& figures, const Ray& ray,
                          uint32_t opponent = 0, std::string_view enemy = {},
                          uint32_t rival_of = 0);

/// Of all kinds but you, alive or not.
const Figure* PickAnyone(const std::vector<Figure>& figures, const Ray& ray);

bool Picked(const Figure& figure, uint32_t target, uint32_t target_player);

/// Within the farthest a player sees.
std::optional<Vector3> PickGround(const Terrain& terrain, const Ray& ray);

/// Where the ground under the ray is under water.
std::optional<Vector3> PickWater(const Terrain& terrain, const Ray& ray);

std::vector<Cube> GroundCubes(const protocol::World& world,
                              const ItemTable& items, const Terrain& terrain);

std::optional<std::size_t> PickCube(const std::vector<Cube>& cubes,
                                    const Ray& ray, Vector3 you);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_PICKING_H_
