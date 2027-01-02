#include "common/content/castle.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"

namespace nanommo {

namespace {

using castle::Castle;

// Meters.
constexpr float kFooting = 1.5f;
constexpr float kRail = 0.2f;
constexpr float kRailTall = 1.05f;
constexpr float kParapet = 0.45f;
constexpr float kParapetTall = 1.0f;
constexpr float kBeside = 1.7f;
constexpr float kPillar = 0.7f;
constexpr float kDrum = 0.35f;
constexpr float kPier = 1.5f;
constexpr float kCorner = 1.2f;

float Middle(float a, float b) { return (a + b) / 2.0f; }

float Chord(float radius, float off) {
  return std::sqrt(std::max(radius * radius - off * off, 0.0f));
}

int LowestOf(const castle::Wing& wing) { return wing.lowest(); }

/// Top of a tower's wall, at the roof or the walkway of the battlements.
float TopOf(const Castle& castle, const castle::Tower& tower) {
  const int top = tower.lowest() + tower.floors() - 1;
  return tower.top() == castle::Tower::CONE ? FloorOf(castle, top + 1)
                                            : FloorOf(castle, top);
}

class Builder {
 public:
  explicit Builder(const Castle& castle) : castle_(castle) {
    plan_.ground = castle.crag().height();
  }

  CastlePlan Build() {
    for (int k = 0; k < castle_.wings_size(); ++k) {
      Raise(k);
    }
    for (const castle::Partition& partition : castle_.partitions()) {
      Divide(partition);
    }
    for (const castle::Rampart& rampart : castle_.ramparts()) {
      Raise(rampart);
    }
    for (const castle::Slab& slab : castle_.slabs()) {
      Lay(slab);
    }
    for (const castle::Steps& steps : castle_.steps()) {
      Lay(steps);
    }
    for (int k = 0; k < castle_.towers_size(); ++k) {
      RaiseTower(k);
    }
    EndAtTowers();
    if (castle_.has_bridge()) {
      Span(castle_.bridge());
    }
    for (const castle::Cloister& cloister : castle_.cloisters()) {
      Raise(cloister);
    }
    for (const castle::Door& door : castle_.doors()) {
      Cut(door);
    }
    for (int k = 0; k < castle_.wings_size(); ++k) {
      Light(k);
      Prop(castle_.wings(k));
    }
    for (CastleRing& ring : plan_.rings) {
      Light(ring);
    }
    for (const castle::Fitting& fitting : castle_.fittings()) {
      Furnish(fitting);
    }
    Block();
    return std::move(plan_);
  }

 private:
  float X(float x) const { return castle_.x() + x; }
  float Z(float z) const { return castle_.z() + z; }

  Floor Flat(int storey, const castle::Rect& in, float height) const {
    return {.storey = storey,
            .x0 = X(in.x0()),
            .z0 = Z(in.z0()),
            .x1 = X(in.x1()),
            .z1 = Z(in.z1()),
            .low = height,
            .high = height};
  }

  void Close(const castle::Rect& in, int storey) {
    Floor hole = Flat(storey, in, 0.0f);
    hole.hole = true;
    plan_.walk.floors.push_back(hole);
  }

  void Raise(int index) {
    const castle::Wing& wing = castle_.wings(index);
    const castle::Rect& in = wing.in();
    const float half = wing.wall() / 2.0f;
    const float eaves = EavesOf(castle_, wing);
    const float low = FloorOf(castle_, LowestOf(wing)) - kFooting;
    const float x0 = X(in.x0());
    const float z0 = Z(in.z0());
    const float x1 = X(in.x1());
    const float z1 = Z(in.z1());
    const auto wall = [&](Place from, Place to) {
      plan_.walls.push_back({.kind = CastleWall::Kind::kWing,
                             .from = from,
                             .to = to,
                             .thickness = wing.wall(),
                             .low = low,
                             .high = eaves,
                             .left_out = true,
                             .wing = index});
    };
    // Clockwise seen from above, which keeps the outside on the left.
    wall({x0, z0 + half}, {x1, z0 + half});
    wall({x1 - half, z0 + wing.wall()}, {x1 - half, z1 - wing.wall()});
    wall({x1, z1 - half}, {x0, z1 - half});
    wall({x0 + half, z1 - wing.wall()}, {x0 + half, z0 + wing.wall()});
    const int floors = wing.hall() > 0.0f ? 1 : wing.floors();
    for (int k = 0; k < floors; ++k) {
      const int storey = wing.lowest() + k;
      if (storey != 0) {
        plan_.walk.floors.push_back(Flat(storey, in, FloorOf(castle_, storey)));
      }
    }
    if (wing.lowest() < 0) {
      plan_.walk.covers.push_back({.kind = Cover::Kind::kFlat,
                                   .x = Middle(x0, x1),
                                   .z = Middle(z0, z1),
                                   .half_x = (x1 - x0) / 2.0f,
                                   .half_z = (z1 - z0) / 2.0f,
                                   .eaves = plan_.ground - 0.5f,
                                   .ridge = plan_.ground - 0.5f});
    }
    if (wing.roof() == castle::Wing::WALK) {
      const int top = wing.lowest() + wing.floors();
      plan_.walk.floors.push_back(Flat(top, in, eaves));
      const auto parapet = [&](Place from, Place to) {
        AddParapet(from, to, eaves, true);
      };
      const float inset = kParapet / 2.0f;
      parapet({x0, z0 + inset}, {x1, z0 + inset});
      parapet({x1 - inset, z0 + kParapet}, {x1 - inset, z1 - kParapet});
      parapet({x1, z1 - inset}, {x0, z1 - inset});
      parapet({x0 + inset, z1 - kParapet}, {x0 + inset, z0 + kParapet});
      return;
    }
    Cover cover{.kind = Cover::Kind::kHipped,
                .x = Middle(x0, x1),
                .z = Middle(z0, z1),
                .half_x = (x1 - x0) / 2.0f + 0.5f,
                .half_z = (z1 - z0) / 2.0f + 0.5f,
                .eaves = eaves,
                .ridge = eaves + wing.rise()};
    if (wing.roof() == castle::Wing::GABLE_EAST) {
      cover.kind = Cover::Kind::kGableX;
    } else if (wing.roof() == castle::Wing::GABLE_SOUTH) {
      cover.kind = Cover::Kind::kGableZ;
    }
    plan_.walk.covers.push_back(cover);
  }

