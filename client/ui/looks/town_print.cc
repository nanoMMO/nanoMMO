#include "client/ui/looks/town_print.h"

#include <google/protobuf/repeated_ptr_field.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

#include <imgui.h>
#include <raylib.h>

#include "client/render/steps.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/woodblock.h"
#include "common/content/buildings.h"
#include "common/content/crossing.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo::looks {

namespace {

constexpr float kTau = 2.0f * std::numbers::pi_v<float>;
constexpr float kLine = 0.6f;

// Catmull-Rom spline through the places.
Path Smooth(const Woodblock& block,
            const google::protobuf::RepeatedPtrField<world::Place>& route) {
  constexpr int kBends = 6;
  Path path;
  const int last = route.size() - 1;
  for (int i = 0; i < last; ++i) {
    const world::Place& before = route[std::max(i - 1, 0)];
    const world::Place& from = route[i];
    const world::Place& to = route[i + 1];
    const world::Place& after = route[std::min(i + 2, last)];
    const auto along = [](float a, float b, float c, float d, float t) {
      return 0.5f * (2.0f * b + (c - a) * t +
                     (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t +
                     (3.0f * b - a - 3.0f * c + d) * t * t * t);
    };
    for (int k = 0; k < kBends + (i + 1 == last ? 1 : 0); ++k) {
      const float t = static_cast<float>(k) / kBends;
      path.push_back(
          block.At(along(before.x(), from.x(), to.x(), after.x(), t),
                   along(before.z(), from.z(), to.z(), after.z(), t)));
    }
  }
  return path;
}

void Outline(Woodblock& block, const Path& path, ImU32 fill) {
  Fill(block.list(), Clockwise(path), fill);
  Stroke(block.list(), path, Even(block.Wide(kLine)), kInk, true);
}

// Outlines first, to merge streets and squares into one shape.
void CutStreets(Woodblock& block, const world::Paving& paving) {
  constexpr float kEdge = 0.35f;
  for (const bool edge : {true, false}) {
    const float out = edge ? kEdge : 0.0f;
    const ImU32 color = edge ? kInk : kSheet;
    for (const world::Square& square : paving.squares()) {
      Fill(block.list(),
           Round(block.At(square.x(), square.z()),
                 block.Wide(square.across() / 2.0f + out)),
           color);
    }
    for (const world::Lane& lane : paving.lanes()) {
      Stroke(block.list(), Smooth(block, lane.route()),
             Even(block.Wide(lane.width() + 2.0f * out)), color);
    }
  }
}

void CutWall(Woodblock& block, const Terrain& land, bool stone) {
  const auto place = [&](float turn) {
    const float out = land.TownEdge(std::cos(turn), std::sin(turn));
    return Place{.x = out * std::cos(turn), .z = out * std::sin(turn)};
  };
  const auto pieces =
      static_cast<int>(kTau * land.town() / (stone ? 1.8f : 1.5f));
  for (int i = 0; i < pieces; ++i) {
    const float each = kTau / static_cast<float>(pieces);
    const float turn = each * static_cast<float>(i);
    const Place here = place(turn);
    if (!land.InTheWall(here.x, here.z)) {
      continue;
    }
    const ImVec2 at = block.At(here.x, here.z);
    if (stone) {
      const Place next = place(turn + each);
      const ImVec2 to = block.At(next.x, next.z);
      Stroke(block.list(), Between(at, to, 2), Even(block.Wide(1.5f)), kInk);
      if (i % 2 == 0) {
        Stroke(block.list(),
               Between(
                   {at.x + (to.x - at.x) * 0.25f, at.y + (to.y - at.y) * 0.25f},
                   {at.x + (to.x - at.x) * 0.95f, at.y + (to.y - at.y) * 0.95f},
                   2),
               Even(block.Wide(0.55f)), kSheet);
      }
      continue;
    }
    Stroke(
        block.list(),
        Between({at.x, at.y + block.Wide(1.0f)},
                {at.x, at.y - block.Wide(1.7f)}, 3),
        [&](float s) {
          return block.Wide(0.57f) * (s < 0.6f ? 1.0f : 1.2f - s);
        },
        kInk);
  }
}

struct Walls {
  float half = 0.0f;
  float tall = 0.0f;
  float roof = 0.0f;
  float eaves = 0.9f;
};

// Centered on the footprint. Returns z of the bottom of the wall.
float CutWalls(Woodblock& block, float x, float z, const Walls& walls,
               ImU32 roof, bool side) {
  const float foot = z + walls.tall * 0.6f;
  const float head = foot - walls.tall;
  const float out = walls.half + walls.eaves;
  const Path top =
      side
          ? Path{block.At(x - out + 0.8f, head - walls.roof),
                 block.At(x + out - 0.8f, head - walls.roof),
                 block.At(x + out, head + 0.2f), block.At(x - out, head + 0.2f)}
          : Path{block.At(x, head - walls.roof), block.At(x + out, head + 0.2f),
                 block.At(x - out, head + 0.2f)};
  Stroke(block.list(), top, Even(block.Wide(1.2f)), kSheet, true);
  Outline(block,
          Rect(block.At(x - walls.half, head), block.At(x + walls.half, foot)),
          kSheet);
  Outline(block, top, roof);
  return foot;
}

void CutDoor(Woodblock& block, float x, float foot, float half, float tall) {
  Fill(block.list(),
       Rect(block.At(x - half, foot - tall), block.At(x + half, foot)), kInk);
}

void CutBuilding(Woodblock& block, const world::Building& building) {
  const world::Building full = Filled(building);
  const float x = full.x();
  const float z = full.z();
  switch (full.kind_case()) {
    case world::Building::kHouse: {
      const float half = std::clamp(full.house().width() / 2.0f, 2.2f, 3.6f);
      const bool side = std::abs(std::sin(full.facing() * DEG2RAD)) > 0.6f;
      const float foot = CutWalls(
          block, x, z, {.half = half, .tall = 2.3f, .roof = side ? 2.3f : 3.0f},
          kRed, side);
      CutDoor(block, side ? x + half * 0.4f : x, foot,
              full.house().passage() > 0.0f ? 1.1f : 0.45f, 1.4f);
      return;
    }
    case world::Building::kClockTower: {
      const float half = full.clock_tower().width() / 2.0f * 0.8f;
      const float foot =
          CutWalls(block, x, z,
                   {.half = half, .tall = 7.5f, .roof = 6.0f, .eaves = 0.7f},
                   kInk, false);
      const ImVec2 face = block.At(x, foot - 5.6f);
      Fill(block.list(), Round(face, block.Wide(1.35f), 16), kInk);
      Fill(block.list(), Round(face, block.Wide(0.9f), 16), kOchre);
      Stroke(block.list(),
             {{face.x, face.y - block.Wide(0.8f)},
              face,
              {face.x + block.Wide(0.55f), face.y}},
             Even(block.Wide(0.3f)), kInk);
      CutDoor(block, x, foot, 0.8f, 1.9f);
      return;
    }
    case world::Building::kTower:
      CutWalls(block, x, z,
               {.half = std::max(full.tower().radius(), 1.6f),
                .tall = 5.0f,
                .roof = 3.6f},
               kInk, false);
      return;
    case world::Building::kWindmill: {
      const float foot =
          CutWalls(block, x, z,
                   {.half = std::max(full.windmill().radius(), 1.6f) * 0.8f,
                    .tall = 4.6f,
                    .roof = 2.0f},
                   kInk, false);
      const ImVec2 hub = block.At(x, foot - 4.6f);
      for (const float turn : {0.4f, 1.97f}) {
        const float reach = block.Wide(4.0f);
        const ImVec2 way{std::cos(turn) * reach, std::sin(turn) * reach};
        for (const auto& [wide, color] :
             {std::pair{1.5f, kSheet}, std::pair{0.7f, kInk}}) {
          Stroke(block.list(),
                 Between({hub.x - way.x, hub.y - way.y},
                         {hub.x + way.x, hub.y + way.y}, 2),
                 Even(block.Wide(wide)), color);
        }
      }
      return;
    }
    case world::Building::kStall: {
      const ImVec2 low = block.At(x - 1.6f, z - 0.9f);
      const ImVec2 high = block.At(x + 1.6f, z + 0.9f);
      Outline(block, Rect(low, high), kSheet);
      for (const float share : {0.25f, 0.75f}) {
        const float at = low.x + (high.x - low.x) * share;
        Stroke(block.list(), Between({at, low.y}, {at, high.y}, 2),
               Even(block.Wide(0.7f)), kRed);
      }
      return;
    }
    case world::Building::kWell: {
      const Path ring = Round(block.At(x, z), block.Wide(1.0f), 12);
      Outline(block, ring, kSheet);
      return;
    }
    case world::Building::kFountain: {
      const float radius = full.fountain().radius();
      Outline(block, Round(block.At(x, z), block.Wide(radius), 20), kSheet);
      Stroke(block.list(),
             Round(block.At(x, z), block.Wide(0.62f * radius), 16),
             Even(block.Wide(0.35f)), kInk, true);
      Fill(block.list(), Round(block.At(x, z), block.Wide(0.26f * radius), 10),
           kInk);
      return;
    }
    case world::Building::kTree:
      CutTree(block, block.At(x, z), block.Wide(2.6f));
      return;
    case world::Building::kAutomaton:
    case world::Building::kGatehouse:
    case world::Building::kFlag:
    case world::Building::kLamp:
    case world::Building::kProp:
    case world::Building::KIND_NOT_SET:
      return;
  }
}

}  // namespace

void CutTree(Woodblock& block, ImVec2 at, float half) {
  const float r = half;
  const float lean = (Chance(static_cast<uint32_t>(at.x)) - 0.5f) * 0.4f * r;
  const auto crown = [&](float grown) {
    return Clockwise({{at.x + lean, at.y - 2.0f * r - 1.6f * grown},
                      {at.x + r + grown, at.y - 0.3f * r + 0.4f * grown},
                      {at.x + 0.3f * r, at.y + grown},
                      {at.x - r - grown, at.y - 0.2f * r + 0.4f * grown}});
  };
  Fill(block.list(), crown(block.Wide(0.4f)), kSheet);
  Fill(block.list(), crown(0.0f), kInk);
  Stroke(block.list(),
         Between({at.x - 0.6f * r, at.y - 0.5f * r},
                 {at.x + lean * 0.6f, at.y - 1.3f * r}, 3),
         Swelling(block.Wide(0.54f)), kSheet);
  Stroke(block.list(), Between(at, {at.x, at.y + 0.6f * r}, 2),
         Even(block.Wide(0.54f)), kInk);
}

void CutRoads(Woodblock& block, const world::Land& entry) {
  constexpr float kDash = 3.0f;
  for (const world::Road& road : entry.roads()) {
    if (road.through_size() < 2) {
      continue;
    }
    const Path way =
        Resampled(Smooth(block, road.through()), false, block.Wide(kDash));
    for (std::size_t i = 0; i + 1 < way.size(); i += 2) {
      Stroke(block.list(), Between(way[i], way[i + 1], 3),
             Even(block.Wide(0.65f)), kInk);
    }
  }
}

void CutBridges(Woodblock& block, const Terrain& land) {
  // Wider than the bridge, to be legible on the minimap.
  constexpr float kHalf = 1.9f;
  constexpr float kPlank = 1.5f;
  for (const Bridge& bridge : land.bridges()) {
    const auto at = [&](float along, float across) {
      const auto [x, z] = bridge.At(along, across);
      return block.At(x, z);
    };
    const float length = bridge.length();
    Fill(block.list(),
         Clockwise({at(0.0f, -kHalf), at(length, -kHalf), at(length, kHalf),
                    at(0.0f, kHalf)}),
         kSheet);
    for (const float along : Steps(0.5f * kPlank, length, kPlank)) {
      Stroke(block.list(), {at(along, -kHalf), at(along, kHalf)},
             Even(block.Wide(0.4f)), kInk);
    }
    for (const float side : {-1.0f, 1.0f}) {
      Stroke(block.list(),
             {at(-0.8f, side * (kHalf + 0.7f)), at(0.6f, side * kHalf),
              at(length - 0.6f, side * kHalf),
              at(length + 0.8f, side * (kHalf + 0.7f))},
             Even(block.Wide(0.75f)), kInk);
    }
  }
}

void CutTown(Woodblock& block, const Terrain& land, const world::Land& entry) {
  const world::Town& town = entry.town();
  CutStreets(block, town.paving());
  if (land.town() > 0.0f) {
    CutWall(block, land, town.has_stone_wall());
  }
  std::vector<world::Building> buildings(town.buildings().begin(),
                                         town.buildings().end());
  std::ranges::sort(buildings, {}, [](const world::Building& building) {
    return building.z();
  });
  for (const world::Building& building : buildings) {
    CutBuilding(block, building);
  }
}

void CutCrossing(Woodblock& block, const world::Land& entry) {
  if (!entry.has_crossing()) {
    return;
  }
  const world::Crossing& crossing = entry.crossing();
  const ImVec2 middle = block.At(crossing.x(), crossing.z());
  const float half = crossing.across() / 2.0f;
  Outline(block, Round(middle, block.Wide(half + kCrossingSteps)), kSheet);
  Stroke(block.list(), Round(middle, block.Wide(half)), Even(block.Wide(0.35f)),
         kInk, true);
  for (const world::Gate& gate : entry.gates()) {
    if (AtCrossing(crossing, gate)) {
      Stroke(block.list(), Between(middle, block.At(gate.x(), gate.z()), 2),
             Even(block.Wide(0.9f)), kInk);
    }
  }
  Outline(block, Round(middle, block.Wide(1.9f), 16), kOchre);
  for (const Taper& taper : TapersOf(entry)) {
    Fill(block.list(), Round(block.At(taper.x, taper.z), block.Wide(0.8f), 10),
         kInk);
  }
}

}  // namespace nanommo::looks
