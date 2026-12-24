#ifndef NANOMMO_CLIENT_SCENERY_CASTLE_PARTS_H_
#define NANOMMO_CLIENT_SCENERY_CASTLE_PARTS_H_

#include <array>
#include <cstdint>
#include <vector>

#include <raylib.h>

#include "client/scenery/castle/masonry.h"
#include "common/content/castle.h"
#include "common/terrain/storeys.h"

namespace nanommo {

/// The castle's materials in its own colors.
struct Quarry {
  explicit Quarry(const castle::Look& look);

  Skin stone;
  Skin trim;
  Skin flags;
  Skin slate;
  Skin wood;
  Skin plaster;
  Skin glass;
  Skin pane;
  Skin cloth;
  Skin gold;
  Skin iron;
  Skin rock;
  Skin dark;
  Skin flame;
  Skin books;
  Skin water;
};

/// What's always drawn, what's drawn from nearby on top of it, and what's drawn
/// in its place from afar.
struct Works {
  Masonry main;
  Masonry fine;
  Masonry shut;
};

/// The feet of a wall and of a tower, by height over the court and how far they
/// stand out of the face.
inline constexpr std::array<Vector2, 3> kWallFoot = {
    {{-1.6f, 0.28f}, {0.95f, 0.28f}, {1.3f, 0.0f}}};
inline constexpr std::array<Vector2, 3> kTowerFoot = {
    {{-2.0f, 0.45f}, {0.4f, 0.4f}, {1.8f, 0.0f}}};

/// Where a gargoyle's water leaves its mouth.
struct Spout {
  Vector3 at;
  Vector3 way;
};

/// A light on a wall or a table, in meters.
struct Lamp {
  Vector3 at;
  float reach = 7.0f;
  float power = 1.0f;
};

Gap GapOf(const CastleOpening& opening);
/// For a round face, whose opening is by the turn.
Gap GapOf(const CastleOpening& opening, float radius);

/// The frame's u is the wall's own length from its start, on the outer side of
/// its left or of its right.
WallFrame FaceOf(const CastleWall& wall, bool left);

/// A window's splay, tracery, sill and hood, with its glass behind them.
void DressWindow(Works& works, const Quarry& quarry, const WallFrame& frame,
                 const CastleOpening& opening, const Gap& gap, uint32_t seed);
void DressInside(Masonry& masonry, const Quarry& quarry, const WallFrame& frame,
                 const CastleOpening& opening, const Gap& gap, float thickness,
                 uint32_t seed);
/// The rings of stone round an archway.
void DressArch(Works& works, const Quarry& quarry, const WallFrame& frame,
               const Gap& gap);

/// The way through the walls at a doorway, with its leaves or its portcullis.
void AddPassage(Works& works, const Quarry& quarry, const Doorway& door,
                castle::Door::Kind kind);

void AddWing(Works& works, const Quarry& quarry, const castle::Castle& castle,
             const CastlePlan& plan, int wing);
void AddRoof(Works& works, const Quarry& quarry, const castle::Castle& castle,
             const castle::Wing& wing);
/// The roof's own timber, from inside.
void AddRafters(Masonry& masonry, const Quarry& quarry,
                const castle::Castle& castle, const castle::Wing& wing);
void AddBattlements(Works& works, const Quarry& quarry, const CastleWall& wall);
void AddRampart(Works& works, const Quarry& quarry, const CastleWall& wall);
void AddCloister(Works& works, const Quarry& quarry,
                 const castle::Castle& castle,
                 const castle::Cloister& cloister);
void AddBridge(Works& works, const Quarry& quarry, const castle::Castle& castle,
               std::vector<Lamp>& lamps);
void AddButtress(Works& works, const Quarry& quarry,
                 const CastleButtress& buttress);
void AddRail(Masonry& masonry, const Quarry& quarry, const CastleWall& wall);

void AddTower(Works& works, const Quarry& quarry, const castle::Castle& castle,
              const CastlePlan& plan, const CastleRing& ring,
              std::vector<Spout>& spouts);
/// Its stair, its rooms, its lamps and the wall's inner side.
void AddTowerInside(Works& works, const Quarry& quarry,
                    const castle::Castle& castle, const CastleRing& ring,
                    std::vector<Lamp>& lamps);

/// Crouched on its corner and looking out, at a size of 1 about 1.6 m long.
Spout AddGargoyle(Masonry& masonry, const Quarry& quarry, Vector3 at, float yaw,
                  float size, bool roofed, uint32_t seed);

void AddFitting(Works& works, const Quarry& quarry,
                const CastleFitting& fitting, std::vector<Lamp>& lamps,
                uint32_t seed);
/// At its wick, in meters.
void AddFlame(Works& works, const Quarry& quarry, Vector3 at, float tall,
              float wide);
void AddTorch(Works& works, const Quarry& quarry, Vector3 at, Vector3 out,
              std::vector<Lamp>& lamps);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_CASTLE_PARTS_H_