  /// Cuts parapets where they run into a tower.
  void EndAtTowers() {
    std::vector<CastleWall> walls;
    for (const CastleWall& wall : plan_.walls) {
      if (wall.kind != CastleWall::Kind::kParapet) {
        walls.push_back(wall);
        continue;
      }
      std::vector<CastleWall> left{wall};
      for (const CastleRing& ring : plan_.rings) {
        std::vector<CastleWall> pieces;
        for (const CastleWall& piece : left) {
          const float length = piece.length();
          const float ux = (piece.to.x - piece.from.x) / length;
          const float uz = (piece.to.z - piece.from.z) / length;
          const float dx = ring.x - piece.from.x;
          const float dz = ring.z - piece.from.z;
          const float along = dx * ux + dz * uz;
          const float off = dx * uz - dz * ux;
          const float under = ring.outer * ring.outer - off * off;
          const float half = std::sqrt(std::max(under, 0.0f)) - 0.05f;
          if (ring.high < piece.low || half <= 0.0f || along + half <= 0.0f ||
              along - half >= length) {
            pieces.push_back(piece);
            continue;
          }
          const auto keep = [&](float from, float to) {
            if (to - from > 0.3f) {
              CastleWall kept = piece;
              kept.from = {piece.from.x + from * ux, piece.from.z + from * uz};
              kept.to = {piece.from.x + to * ux, piece.from.z + to * uz};
              pieces.push_back(kept);
            }
          };
          keep(0.0f, along - half);
          keep(along + half, length);
        }
        left = std::move(pieces);
      }
      walls.insert(walls.end(), left.begin(), left.end());
    }
    plan_.walls = std::move(walls);
  }

  void AddParapet(Place from, Place to, float walk, bool battlements) {
    plan_.walls.push_back(
        {.kind =
             battlements ? CastleWall::Kind::kParapet : CastleWall::Kind::kRail,
         .from = from,
         .to = to,
         .thickness = battlements ? kParapet : kRail,
         .low = walk,
         .high = walk + (battlements ? kParapetTall : kRailTall),
         .left_out = true,
         .right_out = true});
  }

  void Divide(const castle::Partition& partition) {
    const int floors = std::max(partition.floors(), 1);
    plan_.walls.push_back(
        {.kind = CastleWall::Kind::kPartition,
         .from = {X(partition.x0()), Z(partition.z0())},
         .to = {X(partition.x1()), Z(partition.z1())},
         .thickness = partition.thickness(),
         .low = FloorOf(castle_, partition.storey()),
         .high = FloorOf(castle_, partition.storey() + floors)});
  }

  void Raise(const castle::Rampart& rampart) {
    const Place from{X(rampart.x0()), Z(rampart.z0())};
    const Place to{X(rampart.x1()), Z(rampart.z1())};
    const float walk = FloorOf(castle_, rampart.storey());
    const float half = rampart.thickness() / 2.0f;
    plan_.walls.push_back({.kind = CastleWall::Kind::kRampart,
                           .from = from,
                           .to = to,
                           .thickness = rampart.thickness(),
                           .low = plan_.ground - 2.0f * kFooting,
                           .high = walk,
                           .left_out = true,
                           .right_out = true});
    const bool along_x = from.z == to.z;
    plan_.walk.floors.push_back(
        {.storey = rampart.storey(),
         .x0 = std::min(from.x, to.x) - (along_x ? 0.0f : half),
         .z0 = std::min(from.z, to.z) - (along_x ? half : 0.0f),
         .x1 = std::max(from.x, to.x) + (along_x ? 0.0f : half),
         .z1 = std::max(from.z, to.z) + (along_x ? half : 0.0f),
         .low = walk,
         .high = walk});
    for (const float side : {-1.0f, 1.0f}) {
      // The side at -1 is north or west, the one at 1 south or east.
      const castle::Side facing =
          along_x ? (side < 0.0f ? castle::NORTH : castle::SOUTH)
                  : (side < 0.0f ? castle::WEST : castle::EAST);
      const bool battlements = rampart.both() || facing == rampart.outer();
      const float off = side * (half - (battlements ? kParapet : kRail) / 2.0f);
      AddParapet(
          {from.x + (along_x ? 0.0f : off), from.z + (along_x ? off : 0.0f)},
          {to.x + (along_x ? 0.0f : off), to.z + (along_x ? off : 0.0f)}, walk,
          battlements);
    }
  }

  void AddRails(const castle::Rect& in, float height,
                const google::protobuf::RepeatedField<int>& sides) {
    const float inset = kRail / 2.0f;
    const float x0 = X(in.x0()) + inset;
    const float z0 = Z(in.z0()) + inset;
    const float x1 = X(in.x1()) - inset;
    const float z1 = Z(in.z1()) - inset;
    for (const int side : sides) {
      switch (side) {
        case castle::NORTH:
          AddParapet({x0, z0}, {x1, z0}, height, false);
          break;
        case castle::EAST:
          AddParapet({x1, z0}, {x1, z1}, height, false);
          break;
        case castle::SOUTH:
          AddParapet({x0, z1}, {x1, z1}, height, false);
          break;
        default:
          AddParapet({x0, z0}, {x0, z1}, height, false);
          break;
      }
    }
  }

  float HeightOf(const castle::Slab& slab) const {
    return slab.raised() > 0.0f ? plan_.ground + slab.raised()
                                : FloorOf(castle_, slab.storey());
  }

  // Of what stands on a storey at a place, which can be a dais.
  float FloorUnder(int storey, float x, float z) const {
    const auto dais =
        std::ranges::find_if(castle_.slabs(), [&](const castle::Slab& slab) {
          const castle::Rect& in = slab.in();
          return slab.storey() == storey && slab.raised() > 0.0f &&
                 x > X(in.x0()) && x < X(in.x1()) && z > Z(in.z0()) &&
                 z < Z(in.z1());
        });
    return dais != castle_.slabs().end() ? HeightOf(*dais)
                                         : FloorOf(castle_, storey);
  }

