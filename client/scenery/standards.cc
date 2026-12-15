#include "client/scenery/standards.h"

#include <cmath>
#include <cstdint>
#include <map>
#include <numbers>
#include <vector>

#include "client/scenery/atmosphere.h"
#include "client/ui/battle_board.h"
#include "common/content/campus.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

// The board's muted grey, for a standard its warden holds.
constexpr Color kNobodys{181, 162, 151, 255};

// A ring wide enough for the crowd round its boss to stand in.
constexpr int kStones = 8;
constexpr float kRing = 3.5f;
constexpr Vector3 kStone{0.45f, 1.1f, 0.45f};
constexpr Vector3 kBase{0.7f, 0.25f, 0.7f};
constexpr float kSunk = 0.1f;

// The pole stands taller than a boss, so that its cloth shows over the
// fight, and from across the field.
constexpr Vector3 kPole{0.16f, 7.0f, 0.16f};
constexpr Vector3 kBar{1.7f, 0.12f, 0.12f};
constexpr Vector3 kCloth{1.4f, 1.6f, 0.06f};
// The bar is a little under the pole's top.
constexpr float kBarDown = 0.25f;
constexpr Color kWood{92, 64, 40, 255};

}  // namespace

std::vector<Banner> Banners(
    const campus::Campus& campus, const protocol::Battle& battle,
    const std::map<uint32_t, factions::Faction>& factions) {
  std::vector<Banner> banners;
  for (const auto& [id, holder] : Standards(battle, campus)) {
    const campus::Point* point = PointOf(campus, id);
    const auto faction = factions.find(holder);
    banners.push_back({.point = id,
                       .x = point->x(),
                       .z = point->z(),
                       .holder = holder,
                       .color = faction != factions.end()
                                    ? GetColor(faction->second.color())
                                    : kNobodys});
  }
  return banners;
}

std::vector<Cube> StandardCubes(const Terrain& terrain,
                                const std::vector<Banner>& banners) {
  const Color rock = LookOf(BattleLand()).rock;
  std::vector<Cube> cubes;
  for (const Banner& banner : banners) {
    for (int i = 0; i < kStones; ++i) {
      const float angle = 2.0f * std::numbers::pi_v<float> * i / kStones;
      const float x = banner.x + kRing * std::cos(angle);
      const float z = banner.z + kRing * std::sin(angle);
      // A cube's position is its middle, so it goes up by half its height.
      const float ground = terrain.Height(x, z);
      cubes.push_back({.position = {x, ground + kBase.y / 2 - kSunk, z},
                       .size = kBase,
                       .color = rock});
      cubes.push_back({.position = {x, ground + kStone.y / 2, z},
                       .size = kStone,
                       .color = rock,
                       .shape = Shape::kSpire});
    }
    const float ground = terrain.Height(banner.x, banner.z);
    const float bar = ground + kPole.y - kBarDown;
    cubes.push_back({.position = {banner.x, ground + kPole.y / 2, banner.z},
                     .size = kPole,
                     .color = kWood});
    cubes.push_back(
        {.position = {banner.x, bar, banner.z}, .size = kBar, .color = kWood});
    cubes.push_back(
        {.position = {banner.x, bar - kBar.y / 2 - kCloth.y / 2, banner.z},
         .size = kCloth,
         .color = banner.color});
  }
  return cubes;
}

}  // namespace nanommo
