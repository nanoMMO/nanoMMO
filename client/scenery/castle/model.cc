#include "client/scenery/castle/model.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/scenery/castle/courts.h"
#include "client/scenery/castle/rooms.h"
#include "common/content/castle.h"

namespace nanommo {

namespace {

// In meters, how far off a room with a door outside shows, and one without.
constexpr float kDoorsShow = 48.0f;
constexpr float kRoomsShow = 26.0f;
constexpr float kFittingsShow = 70.0f;

// Dark, for a doorway into a room that isn't drawn.
void ShutDoors(Masonry& masonry, const Quarry& quarry, const WallFrame& frame,
               const std::vector<CastleOpening>& openings, float radius,
               float thickness, float low, float high) {
  for (const CastleOpening& opening : openings) {
    if (!opening.window() && opening.sill > low - 0.5f && opening.sill < high) {
      AddPane(masonry, frame,
              radius > 0.0f ? GapOf(opening, radius) : GapOf(opening),
              -thickness, quarry.dark);
    }
  }
}

}  // namespace

CastleModel ModelOf(const castle::Castle& castle, const Storeys& storeys,
                    const Look& look) {
  const Quarry quarry(castle.look());
  const CastlePlan plan = PlanOf(castle);
  CastleModel model;
  for (int k = 0; k < castle.wings_size(); ++k) {
    Works outside;
    AddWing(outside, quarry, castle, plan, k);
    AddRoof(outside, quarry, castle, castle.wings(k));
    const castle::Wing& wing = castle.wings(k);
    for (const CastleButtress& buttress : plan.buttresses) {
      const float x = buttress.x - castle.x();
      const float z = buttress.z - castle.z();
      if (x > wing.in().x0() - 0.1f && x < wing.in().x1() + 0.1f &&
          z > wing.in().z0() - 0.1f && z < wing.in().z1() + 0.1f) {
        AddButtress(outside, quarry, buttress);
      }
    }
    model.parts.push_back(
        {.works = std::move(outside), .near = 0.0f, .inside = false});
  }
  for (const CastleRing& ring : plan.rings) {
    Works outside;
    AddTower(outside, quarry, castle, plan, ring, model.spouts);
    model.parts.push_back(
        {.works = std::move(outside), .near = 0.0f, .inside = false});
  }
  {
    Works walls;
    for (const CastleWall& wall : plan.walls) {
      if (wall.kind == CastleWall::Kind::kRampart) {
        AddRampart(walls, quarry, wall);
      } else if (wall.kind == CastleWall::Kind::kParapet) {
        AddBattlements(walls, quarry, wall);
      } else if (wall.kind == CastleWall::Kind::kRail &&
                 std::ranges::none_of(castle.wings(), [&](const auto& wing) {
                   const float x = wall.from.x - castle.x();
                   const float z = wall.from.z - castle.z();
                   return x > wing.in().x0() && x < wing.in().x1() &&
                          z > wing.in().z0() && z < wing.in().z1();
                 })) {
        AddRail(walls.main, quarry, wall);
      }
    }
    AddWalks(walls, quarry, castle);
    model.parts.push_back(
        {.works = std::move(walls), .near = 0.0f, .inside = false});
  }
  {
    Works cloisters;
    for (const castle::Cloister& cloister : castle.cloisters()) {
      AddCloister(cloisters, quarry, castle, cloister);
    }
    model.parts.push_back(
        {.works = std::move(cloisters), .near = 0.0f, .inside = false});
  }
  if (castle.has_bridge()) {
    Works bridge;
    AddBridge(bridge, quarry, castle, model.lanterns);
    model.parts.push_back(
        {.works = std::move(bridge), .near = 0.0f, .inside = false});
  }
  {
    Works ground;
    AddCourts(ground, quarry, Courts(castle), look.grass);
    model.parts.push_back(
        {.works = std::move(ground), .near = 0.0f, .inside = false});
  }
  // Which room each fitting is in, or the open air.
  const auto room_of = [&](const CastleFitting& fitting) {
    for (int k = 0; k < castle.wings_size(); ++k) {
      const castle::Rect& in = castle.wings(k).in();
      const float x = fitting.x - castle.x();
      const float z = fitting.z - castle.z();
      if (x > in.x0() && x < in.x1() && z > in.z0() && z < in.z1()) {
        return k;
      }
    }
    for (std::size_t k = 0; k < plan.rings.size(); ++k) {
      if (std::hypot(fitting.x - plan.rings[k].x, fitting.z - plan.rings[k].z) <
          plan.rings[k].inner) {
        return castle.wings_size() + static_cast<int>(k);
      }
    }
    return -1;
  };
  const auto plan_top = [&](const CastleRing& ring) {
    const castle::Tower& tower = castle.towers(ring.tower);
    return FloorOf(castle, tower.lowest() + tower.floors() - 1) + 0.02f;
  };
  Works open;
  for (std::size_t k = 0; k < plan.fittings.size(); ++k) {
    if (room_of(plan.fittings[k]) < 0) {
      AddFitting(open, quarry, plan.fittings[k], model.lanterns,
                 static_cast<uint32_t>(k));
    }
  }
  for (std::size_t k = 0; k < plan.walk.doorways.size(); ++k) {
    AddPassage(open, quarry, plan.walk.doorways[k],
               castle.doors(static_cast<int>(k)).kind());
  }
  model.parts.push_back(
      {.works = std::move(open), .near = kFittingsShow, .inside = false});
  for (int k = 0; k < castle.wings_size(); ++k) {
    const castle::Wing& wing = castle.wings(k);
    const int floors = wing.hall() > 0.0f ? 1 : wing.floors();
    for (int floor = 0; floor < floors; ++floor) {
      const int storey = wing.lowest() + floor;
      const float low = FloorOf(castle, storey);
      const float high = wing.hall() > 0.0f ? low + wing.hall() + wing.rise()
                                            : low + castle.storey();
      Works rooms;
      std::vector<Daylight> daylight;
      std::vector<Lamp> lamps;
      AddRooms(rooms, quarry, castle, plan, storeys, k, storey, daylight);
      for (std::size_t f = 0; f < plan.fittings.size(); ++f) {
        const CastleFitting& fitting = plan.fittings[f];
        if (room_of(fitting) == k && fitting.y > low - 0.5f &&
            fitting.y < high - 0.5f) {
          AddFitting(rooms, quarry, fitting, lamps, static_cast<uint32_t>(f));
        }
      }
      for (const CastleWall& wall : plan.walls) {
        if (wall.wing == k) {
          ShutDoors(rooms.shut, quarry, FaceOf(wall, true), wall.openings, 0.0f,
                    wall.thickness, low, high);
        }
      }
      Bake(rooms.main, lamps, daylight, plan, high - low);
      Bake(rooms.fine, lamps, daylight, plan, high - low);
      model.parts.push_back({.works = std::move(rooms),
                             .near = storey == 0 ? kDoorsShow : kRoomsShow,
                             .inside = true});
      model.lamps.insert(model.lamps.end(), lamps.begin(), lamps.end());
      model.rooms.push_back(
          {{castle.x() + wing.in().x0(), low - 0.3f,
            castle.z() + wing.in().z0()},
           {castle.x() + wing.in().x1(), high, castle.z() + wing.in().z1()}});
    }
  }
  for (std::size_t r = 0; r < plan.rings.size(); ++r) {
    const CastleRing& ring = plan.rings[r];
    Works rooms;
    std::vector<Lamp> lamps;
    AddTowerInside(rooms, quarry, castle, ring, lamps);
    for (std::size_t f = 0; f < plan.fittings.size(); ++f) {
      if (room_of(plan.fittings[f]) ==
          castle.wings_size() + static_cast<int>(r)) {
        AddFitting(rooms, quarry, plan.fittings[f], lamps,
                   static_cast<uint32_t>(f));
      }
    }
    ShutDoors(rooms.shut, quarry,
              WallFrame::Round({ring.x, 0.0f, ring.z}, ring.outer),
              ring.openings, ring.outer, ring.outer - ring.inner, ring.low,
              ring.high);
    if (castle.towers(ring.tower).top() == castle::Tower::BATTLEMENTS) {
      AddLathe(rooms.shut, {ring.x, 0.0f, ring.z},
               std::vector<Vector2>{{ring.outer, plan_top(ring)},
                                    {0.0f, plan_top(ring)}},
               16, true, quarry.flags);
    }
    const std::vector<Daylight> daylight = DaylightOf(ring);
    Bake(rooms.main, lamps, daylight, plan, 4.6f);
    Bake(rooms.fine, lamps, daylight, plan, 4.6f);
    const castle::Tower& tower = castle.towers(ring.tower);
    if (tower.top() == castle::Tower::BATTLEMENTS) {
      // Its top floor is under the sky.
      const float open_from =
          FloorOf(castle, tower.lowest() + tower.floors() - 1) - 0.05f;
      for (int k = 0; k < rooms.main.corners(); ++k) {
        if (rooms.main.At(k).y > open_from) {
          rooms.main.Light(k, 1.0f, 0.0f);
        }
      }
    }
    model.parts.push_back(
        {.works = std::move(rooms), .near = kDoorsShow, .inside = true});
    model.lamps.insert(model.lamps.end(), lamps.begin(), lamps.end());
    const float inner = ring.inner * 0.9f;
    model.rooms.push_back(
        {{ring.x - inner, ring.low, ring.z - inner},
         {ring.x + inner,
          tower.top() == castle::Tower::BATTLEMENTS ? ring.high - 0.5f
                                                    : ring.high + 3.0f,
          ring.z + inner}});
  }
  for (CastleModel::Part& part : model.parts) {
    if (!part.inside) {
      BakeNight(part.works.main, model.lanterns);
      BakeNight(part.works.fine, model.lanterns);
    }
  }
  return model;
}

}  // namespace nanommo