  void Lay(const castle::Slab& slab) {
    const float height = HeightOf(slab);
    if (slab.raised() > 0.0f) {
      Close(slab.in(), 0);
    }
    Floor floor = Flat(slab.storey(), slab.in(), height);
    floor.hole = slab.hole();
    plan_.walk.floors.push_back(floor);
    if (slab.hole()) {
      // Rails around the hole, on the remaining floor.
      castle::Rect around = slab.in();
      around.set_x0(around.x0() - kRail);
      around.set_z0(around.z0() - kRail);
      around.set_x1(around.x1() + kRail);
      around.set_z1(around.z1() + kRail);
      AddRails(around, height, slab.rails());
      return;
    }
    AddRails(slab.in(), height, slab.rails());
  }

  void Lay(const castle::Steps& steps) {
    const castle::Rect& in = steps.in();
    const float low = FloorOf(castle_, steps.storey() - 1);
    const float high = FloorOf(castle_, steps.storey());
    Close(in, steps.storey() - 1);
    Floor floor = Flat(steps.storey(), in, low);
    const bool swap = steps.up() == castle::NORTH || steps.up() == castle::WEST;
    floor.low = swap ? high : low;
    floor.high = swap ? low : high;
    const bool along_x =
        steps.up() == castle::EAST || steps.up() == castle::WEST;
    floor.rise = along_x ? Floor::Rise::kEast : Floor::Rise::kSouth;
    plan_.walk.floors.push_back(floor);
    // Rails as high as the flight, which block on both storeys.
    for (const float side : {-1.0f, 1.0f}) {
      Obstacle rail{.x = Middle(X(in.x0()), X(in.x1())),
                    .z = Middle(Z(in.z0()), Z(in.z1())),
                    .half_x = (in.x1() - in.x0()) / 2.0f,
                    .half_z = (in.z1() - in.z0()) / 2.0f,
                    .low = low,
                    .high = high + kRailTall,
                    .open = true};
      if (along_x) {
        rail.z += side * (rail.half_z - kRail / 2.0f);
        rail.half_z = kRail / 2.0f;
      } else {
        rail.x += side * (rail.half_x - kRail / 2.0f);
        rail.half_x = kRail / 2.0f;
      }
      plan_.walk.solids.push_back(rail);
    }
  }

  Floor Round(const castle::Tower& tower, int storey, float inner, float outer,
              float from, float sweep, float low, float high) const {
    return {.storey = storey,
            .round = true,
            .middle_x = X(tower.x()),
            .middle_z = Z(tower.z()),
            .inner = inner,
            .outer = outer,
            .from = from,
            .sweep = sweep,
            .low = low,
            .high = high,
            .rise = low == high ? Floor::Rise::kNone : Floor::Rise::kTurn};
  }

  void RaiseTower(int index) {
    const castle::Tower& tower = castle_.towers(index);
    const float outer = tower.radius();
    const float inner = outer - tower.wall();
    const float eaves = TopOf(castle_, tower);
    const int lowest = tower.lowest();
    const int top = lowest + tower.floors() - 1;
    plan_.rings.push_back({.tower = index,
                           .x = X(tower.x()),
                           .z = Z(tower.z()),
                           .inner = inner,
                           .outer = outer,
                           .low = FloorOf(castle_, lowest) - 2.0f * kFooting,
                           .high = eaves});
    std::vector<Floor>& floors = plan_.walk.floors;
    const float stair = tower.stair();
    const float level = tower.level() / 360.0f;
    float from = TurnAt(tower.landing()) - level / 2.0f;
    from -= std::floor(from);
    float climbs = from + level;
    climbs -= std::floor(climbs);
    const float rest = 1.0f - level;
    for (int storey = lowest; storey <= top; ++storey) {
      const float height = FloorOf(castle_, storey);
      if (storey != 0) {
        // Cut the tower out of the floors of a surrounding wing.
        Floor hole = Round(tower, storey, 0.0f, inner, 0.0f, 1.0f, 0.0f, 0.0f);
        hole.hole = true;
        floors.push_back(hole);
        if (stair <= 0.0f || storey > tower.to() || storey < tower.from()) {
          floors.push_back(
              Round(tower, storey, 0.0f, outer, 0.0f, 1.0f, height, height));
          continue;
        }
      }
      if (stair <= 0.0f) {
        continue;
      }
      const bool top_floor = storey == tower.to();
      if (storey != 0) {
        floors.push_back(
            Round(tower, storey, stair, outer, from, level, height, height));
        if (tower.rooms() || top_floor) {
          floors.push_back(Round(tower, storey, 0.0f, stair + 0.1f, 0.0f, 1.0f,
                                 height, height));
        }
      }
      if (storey > tower.from()) {
        // The flight up to this storey. The one to the courts is on storey -1.
        const int own = storey == 0 ? -1 : storey;
        const int under = storey - 1;
        if (under == 0 || storey == 0) {
          Floor closed =
              Round(tower, 0, stair, inner, climbs, rest, 0.0f, 0.0f);
          closed.hole = true;
          floors.push_back(closed);
        }
        floors.push_back(Round(tower, own, stair, inner, climbs, rest,
                               FloorOf(castle_, under), height));
      }
    }
    if (stair > 0.0f) {
      // Wall between the stair and the rooms, or a rail around the open well.
      const float base = FloorOf(castle_, tower.from());
      const float head = FloorOf(castle_, tower.to());
      Obstacle drum{.round = true,
                    .x = X(tower.x()),
                    .z = Z(tower.z()),
                    .inner = std::max(stair - kDrum, 0.0f),
                    .outer = stair,
                    .low = base,
                    .high = head};
      if (tower.rooms()) {
        drum.from = climbs;
        drum.sweep = rest;
      } else {
        drum.inner = std::max(stair - kRail, 0.0f);
        drum.open = stair > 1.0f;
        // The floor of the courts continues below the rail.
        const bool courts = tower.from() <= 0 && tower.to() > 0;
        drum.low = courts ? plan_.ground + castle_.storey() * 0.4f : base;
        if (courts) {
          Obstacle foot = drum;
          foot.low = base;
          foot.high = drum.low;
          foot.from = climbs;
          foot.sweep = rest;
          plan_.walk.solids.push_back(foot);
        }
      }
      plan_.walk.solids.push_back(drum);
      // Rail around the stair's opening in the top floor.
      Obstacle rail = drum;
      rail.inner = stair - kRail;
      rail.low = head;
      rail.high = head + kRailTall;
      rail.from = climbs;
      rail.sweep = rest;
      rail.open = true;
      plan_.walk.solids.push_back(rail);
    }
    if (tower.top() == castle::Tower::BATTLEMENTS) {
      plan_.walk.solids.push_back({.round = true,
                                   .x = X(tower.x()),
                                   .z = Z(tower.z()),
                                   .inner = outer - kParapet,
                                   .outer = outer,
                                   .low = eaves,
                                   .high = eaves + kParapetTall});
      return;
    }
    plan_.walk.covers.push_back({.kind = Cover::Kind::kCone,
                                 .x = X(tower.x()),
                                 .z = Z(tower.z()),
                                 .half_x = outer + 0.6f,
                                 .half_z = outer + 0.6f,
                                 .eaves = eaves,
                                 .ridge = eaves + tower.roof()});
  }

