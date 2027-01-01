#include "client/scenery/castle/model.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/scenery/castle/courts.h"
#include "client/scenery/castle/rooms.h"
#include "common/content/castle.h"

namespace nanommo {

namespace {

// In meters, how far off a room with a door outside shows, and one without.
constexpr float kDoorsShow = 48.0f;
constexpr float kRoomsShow = 26.0f;
constexpr float kFittingsShow = 170.0f;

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

// Whether a gallery or a stair opens the floor of the storey to the one under
// it.
bool OpenBelow(const castle::Castle& castle, const castle::Wing& wing,
               int storey) {
  return std::ranges::any_of(castle.slabs(), [&](const castle::Slab& slab) {
    return slab.hole() && slab.storey() == storey &&
           slab.in().x0() >= wing.in().x0() &&
           slab.in().x1() <= wing.in().x1() &&
           slab.in().z0() >= wing.in().z0() && slab.in().z1() <= wing.in().z1();
  });
}

void AddWingInside(CastleModel& model, const Quarry& quarry,
                   const castle::Castle& castle, const CastlePlan& plan,
                   const Storeys& storeys, const std::vector<Blocker>& blockers,
                   int k,
                   const std::function<int(const CastleFitting&)>& room_of,
                   std::vector<Daylight>& daylight) {
  struct Rooms {
    Works works;
    std::vector<Daylight> daylight;
    std::vector<Lamp> lamps;
    float low = 0.0f;
    float high = 0.0f;
  };
  const castle::Wing& wing = castle.wings(k);
  std::vector<Rooms> floors(wing.hall() > 0.0f ? 1 : wing.floors());
  for (std::size_t floor = 0; floor < floors.size(); ++floor) {
    const int storey = wing.lowest() + static_cast<int>(floor);
    Rooms& rooms = floors[floor];
    rooms.low = FloorOf(castle, storey);
    rooms.high = wing.hall() > 0.0f ? rooms.low + wing.hall() + wing.rise()
                                    : rooms.low + castle.storey();
    AddRooms(rooms.works, quarry, castle, plan, storeys, k, storey,
             rooms.daylight);
    for (std::size_t f = 0; f < plan.fittings.size(); ++f) {
      const CastleFitting& fitting = plan.fittings[f];
      if (room_of(fitting) == k && fitting.y > rooms.low - 0.5f &&
          fitting.y < rooms.high - 0.5f) {
        AddFitting(rooms.works, quarry, fitting, rooms.lamps,
                   static_cast<uint32_t>(f));
      }
    }
    for (const CastleWall& wall : plan.walls) {
      if (wall.wing == k) {
        ShutDoors(rooms.works.shut, quarry, FaceOf(wall, true), wall.openings,
                  0.0f, wall.thickness, rooms.low, rooms.high);
      }
    }
    daylight.insert(daylight.end(), rooms.daylight.begin(),
                    rooms.daylight.end());
    model.lamps.insert(model.lamps.end(), rooms.lamps.begin(),
                       rooms.lamps.end());
    model.rooms.push_back({{castle.x() + wing.in().x0(), rooms.low - 0.3f,
                            castle.z() + wing.in().z0()},
                           {castle.x() + wing.in().x1(), rooms.high,
                            castle.z() + wing.in().z1()}});
  }
  for (std::size_t floor = 0; floor < floors.size(); ++floor) {
    const int storey = wing.lowest() + static_cast<int>(floor);
    Rooms& rooms = floors[floor];
    std::vector<Lamp> lamps = rooms.lamps;
    float tall = rooms.high - rooms.low;
    const auto share = [&](std::size_t other) {
      lamps.insert(lamps.end(), floors[other].lamps.begin(),
                   floors[other].lamps.end());
      tall = 2.0f * (rooms.high - rooms.low);
    };
    if (floor > 0 && OpenBelow(castle, wing, storey)) {
      share(floor - 1);
    }
    if (floor + 1 < floors.size() && OpenBelow(castle, wing, storey + 1)) {
      share(floor + 1);
    }
    Bake(rooms.works, lamps, rooms.daylight, plan, blockers, tall);
    AddPart(model, {.works = std::move(rooms.works),
                    .near = storey == 0 ? kDoorsShow : kRoomsShow,
                    .inside = true});
  }
}

}  // namespace

void AddPart(CastleModel& model, CastleModel::Part part) {
  part.works.main.Fit();
  part.works.fine.Fit();
  part.works.shut.Fit();
  model.parts.push_back(std::move(part));
}

CastleModel ModelOf(const castle::Castle& castle, const Storeys& storeys,
                    const Look& look) {
  const Quarry quarry(castle.look());
  const CastlePlan plan = PlanOf(castle);
  const std::vector<Blocker> blockers = BlockersOf(plan);
  CastleModel model;
  const bool buried = castle.buried();
  for (int k = 0; k < castle.wings_size() && !buried; ++k) {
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
    AddPart(model,
            {.works = std::move(outside), .near = 0.0f, .inside = false});
  }
  for (const CastleRing& ring : plan.rings) {
    Works outside;
    AddTower(outside, quarry, castle, plan, ring, model.spouts);
    AddPart(model,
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
    AddPart(model, {.works = std::move(walls), .near = 0.0f, .inside = false});
  }
  {
    Works cloisters;
    for (const castle::Cloister& cloister : castle.cloisters()) {
      AddCloister(cloisters, quarry, castle, cloister);
    }
    AddPart(model,
            {.works = std::move(cloisters), .near = 0.0f, .inside = false});
  }
  if (castle.has_bridge()) {
    Works bridge;
    AddBridge(bridge, quarry, castle, model.lanterns);
    AddDeck(model, quarry, castle);
    AddPart(model, {.works = std::move(bridge), .near = 0.0f, .inside = false});
  }
  if (!buried) {
    AddCourts(model, quarry, Courts(castle), LevelColor(look));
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
    const Doorway& door = plan.walk.doorways[k];
    // Mechanisms draws a portcullis that moves.
    AddPassage(open, quarry, door,
               door.after > 0 ? castle::Door::OPEN
                              : castle.doors(static_cast<int>(k)).kind());
  }
  AddPart(model,
          {.works = std::move(open), .near = kFittingsShow, .inside = false});
  std::vector<Daylight> daylight;
  for (int k = 0; k < castle.wings_size(); ++k) {
    AddWingInside(model, quarry, castle, plan, storeys, blockers, k, room_of,
                  daylight);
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
    const std::vector<Daylight> windows = DaylightOf(ring);
    Bake(rooms, lamps, windows, plan, blockers, 4.6f);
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
    AddPart(model,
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
    if (part.inside) {
      continue;
    }
    if (buried) {
      Bake(part.works, model.lamps, daylight, plan, blockers, castle.storey());
    } else {
      BakeWithin(part.works.main, model.lamps, daylight, castle, plan,
                 blockers);
      BakeWithin(part.works.fine, model.lamps, daylight, castle, plan,
                 blockers);
      BakeNight(part.works.main, model.lanterns);
      BakeNight(part.works.fine, model.lanterns);
    }
  }
  return model;
}

void Move(CastleModel& model, Place middle) {
  const Vector3 by{middle.x, 0.0f, middle.z};
  const auto move = [by](Vector3& at) { at = Vector3Add(at, by); };
  for (CastleModel::Part& part : model.parts) {
    part.works.main.Move(by);
    part.works.fine.Move(by);
    part.works.shut.Move(by);
    for (Flame& fire : part.works.fires) {
      move(fire.at);
    }
  }
  for (std::vector<Lamp>* lamps : {&model.lamps, &model.lanterns}) {
    for (Lamp& lamp : *lamps) {
      move(lamp.at);
    }
  }
  for (Spout& spout : model.spouts) {
    move(spout.at);
  }
  for (BoundingBox& room : model.rooms) {
    move(room.min);
    move(room.max);
  }
}

}  // namespace nanommo