  void Span(const castle::Bridge& bridge) {
    const float half = bridge.width() / 2.0f;
    const float x = X(bridge.x());
    Close({}, 0);
    Floor& under = plan_.walk.floors.back();
    under.spans = true;
    under.x0 = x - half;
    under.x1 = x + half;
    under.z0 = Z(bridge.z0());
    under.z1 = Z(bridge.z1());
    if (bridge.level() > 0.0f) {
      plan_.walk.floors.push_back({.storey = 1,
                                   .x0 = x - half,
                                   .z0 = Z(bridge.z0()),
                                   .x1 = x + half,
                                   .z1 = Z(bridge.z0() + bridge.level()),
                                   .low = plan_.ground,
                                   .high = plan_.ground});
    }
    plan_.walk.floors.push_back({.storey = 1,
                                 .x0 = x - half,
                                 .z0 = Z(bridge.z0() + bridge.level()),
                                 .x1 = x + half,
                                 .z1 = Z(bridge.z1()),
                                 .low = plan_.ground,
                                 .high = plan_.ground + bridge.height(),
                                 .rise = Floor::Rise::kSouth});
    for (const float side : {-1.0f, 1.0f}) {
      plan_.walk.solids.push_back(
          {.x = x + side * (half - kParapet / 2.0f),
           .z = Middle(Z(bridge.z0()), Z(bridge.z1())),
           .half_x = kParapet / 2.0f,
           .half_z = (bridge.z1() - bridge.z0()) / 2.0f,
           .low = plan_.ground + std::min(bridge.height(), 0.0f) - kFooting,
           .high =
               plan_.ground + std::max(bridge.height(), 0.0f) + kParapetTall,
           .open = true});
    }
    // Under the deck, in the way of swimmers.
    constexpr float kCutwater = 1.2f;
    constexpr float kDeck = 1.5f;
    const int arches = std::max(bridge.arches(), 1);
    const float length = bridge.z1() - bridge.z0();
    const float bay = BayOf(bridge);
    for (int k = 0; k <= arches; ++k) {
      const float along = kAbutment + bay * static_cast<float>(k);
      const float slope = std::max(along - bridge.level(), 0.0f) /
                          std::max(length - bridge.level(), 0.1f);
      plan_.walk.solids.push_back(
          {.x = x,
           .z = Z(bridge.z0()) + along,
           .half_x = half + kCutwater,
           .half_z = kPier,
           .low = castle_.crag().bed() - kFooting,
           .high = plan_.ground + bridge.height() * slope - kDeck,
           .whole = true});
    }
    plan_.walk.ways_in.push_back({x, Z(bridge.z1()) + 1.5f});
  }

  void Raise(const castle::Cloister& cloister) {
    const castle::Rect& in = cloister.in();
    const bool along_x =
        cloister.open() == castle::NORTH || cloister.open() == castle::SOUTH;
    const float x0 = X(in.x0());
    const float z0 = Z(in.z0());
    const float x1 = X(in.x1());
    const float z1 = Z(in.z1());
    const float length = along_x ? x1 - x0 : z1 - z0;
    const int bays =
        std::max(1, static_cast<int>(std::round(length / cloister.every())));
    for (int k = 0; k <= bays; ++k) {
      const float along =
          length * static_cast<float>(k) / static_cast<float>(bays);
      const float half = kPillar / 2.0f;
      const float x = along_x                           ? x0 + along
                      : cloister.open() == castle::EAST ? x1 - half
                                                        : x0 + half;
      const float z = !along_x                           ? z0 + along
                      : cloister.open() == castle::SOUTH ? z1 - half
                                                         : z0 + half;
      plan_.walk.solids.push_back({.x = x,
                                   .z = z,
                                   .half_x = half,
                                   .half_z = half,
                                   .low = plan_.ground - kFooting,
                                   .high = plan_.ground + cloister.height()});
    }
    const float roof = plan_.ground + cloister.height() + 0.7f;
    plan_.walk.covers.push_back({.kind = Cover::Kind::kFlat,
                                 .x = Middle(x0, x1),
                                 .z = Middle(z0, z1),
                                 .half_x = (x1 - x0) / 2.0f,
                                 .half_z = (z1 - z0) / 2.0f,
                                 .eaves = roof,
                                 .ridge = roof});
  }

  void Cut(const castle::Door& door) {
    const float x = X(door.x());
    const float z = Z(door.z());
    const float floor = FloorOf(castle_, door.storey());
    const float half = door.width() / 2.0f;
    CastleOpening opening{.kind = door.kind() == castle::Door::WOOD
                                      ? CastleOpening::Kind::kDoor
                                  : door.kind() == castle::Door::PORTCULLIS
                                      ? CastleOpening::Kind::kPortcullis
                                      : CastleOpening::Kind::kArch,
                          .width = door.width(),
                          .sill = floor,
                          .top = floor + door.height()};
    const float middle = door.along_x() ? x : z;
    const float off = door.along_x() ? z : x;
    float first = middle;
    float last = middle;
    const auto cut = [&](float near, float far) {
      if (far < middle - kBeside || near > middle + kBeside) {
        return false;
      }
      first = std::min(first, near);
      last = std::max(last, far);
      return true;
    };
    for (CastleWall& wall : plan_.walls) {
      const bool wall_along_x = wall.from.z == wall.to.z;
      if (wall_along_x == door.along_x() || wall.low > floor + 0.5f ||
          wall.high < floor + 0.5f) {
        continue;
      }
      const float start = wall_along_x ? wall.from.x : wall.from.z;
      const float end = wall_along_x ? wall.to.x : wall.to.z;
      const float line = wall_along_x ? wall.from.z : wall.from.x;
      if (off - half < std::min(start, end) ||
          off + half > std::max(start, end) ||
          !cut(line - wall.thickness / 2.0f, line + wall.thickness / 2.0f)) {
        continue;
      }
      opening.at = std::abs(off - start);
      wall.openings.push_back(opening);
    }
    for (CastleRing& ring : plan_.rings) {
      const float across = off - (door.along_x() ? ring.z : ring.x);
      const float along = middle - (door.along_x() ? ring.x : ring.z);
      if (std::abs(across) + half >= ring.inner || ring.low > floor + 0.5f ||
          ring.high < floor + 0.5f) {
        continue;
      }
      const float way = along < 0.0f ? -1.0f : 1.0f;
      const float middle_of = door.along_x() ? ring.x : ring.z;
      const float near = way * Chord(ring.inner, std::abs(across) + half);
      const float far =
          way * Chord(ring.outer, std::max(std::abs(across) - half, 0.0f));
      if (!cut(middle_of + std::min(near, far),
               middle_of + std::max(near, far))) {
        continue;
      }
      opening.at =
          door.along_x() ? TurnOf(along, across) : TurnOf(across, along);
      ring.openings.push_back(opening);
    }
    plan_.walk.doorways.push_back(
        {.x = door.along_x() ? Middle(first, last) : x,
         .z = door.along_x() ? z : Middle(first, last),
         .along_x = door.along_x(),
         .half = half,
         .reach = (last - first) / 2.0f + Storeys::kBody + 0.05f,
         .sill = floor,
         .top = floor + door.height(),
         .after = static_cast<int>(door.after())});
  }

  // Whether another part of the castle covers this position outside the wall.
  bool Covered(int own, float x, float z, float low, float high) const {
    for (int k = 0; k < castle_.wings_size(); ++k) {
      const castle::Wing& wing = castle_.wings(k);
      if (k != own && x > X(wing.in().x0()) && x < X(wing.in().x1()) &&
          z > Z(wing.in().z0()) && z < Z(wing.in().z1()) &&
          EavesOf(castle_, wing) + 0.5f * wing.rise() > low &&
          FloorOf(castle_, wing.lowest()) < high) {
        return true;
      }
    }
    for (const CastleRing& ring : plan_.rings) {
      const float dx = x - ring.x;
      const float dz = z - ring.z;
      const float reach = ring.outer + 0.3f;
      if (dx * dx + dz * dz < reach * reach && ring.high > low) {
        return true;
      }
    }
    for (const castle::Rampart& rampart : castle_.ramparts()) {
      const float half = rampart.thickness() / 2.0f;
      if (x > X(std::min(rampart.x0(), rampart.x1())) - half &&
          x < X(std::max(rampart.x0(), rampart.x1())) + half &&
          z > Z(std::min(rampart.z0(), rampart.z1())) - half &&
          z < Z(std::max(rampart.z0(), rampart.z1())) + half &&
          FloorOf(castle_, rampart.storey()) + kParapetTall > low) {
        return true;
      }
    }
    for (const castle::Cloister& cloister : castle_.cloisters()) {
      const castle::Rect& in = cloister.in();
      if (x > X(in.x0()) && x < X(in.x1()) && z > Z(in.z0()) &&
          z < Z(in.z1()) &&
          plan_.ground + cloister.height() + cloister.rise() > low) {
        return true;
      }
    }
    return false;
  }

  void Light(int index) {
    const castle::Wing& wing = castle_.wings(index);
    for (CastleWall& wall : plan_.walls) {
      if (wall.wing != index) {
        continue;
      }
      const float length = wall.length();
      const float ux = (wall.to.x - wall.from.x) / length;
      const float uz = (wall.to.z - wall.from.z) / length;
      const auto add = [&](CastleOpening opening) {
        // Outside is on the left of the wall.
        const float out = wall.thickness / 2.0f + 0.5f;
        for (const float side : {-0.45f, 0.45f}) {
          const float at = opening.at + side * opening.width;
          if (Covered(index, wall.from.x + ux * at + uz * out,
                      wall.from.z + uz * at - ux * out, opening.sill,
                      opening.top)) {
            return;
          }
        }
        for (const CastleOpening& other : wall.openings) {
          if (std::abs(other.at - opening.at) <
                  (other.width + opening.width) / 2.0f + 0.4f &&
              other.sill < opening.top + 0.4f &&
              other.top > opening.sill - 0.4f) {
            return;
          }
        }
        wall.openings.push_back(opening);
      };
      const bool gable = wing.rose() > 0.0f &&
                         (wing.roof() == castle::Wing::GABLE_EAST) == (ux == 0);
      if (gable) {
        const float middle = EavesOf(castle_, wing) - 0.1f * wing.rose();
        add({.kind = CastleOpening::Kind::kRose,
             .at = length / 2.0f,
             .width = wing.rose(),
             .sill = middle - wing.rose() / 2.0f,
             .top = middle + wing.rose() / 2.0f});
      }
      for (const castle::Windows& windows : wing.windows()) {
        const int count =
            static_cast<int>(std::floor((length - windows.width() - 1.0f) /
                                        windows.every())) +
            1;
        const int floors = wing.hall() > 0.0f ? 1 : wing.floors();
        for (int k = 0; k < floors; ++k) {
          const int storey = wing.lowest() + k;
          if (storey < 0 || (!windows.storeys().empty() &&
                             std::ranges::find(windows.storeys(), storey) ==
                                 windows.storeys().end())) {
            continue;
          }
          const float sill = FloorOf(castle_, storey) + windows.sill();
          for (int i = 0; i < count; ++i) {
            const float at =
                length / 2.0f +
                (static_cast<float>(i) - static_cast<float>(count - 1) / 2.0f) *
                    windows.every();
            add({.kind = windows.kind() == castle::Windows::LANCET
                             ? CastleOpening::Kind::kLancet
                         : windows.kind() == castle::Windows::SLIT
                             ? CastleOpening::Kind::kSlit
                             : CastleOpening::Kind::kCross,
                 .at = at,
                 .width = windows.width(),
                 .sill = sill,
                 .top = sill + windows.height()});
          }
        }
      }
    }
  }

  /// Slits that follow the stair around a tower, and windows on the top floor.
  void Light(CastleRing& ring) {
    const castle::Tower& tower = castle_.towers(ring.tower);
    const float around = 2.0f * std::numbers::pi_v<float> * ring.outer;
    const auto add = [&](CastleOpening opening) {
      opening.at -= std::floor(opening.at);
      const float angle = 2.0f * std::numbers::pi_v<float> * opening.at;
      const float out = ring.outer + 0.5f;
      if (Covered(-1, ring.x + out * std::cos(angle),
                  ring.z + out * std::sin(angle), opening.sill, opening.top)) {
        return;
      }
      for (const CastleOpening& other : ring.openings) {
        float apart = other.at - opening.at;
        apart = std::abs(apart - std::round(apart)) * around;
        if (apart < (other.width + opening.width) / 2.0f + 0.4f &&
            other.sill < opening.top + 0.4f &&
            other.top > opening.sill - 0.4f) {
          return;
        }
      }
      ring.openings.push_back(opening);
    };
    const int top = tower.lowest() + tower.floors() - 1;
    const int slits = tower.slits();
    for (int storey = std::max(tower.lowest(), 0); storey <= top; ++storey) {
      const float floor = FloorOf(castle_, storey);
      if (storey == top && tower.top() == castle::Tower::BATTLEMENTS) {
        break;
      }
      if (storey == top && tower.arches() > 0) {
        for (int k = 0; k < tower.arches(); ++k) {
          add({.kind = CastleOpening::Kind::kLancet,
               .at = static_cast<float>(k) / static_cast<float>(tower.arches()),
               .width = 1.4f,
               .sill = floor + 1.2f,
               .top = floor + 4.5f});
        }
        continue;
      }
      for (int k = 0; k < slits; ++k) {
        const float at = (static_cast<float>(k) +
                          0.31f * static_cast<float>(storey) + 0.17f) /
                         static_cast<float>(slits);
        const bool wide = (k + storey) % 2 == 0 && tower.radius() > 5.0f;
        add({.kind = wide ? CastleOpening::Kind::kLancet
                          : CastleOpening::Kind::kSlit,
             .at = at,
             .width = wide ? 1.1f : 0.55f,
             .sill = floor + 1.5f,
             .top = floor + (wide ? 4.0f : 3.4f)});
      }
    }
  }

  void Prop(const castle::Wing& wing) {
    if (wing.buttresses() <= 0.0f) {
      return;
    }
    const float x0 = X(wing.in().x0());
    const float z0 = Z(wing.in().z0());
    const float x1 = X(wing.in().x1());
    const float z1 = Z(wing.in().z1());
    const bool wide = x1 - x0 >= z1 - z0;
    std::vector<castle::Side> sides;
    for (const int side : wing.buttressed()) {
      sides.push_back(static_cast<castle::Side>(side));
    }
    if (sides.empty()) {
      sides = wide ? std::vector{castle::NORTH, castle::SOUTH}
                   : std::vector{castle::WEST, castle::EAST};
    }
    for (const castle::Side side : sides) {
      const bool along_x = side == castle::NORTH || side == castle::SOUTH;
      const float length = along_x ? x1 - x0 : z1 - z0;
      const int bays = static_cast<int>(
          std::floor((length - 2.0f * kCorner) / wing.buttresses()));
      for (int k = 0; k <= bays; ++k) {
        const float at =
            (along_x ? Middle(x0, x1) : Middle(z0, z1)) +
            (static_cast<float>(k) - static_cast<float>(bays) / 2.0f) *
                wing.buttresses();
        const Place way = WayOf(side);
        CastleButtress buttress{
            .x = along_x ? at : (side == castle::EAST ? x1 : x0),
            .z = along_x ? (side == castle::SOUTH ? z1 : z0) : at,
            .side = side,
            .width = 1.0f,
            .depth = 1.3f,
            .low = plan_.ground - 2.0f * kFooting,
            .high = EavesOf(castle_, wing) - 0.8f};
        const float over = buttress.depth + 0.6f;
        if (Covered(-1, buttress.x + way.x * over, buttress.z + way.z * over,
                    plan_.ground + 7.5f, buttress.high) ||
            Doored(buttress)) {
          continue;
        }
        if (wing.flying() > 0.0f) {
          buttress.flying = wing.flying();
        }
        plan_.buttresses.push_back(buttress);
      }
    }
  }

  bool Doored(const CastleButtress& buttress) const {
    return std::ranges::any_of(plan_.walk.doorways, [&](const Doorway& door) {
      return std::abs(door.x - buttress.x) < door.half + 1.8f &&
             std::abs(door.z - buttress.z) < door.half + 1.8f &&
             door.sill < plan_.ground + 1.0f;
    });
  }

  void Furnish(const castle::Fitting& fitting) {
    struct Size {
      float width;
      float depth;
      float height;
    };
    const auto usual = [](castle::Fitting::Kind kind) -> Size {
      switch (kind) {
        case castle::Fitting::TABLE:
          return {1.2f, 2.4f, 0.8f};
        case castle::Fitting::BENCH:
          return {0.4f, 2.4f, 0.45f};
        case castle::Fitting::SHELF:
          return {2.4f, 0.5f, 2.6f};
        case castle::Fitting::FOUNTAIN:
          return {7.0f, 7.0f, 3.6f};
        case castle::Fitting::STATUE:
          return {1.1f, 1.1f, 3.2f};
        case castle::Fitting::THRONE:
          return {1.1f, 0.9f, 2.1f};
        case castle::Fitting::BED:
          return {1.3f, 2.2f, 2.2f};
        case castle::Fitting::FIREPLACE:
          return {3.4f, 0.9f, 3.0f};
        case castle::Fitting::PILLAR:
          return {0.9f, 0.9f, 5.4f};
        case castle::Fitting::DESK:
          return {1.5f, 0.8f, 0.8f};
        case castle::Fitting::BARREL:
          return {0.8f, 0.8f, 1.0f};
        case castle::Fitting::GLOBE:
          return {1.0f, 1.0f, 1.5f};
        case castle::Fitting::CELL:
          return {3.0f, 0.15f, 3.0f};
        case castle::Fitting::CARPET:
          return {2.0f, 6.0f, 0.0f};
        case castle::Fitting::BANNER:
          return {1.2f, 0.1f, 3.4f};
        case castle::Fitting::CANDLES:
          return {1.8f, 1.8f, 0.8f};
        case castle::Fitting::LAWN:
          return {8.0f, 8.0f, 0.0f};
        case castle::Fitting::TREE:
          return {3.0f, 3.0f, 7.0f};
        case castle::Fitting::AUTOMATON:
          return {1.2f, 1.2f, 1.8f};
        case castle::Fitting::TOMB:
          return {1.3f, 2.5f, 1.1f};
        case castle::Fitting::NICHES:
          return {4.0f, 0.7f, 2.2f};
        case castle::Fitting::BONES:
          return {1.0f, 1.0f, 0.4f};
        case castle::Fitting::BRAZIER:
          return {kBrazierAcross, kBrazierAcross, kBrazierTall};
        default:
          return {0.3f, 0.3f, 0.6f};
      }
    };
    const Size size = usual(fitting.kind());
    int quarter = static_cast<int>(std::round(fitting.facing() / 90.0f)) % 4;
    quarter = quarter < 0 ? quarter + 4 : quarter;
    const int along = std::max(fitting.along(), 1);
    const int down = std::max(fitting.down(), 1);
    for (int j = 0; j < down; ++j) {
      for (int i = 0; i < along; ++i) {
        const float x =
            X(fitting.x()) + static_cast<float>(i) * fitting.every_x();
        const float z =
            Z(fitting.z()) + static_cast<float>(j) * fitting.every_z();
        plan_.fittings.push_back(
            {.kind = fitting.kind(),
             .x = x,
             .y = FloorUnder(fitting.storey(), x, z) + fitting.up(),
             .z = z,
             .storey = fitting.storey(),
             .facing = static_cast<castle::Side>(quarter),
             .width = fitting.width() > 0.0f ? fitting.width() : size.width,
             .depth = fitting.depth() > 0.0f ? fitting.depth() : size.depth,
             .height = fitting.height() > 0.0f ? fitting.height() : size.height,
             .name = fitting.name()});
      }
    }
  }

  /// Adds the collision of walls and fittings.
  void Block() {
    for (const CastleWall& wall : plan_.walls) {
      const bool along_x = wall.from.z == wall.to.z;
      const float half = wall.thickness / 2.0f;
      const float long_half = wall.length() / 2.0f;
      const bool low = wall.kind == CastleWall::Kind::kRail ||
                       wall.kind == CastleWall::Kind::kParapet;
      plan_.walk.solids.push_back({.x = Middle(wall.from.x, wall.to.x),
                                   .z = Middle(wall.from.z, wall.to.z),
                                   .half_x = along_x ? long_half : half,
                                   .half_z = along_x ? half : long_half,
                                   .low = wall.low,
                                   .high = wall.high,
                                   .open = low});
    }
    for (const CastleRing& ring : plan_.rings) {
      plan_.walk.solids.push_back({.round = true,
                                   .x = ring.x,
                                   .z = ring.z,
                                   .inner = ring.inner,
                                   .outer = ring.outer,
                                   .low = ring.low,
                                   .high = ring.high});
    }
    for (const CastleButtress& buttress : plan_.buttresses) {
      const Place way = WayOf(buttress.side);
      const bool flies = buttress.flying > 0.0f;
      const float out = flies ? buttress.flying : buttress.depth / 2.0f;
      const float deep = flies ? kPier : buttress.depth;
      const bool along_x = way.x != 0.0f;
      plan_.walk.solids.push_back(
          {.x = buttress.x + way.x * out,
           .z = buttress.z + way.z * out,
           .half_x = (along_x ? deep : buttress.width) / 2.0f,
           .half_z = (along_x ? buttress.width : deep) / 2.0f,
           .low = buttress.low,
           .high = flies ? plan_.ground + 9.0f : buttress.high,
           .open = true});
    }
    for (const CastleFitting& fitting : plan_.fittings) {
      const bool turned =
          fitting.facing == castle::EAST || fitting.facing == castle::WEST;
      Obstacle solid{.x = fitting.x,
                     .z = fitting.z,
                     .half_x = (turned ? fitting.depth : fitting.width) / 2.0f,
                     .half_z = (turned ? fitting.width : fitting.depth) / 2.0f,
                     .low = fitting.y,
                     .high = fitting.y + fitting.height,
                     .whole = true,
                     .open = true};
      switch (fitting.kind) {
        case castle::Fitting::FOUNTAIN:
        case castle::Fitting::PILLAR:
        case castle::Fitting::TREE:
        case castle::Fitting::GLOBE:
        case castle::Fitting::BARREL:
        case castle::Fitting::AUTOMATON:
        case castle::Fitting::BRAZIER:
          solid.round = true;
          solid.outer = fitting.width / 2.0f;
          break;
        case castle::Fitting::TORCH:
        case castle::Fitting::CANDLES:
        case castle::Fitting::LANTERN:
        case castle::Fitting::CARPET:
        case castle::Fitting::BANNER:
        case castle::Fitting::LAWN:
        case castle::Fitting::NICHES:
        case castle::Fitting::BONES:
          continue;
        case castle::Fitting::SHELF:
          solid.open = false;
          break;
        default:
          break;
      }
      plan_.walk.solids.push_back(solid);
    }
  }

  const Castle& castle_;
  CastlePlan plan_;
};

}  // namespace

float CastleWall::length() const {
  const float dx = to.x - from.x;
  const float dz = to.z - from.z;
  return std::sqrt(dx * dx + dz * dz);
}

float FloorOf(const Castle& castle, int storey) {
  return castle.crag().height() + static_cast<float>(storey) * castle.storey();
}

float EavesOf(const Castle& castle, const castle::Wing& wing) {
  return wing.hall() > 0.0f ? FloorOf(castle, wing.lowest()) + wing.hall()
                            : FloorOf(castle, wing.lowest() + wing.floors());
}

float TurnAt(float degrees) {
  const float turn = degrees / 360.0f + 0.75f;
  return turn - std::floor(turn);
}

Place WayOf(castle::Side side) {
  switch (side) {
    case castle::EAST:
      return {.x = 1.0f, .z = 0.0f};
    case castle::SOUTH:
      return {.x = 0.0f, .z = 1.0f};
    case castle::WEST:
      return {.x = -1.0f, .z = 0.0f};
    default:
      return {.x = 0.0f, .z = -1.0f};
  }
}

CastlePlan PlanOf(const Castle& castle) { return Builder(castle).Build(); }

Crag CragOf(const Castle& castle) {
  const castle::Crag& crag = castle.crag();
  return {.x = castle.x(),
          .z = castle.z(),
          .half_x = crag.half_x(),
          .half_z = crag.half_z(),
          .corner = crag.corner(),
          .top = crag.height(),
          .ragged = crag.ragged(),
          .cliff = crag.cliff(),
          .lake = crag.lake(),
          .bed = crag.bed(),
          .shore = crag.shore()};
}

float BayOf(const castle::Bridge& bridge) {
  return (bridge.z1() - bridge.z0() - 2.0f * kAbutment) /
         static_cast<float>(std::max(bridge.arches(), 1));
}

std::vector<Pad> PadsOf(const Castle& castle) {
  if (!castle.has_bridge()) {
    return {};
  }
  const castle::Bridge& bridge = castle.bridge();
  return {{.x = castle.x() + bridge.x(),
           .z = castle.z() + bridge.z1() + 0.6f * bridge.pad(),
           .radius = bridge.pad(),
           .height = castle.crag().height() + bridge.height(),
           .fade = 1.6f * bridge.pad(),
           .open = bridge.open()}};
}

absl::Status CheckCastle(const Castle& castle, std::string_view land) {
  const auto wrong = [land](const auto&... parts) {
    return absl::InvalidArgumentError(
        absl::StrCat(land, "'s castle has ", parts...));
  };
  if (castle.storey() < 3.0f) {
    return wrong("storeys of ", castle.storey(),
                 " m, which leaves no room to walk under a floor");
  }
  const castle::Crag& crag = castle.crag();
  if (crag.height() <= 0.0f || crag.half_x() <= 0.0f || crag.half_z() <= 0.0f ||
      crag.cliff() <= 0.0f || crag.shore() <= 0.0f) {
    return wrong("a crag without a height, a size, a cliff or a shore");
  }
  if (crag.corner() > std::min(crag.half_x(), crag.half_z())) {
    return wrong("a crag whose corners are rounder than it's wide");
  }
  const auto fits = [](int storey) {
    return storey >= Storeys::kLowest &&
           storey < Storeys::kLowest + Storeys::kMost;
  };
  for (const castle::Wing& wing : castle.wings()) {
    const castle::Rect& in = wing.in();
    if (wing.wall() <= 0.0f || in.x1() - in.x0() <= 2.0f * wing.wall() ||
        in.z1() - in.z0() <= 2.0f * wing.wall()) {
      return wrong("a wing, ", wing.name(), ", with no room between the walls");
    }
    if (wing.hall() <= 0.0f && wing.floors() <= 0) {
      return wrong("a wing, ", wing.name(), ", without floors or a hall");
    }
    if (!fits(wing.lowest()) || !fits(wing.lowest() + wing.floors())) {
      return wrong("a wing, ", wing.name(), ", with a storey outside -1 to ",
                   Storeys::kLowest + Storeys::kMost - 1);
    }
    for (const castle::Windows& windows : wing.windows()) {
      if (windows.every() <= windows.width() || windows.width() <= 0.0f ||
          windows.height() <= 0.0f) {
        return wrong("windows in ", wing.name(),
                     " without a size, or closer than they're wide");
      }
    }
  }
  for (const castle::Tower& tower : castle.towers()) {
    if (tower.wall() <= 0.0f || tower.radius() <= tower.wall() ||
        tower.floors() <= 0) {
      return wrong("a tower, ", tower.name(),
                   ", without a wall, floors or room in it");
    }
    if (!fits(tower.lowest()) || !fits(tower.lowest() + tower.floors() - 1)) {
      return wrong("a tower, ", tower.name(), ", with a storey outside -1 to ",
                   Storeys::kLowest + Storeys::kMost - 1);
    }
    if (tower.stair() > 0.0f) {
      if (tower.stair() + 2.0f * Storeys::kBody + 0.4f >
          tower.radius() - tower.wall()) {
        return wrong("a stair in ", tower.name(),
                     " that's too narrow to walk on");
      }
      if (tower.level() < 30.0f || tower.level() > 270.0f) {
        return wrong("a stair in ", tower.name(), " whose landings go round ",
                     tower.level(), " degrees, outside 30 to 270");
      }
      if (tower.from() < tower.lowest() || tower.to() <= tower.from() ||
          tower.to() >= tower.lowest() + tower.floors()) {
        return wrong("a stair in ", tower.name(),
                     " that starts or ends on a storey it doesn't have");
      }
    }
  }
  const CastlePlan plan = PlanOf(castle);
  for (int k = 0; k < castle.doors_size(); ++k) {
    const castle::Door& door = castle.doors(k);
    if (door.width() < 1.4f || door.height() < Storeys::kHead + 0.2f) {
      return wrong("a door at ", door.x(), ", ", door.z(),
                   " that's under 1.4 m wide or too low to walk through");
    }
    if (plan.walk.doorways[k].reach <= Storeys::kBody + 0.06f) {
      return wrong("a door at ", door.x(), ", ", door.z(), " on storey ",
                   door.storey(), ", which has no wall there to go through");
    }
  }
  return absl::OkStatus();
}

}  // namespace nanommo
