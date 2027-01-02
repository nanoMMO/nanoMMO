#include "client/scenery/chunks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/parting.h"
#include "client/render/triangles.h"
#include "client/scenery/bark.h"
#include "client/scenery/buildings.h"
#include "client/scenery/campfires.h"
#include "client/scenery/canyon_fires.h"
#include "client/scenery/canyons.h"
#include "client/scenery/castle/courts.h"
#include "client/scenery/castle/ivy.h"
#include "client/scenery/daises.h"
#include "client/scenery/firs.h"
#include "client/scenery/footbridge.h"
#include "client/scenery/furrows.h"
#include "client/scenery/ground.h"
#include "client/scenery/landmarks.h"
#include "client/scenery/palisade.h"
#include "client/scenery/paving.h"
#include "client/scenery/plants.h"
#include "client/scenery/roads.h"
#include "client/scenery/rocks.h"
#include "client/scenery/roots.h"
#include "client/scenery/stone_wall.h"
#include "client/scenery/terminals.h"
#include "client/scenery/trees.h"
#include "client/scenery/waymarks.h"
#include "common/content/scatter.h"
#include "common/content/trees.h"
#include "common/terrain/lands.h"
#include "common/terrain/noise.h"
#include "common/terrain/tiles.h"

namespace nanommo {

namespace {

// Meters aside for each meter under the hook, in a wind of 3.4 m/s.
// sway.glsl scales them by the wind.
constexpr float kSignSwing = 0.18f;
constexpr float kLampSwing = 0.2f;

// With how far the wind swings each of their corners across `along`.
template <typename Far>
void AddSwaying(Triangles& triangles, const std::vector<Face>& faces,
                Vector3 along, const Far& far) {
  const Vector2 across = Vector2Normalize({-along.z, along.x});
  const int from = 3 * triangles.size();
  AddFaces(triangles, faces, MatrixIdentity(), WHITE);
  triangles.Prepare();
  for (int corner = from; corner < 3 * triangles.size(); ++corner) {
    const Vector3 at = triangles.Corners(corner / 3).at(corner % 3);
    triangles.Sway(corner, Vector2Scale(across, far(at)));
  }
}

// Like a pendulum, by `swing` meters for each meter under the hook.
void Hang(Triangles& triangles, const Hung& hung,
          const std::vector<Face>& faces, float swing) {
  AddSwaying(triangles, faces, hung.along, [&](Vector3 at) {
    return swing * std::max(0.0f, hung.at.y - at.y);
  });
}

void HangLine(Triangles& triangles, const HungLine& line) {
  const Vector3 way = Vector3Subtract(line.to, line.from);
  const float length = Vector3DotProduct(way, way);
  AddSwaying(triangles, line.faces, way, [&](Vector3 at) {
    const float share = std::clamp(
        Vector3DotProduct(Vector3Subtract(at, line.from), way) / length, 0.0f,
        1.0f);
    return line.slack * std::sin(PI * share);
  });
}

// From `first` on, in runs short enough for few of them to reach where they'd
// have to give way.
void Stand(const Triangles& triangles, int first,
           std::vector<Chunk::Stand>& stands, Chunk::Stand as) {
  constexpr int kRun = 48;
  while (first < triangles.size()) {
    as.first = first;
    as.count = std::min(kRun, triangles.size() - first);
    as.box = triangles.Box(first, as.count);
    stands.push_back(as);
    first += as.count;
  }
}

void Stand(const Triangles& triangles, int first,
           std::vector<Chunk::Stand>& stands, Parting::Of what,
           int trunk = -1) {
  Stand(triangles, first, stands, {.what = what, .trunk = trunk});
}

// One kind of a building's faces, each run in one of the parts that it can be
// cut in.
void Stand(Triangles& triangles, std::vector<Chunk::Stand>& stands,
           const Raised& piece, const std::vector<Face>& faces,
           std::size_t BuiltParts::Cut::*from) {
  const std::vector<BuiltParts::Cut>& cuts = piece.parts.cuts;
  std::vector<Face> part;
  const auto add = [&](std::size_t first, std::size_t end, HousePart own) {
    part.assign(faces.begin() + static_cast<std::ptrdiff_t>(first),
                faces.begin() + static_cast<std::ptrdiff_t>(end));
    const int before = triangles.size();
    AddFaces(triangles, part, MatrixIdentity(), WHITE);
    if (piece.gives) {
      Stand(triangles, before, stands,
            {.what = *piece.gives, .room = piece.room, .part = own});
    }
  };
  if (cuts.empty()) {
    add(0, faces.size(), HousePart::kShell);
    return;
  }
  for (std::size_t k = 0; k < cuts.size(); ++k) {
    add(cuts[k].*from, k + 1 < cuts.size() ? cuts[k + 1].*from : faces.size(),
        cuts[k].part);
  }
}

Chunk::Sketch SketchOf(const std::vector<Face>& tree, Vector3 foot, float girth,
                       Color tint) {
  constexpr unsigned char kLeafy = 252;
  Chunk::Sketch sketch{.faces = {}, .foot = foot, .girth = girth};
  bool barked = false;
  for (Face face : tree) {
    face.color = ColorTint(face.color, tint);
    if (face.color.a == kLeafy) {
      sketch.faces.push_back(face);
    } else if (!barked) {
      sketch.bark = face.color;
      barked = true;
    }
  }
  if (sketch.faces.empty()) {
    sketch = {.faces = tree, .foot = foot, .shades = false};
    for (Face& face : sketch.faces) {
      face.color = ColorTint(face.color, tint);
    }
  }
  return sketch;
}

void Stand(Triangles& triangles, std::vector<Chunk::Stand>& stands,
           const std::vector<Face>& faces, const Matrix& transform, Color tint,
           Parting::Of what, int trunk = -1) {
  const int first = triangles.size();
  AddFaces(triangles, faces, transform, tint);
  Stand(triangles, first, stands, what, trunk);
}

Trunk TrunkOf(const std::vector<Face>& bark, Vector3 foot, float girth) {
  // The stem leans, and the boughs reach further out.
  const float room = 2.5f * girth;
  float top = foot.y;
  for (const Face& face : bark) {
    for (const Vector3& at : {face.a, face.b, face.c}) {
      if (std::hypot(at.x - foot.x, at.z - foot.z) < room) {
        top = std::max(top, at.y);
      }
    }
  }
  return {.foot = foot, .radius = girth, .height = top - foot.y};
}

void AddLeaves(Triangles& triangles, std::vector<Chunk::Stand>& stands,
               const std::vector<Leaf>& leaves) {
  // Far enough for the corners of a leaf to share a normal.
  constexpr float kFar = 20.0f;
  const int first = triangles.size();
  for (const auto& [face, normal, sway] : leaves) {
    triangles.Add(face.a, face.b, face.c, face.color,
                  {.middle = Vector3Subtract(face.a, normal * kFar),
                   .color = face.color});
  }
  triangles.Prepare();
  int corner = 3 * first;
  for (const Leaf& leaf : leaves) {
    const Vector2 along = Vector2Normalize({-leaf.normal.z, leaf.normal.x});
    for (const float most : leaf.sway) {
      triangles.Sway(corner++, Vector2Scale(along, most));
    }
  }
  Stand(triangles, first, stands, Parting::Of::kBuilt);
}

// What stands on a square before it's a Chunk.
struct Square {
  Triangles land;
  Triangles marks;
  Triangles trim;
  std::vector<Chunk::Stand> stands;
  std::vector<Chunk::Stand> rocks;
  std::vector<Chunk::Stand> trims;
  std::vector<Chunk::Sketch> sketches;
  std::vector<Chunk::WallFace> wall;
  int bark = 0;
  bool built = false;
};

// Sorts the land and what stands on it into squares, in the order that their
// meshes have it.
//
//   AddTrees(), AddTownBark()        bark, up to Square::bark
//   AddGrounds()                     the ground
//   AddCrowns(), AddRocks(), ...     what stands on it
//     |
//     v
//   Load()                           one Chunk per square, with the patches
class ChunkBuilder {
 public:
  ChunkBuilder(const Terrain& terrain, const Look& look,
               const Borderland& borderland, const GroundPaint& paint,
               const world::Land& own, std::vector<Raised> town, bool sketched)
      : terrain_(terrain),
        look_(look),
        borderland_(borderland),
        own_(own),
        town_(std::move(town)),
        sketched_(sketched),
        across_((terrain.cells() + kChunkCells - 1) / kChunkCells),
        squares_(static_cast<std::size_t>(across_) * across_),
        paved_(own),
        soil_(terrain, paint, paved_, EarthOf(look)),
        campfires_(CampfireSpots(terrain, own.town())) {}

  void AddTrees() {
    crowns_.reserve(terrain_.trees().size());
    for (const Tree& planted : terrain_.trees()) {
      AddTree(planted);
    }
  }

  // Of the trees in the town, whose other faces AddTown() adds.
  void AddTownBark() {
    for (Raised& piece : town_) {
      const std::vector<Face> bark = TakeBark(piece.parts.solid);
      if (bark.empty()) {
        continue;
      }
      Square& square = At(piece.at);
      Stand(square.land, square.stands, bark, MatrixIdentity(), WHITE,
            Parting::Of::kLeaves, static_cast<int>(trunks_.size()));
      trunks_.push_back(TrunkOf(bark, piece.at, piece.parts.girth));
      leafage_.push_back(piece.parts.leafage);
    }
    for (Square& square : squares_) {
      square.bark = square.land.size();
    }
  }

  void AddGrounds() {
    std::optional<Courts> courts;
    if (own_.has_castle()) {
      courts.emplace(own_.castle());
    }
    for (int j = 0; j < across_; ++j) {
      for (int i = 0; i < across_; ++i) {
        AddGround(squares_[j * across_ + i].land, terrain_, soil_, paved_,
                  i * kChunkCells, j * kChunkCells, kChunkCells,
                  courts ? &*courts : nullptr);
      }
    }
  }

  void AddCrowns() {
    for (Crown& crown : crowns_) {
      Square& square = squares_[crown.square];
      Stand(square.land, square.stands, crown.leaves, MatrixIdentity(),
            crown.tint, Parting::Of::kLeaves);
      crown.leaves = {};
    }
  }

  void AddRocks() {
    const std::vector<Rock> stones = CampfireStones(campfires_);
    const Stones colours = StonesOf(own_.stones());
    for (const std::vector<Rock>* rocks : {&terrain_.rocks(), &stones}) {
      for (const Rock& rock : *rocks) {
        AddRock(rock, borderland_.empty() ? colours : StonesAt(rock, colours));
      }
    }
  }

  // Wet earth under the pool of a fall, and stones around it but for the mouth
  // of the brook.
  void AddPool(const Brook& brook, int index, const Stones& colours) {
    const Brook::Pool& pool = brook.pool;
    const Vector2 middle{pool.at.x, pool.at.z};
    const float wet = 2.0f * pool.radius + 2.2f;
    Mark(middle, {1.0f, 0.0f}, wet, wet, 0.8f);
    const int stones = static_cast<int>(2.0f * PI * pool.radius / 0.75f);
    for (int k = 0; k < stones; ++k) {
      const uint32_t seed = Hash(terrain_.seed() + 6106, index, k);
      const float turn = 2.0f * PI *
                         (static_cast<float>(k) + 0.7f * Roll(seed, 0, 0)) /
                         static_cast<float>(stones);
      const float size =
          std::lerp(0.16f, 0.62f, std::pow(Roll(seed, 0, 1), 1.8f));
      const float out = pool.radius - 0.1f + 0.4f * Roll(seed, 0, 2);
      const float x = middle.x + out * std::cos(turn);
      const float z = middle.y + out * std::sin(turn);
      const float ground = terrain_.Height(x, z);
      const bool mouth =
          std::ranges::any_of(brook.steps, [&](const Brook::Step& step) {
            return std::hypot(x - step.at.x, z - step.at.z) <
                   std::max(step.left, step.right) + 0.5f * size;
          });
      if (mouth || ground < Terrain::kSeaLevel) {
        continue;
      }
      AddRock({.x = x, .z = z, .size = 2.0f * size, .yaw = turn, .seed = seed},
              colours);
    }
  }

  // Those of both lands by share, and basalt around a dyke.
  Stones StonesAt(const Rock& rock, Stones stones) const {
    constexpr float kRubble = 34.0f;
    constexpr Stones kBlack{.color = {58, 53, 62, 255},
                            .top = kBasaltTop,
                            .top_share = 0.4f,
                            .foot = kBasalt,
                            .foot_share = 0.4f};
    for (const Borderland::Neighbor& next : borderland_.neighbors()) {
      const float share = borderland_.Share(next, rock.x, rock.z);
      if (share > 0.0f) {
        stones = Between(stones, StonesOf(next.stones), share);
      }
    }
    const float out = FromDyke(terrain_.seed(), terrain_.shape().join,
                               {.x = rock.x, .z = rock.z});
    const float black = 1.0f - std::clamp(out / kRubble, 0.0f, 1.0f);
    return black > 0.0f ? Between(stones, kBlack, std::min(2.0f * black, 1.0f))
                        : stones;
  }

  static Stones Between(const Stones& a, const Stones& b, float share) {
    return {.color = ColorLerp(a.color, b.color, share),
            .top = ColorLerp(a.top, b.top, share),
            .top_share = std::lerp(a.top_share, b.top_share, share),
            .foot = ColorLerp(a.foot, b.foot, share),
            .foot_share = std::lerp(a.foot_share, b.foot_share, share)};
  }

  // Wet earth and pebbles along their banks.
  void AddBrooks(std::span<const Brook> brooks) {
    constexpr float kAlong = 1.5f;
    constexpr int kEach = 3;
    const Stones colours = StonesOf(own_.stones());
    for (std::size_t b = 0; b < brooks.size(); ++b) {
      const std::vector<Brook::Step>& steps = brooks[b].steps;
      const Brook::Pool& pool = brooks[b].pool;
      AddPool(brooks[b], static_cast<int>(b), colours);
      for (std::size_t k = 0; k < steps.size(); k += kEach) {
        const Brook::Step& step = steps[k];
        if (std::hypot(step.at.x - pool.at.x, step.at.z - pool.at.z) <
            pool.radius) {
          continue;
        }
        const Vector2 right{-step.way.y, step.way.x};
        const float aside = 0.5f * (step.right - step.left);
        Mark({step.at.x + aside * right.x, step.at.z + aside * right.y},
             step.way, 2.4f * kAlong, step.left + step.right + 1.3f, 0.75f);
        for (int die = 0; die < 4; ++die) {
          const uint32_t seed =
              Hash(terrain_.seed() + 6103, static_cast<int>(97 * b + k), die);
          const float hand = die % 2 == 0 ? -1.0f : 1.0f;
          const float bank = hand < 0.0f ? step.left : step.right;
          const float size =
              std::lerp(0.1f, 0.42f, std::pow(Roll(seed, 0, 0), 2.5f));
          const float out = hand * (bank - 0.12f + 0.45f * Roll(seed, 0, 1));
          const float along = kAlong * (Roll(seed, 0, 2) - 0.5f);
          const float x = step.at.x + out * right.x + along * step.way.x;
          const float z = step.at.z + out * right.y + along * step.way.y;
          const float ground = terrain_.Height(x, z);
          if (Roll(seed, 0, 3) < 0.35f || ground < Terrain::kSeaLevel) {
            continue;
          }
          AddRock({.x = x,
                   .z = z,
                   .size = 2.0f * size,
                   .yaw = 2.0f * PI * Roll(seed, 0, 4),
                   .seed = seed},
                  colours);
        }
      }
    }
  }

  void AddWalls() {
    for (const PalisadePiece& piece : Palisade(terrain_, own_.town())) {
      Tread(piece.at);
      Square& square = At(piece.at);
      Stand(square.land, square.stands, piece.faces, MatrixIdentity(), WHITE,
            Parting::Of::kBuilt);
      square.built = true;
    }
    std::vector<WallPiece> wall = StoneWall(terrain_, own_.town());
    const std::vector<WallPiece> faces =
        TakeFaces(wall, own_.town().stone_wall());
    for (const WallPiece& piece : wall) {
      Tread(piece.at);
      AddWallPiece(piece);
    }
    for (const WallPiece& face : faces) {
      At(face.at).wall.push_back(AddWallPiece(face));
    }
  }

  void MarkBuildings(const std::vector<Placed>& placed) {
    for (const Placed& building : placed) {
      const Vector3& at = building.frame.origin;
      if (building.building.has_lamp() || building.building.has_prop() ||
          paved_.Inside(at.x, at.z) > 0.0f) {
        continue;
      }
      Mark({at.x, at.z}, {building.frame.right.x, building.frame.right.z},
           2.0f * building.half_x + 1.6f, 2.0f * building.half_z + 1.6f, 0.55f);
    }
  }

  // Lets go of the faces of a piece as soon as they're in the squares.
  void AddTown() {
    using Cut = BuiltParts::Cut;
    for (Raised& piece : town_) {
      BuiltParts& parts = piece.parts;
      Square& square = At(piece.at);
      Fine& fine = FineAt(piece.at);
      Stand(square.land, square.stands, piece, std::exchange(parts.solid, {}),
            &Cut::solid);
      Stand(square.trim, square.trims, piece, std::exchange(parts.trim, {}),
            &Cut::trim);
      Stand(fine.triangles, fine.stands, piece, std::exchange(parts.fine, {}),
            &Cut::fine);
      Stand(fine.rooms, fine.rooms_stand, piece,
            std::exchange(parts.inside, {}), &Cut::inside);
      for (const HungLine& line : parts.lines) {
        HangLine(square.trim, line);
      }
      HangLamps(parts, piece.gives, piece.room);
      square.built = true;
    }
    // Behind the rooms of the whole patch.
    for (auto& [cell, fine] : fines_) {
      fine.glass = fine.rooms.size();
    }
    for (Raised& piece : town_) {
      Fine& fine = FineAt(piece.at);
      Stand(fine.rooms, fine.rooms_stand, piece,
            std::exchange(piece.parts.glass, {}), &Cut::glass);
    }
  }

  // In one run per patch, which is left out where the rooms are drawn.
  void AddPanes() {
    std::map<std::pair<int, int>, std::vector<Face>> panes;
    for (Raised& piece : town_) {
      std::ranges::copy(std::exchange(piece.parts.panes, {}),
                        std::back_inserter(panes[CellAt(piece.at)]));
    }
    for (const auto& [cell, faces] : panes) {
      Triangles& trim = squares_[IndexOf(cell)].trim;
      fines_[cell].panes = {trim.size(), static_cast<int>(faces.size())};
      AddFaces(trim, faces, MatrixIdentity(), WHITE);
    }
  }

  void AddFootbridges() {
    for (const Footbridge& bridge : BuildFootbridges(terrain_, own_)) {
      Square& square = At(bridge.at);
      AddFaces(square.land, bridge.parts.solid, MatrixIdentity(), WHITE);
      AddFaces(square.trim, bridge.parts.trim, MatrixIdentity(), WHITE);
      AddFaces(FineAt(bridge.at).triangles, bridge.parts.fine, MatrixIdentity(),
               WHITE);
      AddLeaves(square.land, square.stands, bridge.leaves);
      HangLamps(bridge.parts);
      square.built = true;
    }
  }

  void AddCanyons() {
    if (!own_.has_canyons()) {
      return;
    }
    for (const std::vector<CanyonPiece>& pieces :
         {CanyonColumns(terrain_, own_.canyons()),
          CanyonPlates(terrain_, own_.canyons()), Daises(own_.canyons()),
          FireBowls(FiresOf(terrain_, own_.canyons()), BowlMount::kWall),
          FireBowls(PostFiresOf(own_.canyons()), BowlMount::kPost)}) {
      for (const CanyonPiece& piece : pieces) {
        Square& square = At(piece.at);
        const int first = square.land.size();
        AddFaces(square.land, piece.faces, MatrixIdentity(), WHITE);
        if (terrain_.FromCanyons(piece.at.x, piece.at.z) > -0.6f) {
          Stand(square.land, first, square.rocks, Chunk::Stand{});
        }
      }
    }
  }

  void AddLandmarks() {
    if (own_.has_castle()) {
      for (const IvyPatch& patch : CastleIvy(own_.castle())) {
        Square& square = At(patch.at);
        AddLeaves(square.land, square.stands, patch.leaves);
        square.built = true;
      }
    }
    for (const world::Landmark& landmark : own_.landmarks()) {
      Square& square = At(landmark.x(), landmark.z());
      AddFaces(square.land, BuildLandmark(terrain_, own_.stones(), landmark),
               MatrixIdentity(), WHITE);
      square.built = true;
    }
    for (const world::PlowedField& field : own_.plowed_fields()) {
      const Vector3 at{field.x(), 0.0f, field.z()};
      const BuiltParts parts = BuildPlowedField(terrain_, field);
      AddFaces(At(at).land, parts.solid, MatrixIdentity(), WHITE);
      AddFaces(At(at).trim, parts.trim, MatrixIdentity(), WHITE);
      AddFaces(FineAt(at).triangles, parts.fine, MatrixIdentity(), WHITE);
      At(at).built = true;
    }
    for (const world::Waymark& waymark : own_.waymarks()) {
      Square& square = At(waymark.x(), waymark.z());
      AddFaces(square.land, BuildWaymark(terrain_, own_.stones(), waymark),
               MatrixIdentity(), WHITE);
      square.built = true;
      Mark({waymark.x(), waymark.z()}, {1.0f, 0.0f}, 1.6f, 1.6f, 0.5f);
    }
    for (const world::Terminal& terminal : own_.terminals()) {
      Square& square = At(terminal.x(), terminal.z());
      AddFaces(square.land, BuildTerminal(terrain_, terminal), MatrixIdentity(),
               WHITE);
      square.built = true;
      Mark({terminal.x(), terminal.z()}, {1.0f, 0.0f}, 2.6f, 2.6f, 0.6f);
    }
  }

  // Under the plants that are too big to stand on the ground without a trace.
  void MarkPlants(std::span<const Planted> plants, const Plants& kinds) {
    for (const Planted& plant : plants) {
      const world::Plant& kind = kinds[plant.plant];
      const float grown = plant.scale * UsualSize(kind);
      const Vector2 at{plant.at.x, plant.at.z};
      const Vector2 way{std::cos(plant.yaw), std::sin(plant.yaw)};
      if (kind.has_log() && !kind.log().standing()) {
        Mark(at, way, 1.2f * grown, 1.0f, 0.5f);
      } else if (kind.has_log() || kind.has_bush() || kind.has_crystals()) {
        const float wide = kind.has_crystals() ? 0.9f * grown : 1.9f * grown;
        Mark(at, way, wide, wide, 0.5f);
      }
    }
  }

  void AddLanterns() {
    for (const Lantern& lantern : RoadLanterns(terrain_, own_)) {
      const BuiltParts parts = BuildLantern(lantern);
      Square& square = At(lantern.foot);
      Stand(square.land, square.stands, parts.solid, MatrixIdentity(), WHITE,
            Parting::Of::kFurniture);
      HangLamps(parts, Parting::Of::kFurniture);
      Mark({lantern.foot.x, lantern.foot.z}, {1.0f, 0.0f}, 1.1f, 1.1f, 0.6f);
    }
  }

  void MarkGathering(int land) {
    for (const Gate& gate : Gates()) {
      if (gate.land == land) {
        Mark({gate.place.x, gate.place.z}, {1.0f, 0.0f}, 10.5f, 10.5f, 0.55f);
      }
    }
    for (const Vector3& spot : campfires_) {
      Mark({spot.x, spot.z}, {1.0f, 0.0f}, 3.4f, 3.4f, 0.8f);
    }
  }

  // Moves what the builder has into models on the GPU. Lets go of a square as
  // soon as it's there, since the squares take as much memory as the models.
  Scenery Load(const Lamplight& lamplight, Shader shader) {
    std::vector<Chunk> chunks;
    for (int j = 0; j < across_; ++j) {
      for (int i = 0; i < across_; ++i) {
        const auto [left, top] =
            terrain_.CornerAt(i * kChunkCells, j * kChunkCells);
        Square& square = squares_[j * across_ + i];
        if (lamplight.Touches(
                {{left, 0.0f, top}, {left + kSize, 0.0f, top + kSize}})) {
          lamplight.Paint(square.land, {.walls = true});
          lamplight.Paint(square.trim, {.walls = true});
        }
        chunks.push_back(LoadChunk(std::exchange(square, {}), shader));
      }
    }
    for (auto& [cell, given] : fines_) {
      Fine fine = std::exchange(given, {});
      if (fine.triangles.size() == 0) {
        continue;
      }
      Chunk::Patch& patch = chunks[IndexOf(cell)].fine.emplace_back(
          LoadPatch(fine.triangles, std::move(fine.stands), lamplight, shader));
      patch.panes = fine.panes;
      if (fine.rooms.size() > 0) {
        patch.rooms = LoadRooms(fine, lamplight, shader);
      }
    }
    for (const Raised& piece : town_) {
      for (const Hung& sign : piece.parts.signs) {
        Triangles hung;
        Hang(hung, sign, sign.faces, kSignSwing);
        lamplight.Paint(hung);
        const auto [model, box] = Loaded(hung, shader);
        chunks[IndexAt(piece.at.x, piece.at.z)].signs.push_back(
            {.model = model,
             .stand = {.count = model.meshes[0].triangleCount,
                       .box = box,
                       .what = Parting::Of::kSigns,
                       .room = piece.room}});
      }
    }
    return {.chunks = std::move(chunks),
            .trunks = std::move(trunks_),
            .leafage = std::move(leafage_)};
  }

 private:
  // Of a square, in meters.
  static constexpr float kSize = kChunkCells * Terrain::kCell;

  struct Crown {
    int square = 0;
    Color tint = WHITE;
    std::vector<Face> leaves;
  };
  // A Chunk::Patch to be.
  struct Fine {
    Triangles triangles;
    std::vector<Chunk::Stand> stands;
    // The rooms, and from `glass` on the panes before them.
    Triangles rooms;
    std::vector<Chunk::Stand> rooms_stand;
    int glass = 0;
    std::pair<int, int> panes;
  };

  // The lamps of a house go with the front where it's cut open.
  void HangLamps(const BuiltParts& parts,
                 std::optional<Parting::Of> gives = std::nullopt,
                 int room = -1) {
    const auto hang = [&](Triangles& triangles,
                          std::vector<Chunk::Stand>& stands, const Hung& lamp,
                          const std::vector<Face>& faces) {
      const int first = triangles.size();
      Hang(triangles, lamp, faces, kLampSwing);
      if (gives) {
        Stand(triangles, first, stands,
              {.what = *gives, .room = room, .part = HousePart::kFront});
      }
    };
    for (const Hung& lamp : parts.lamps) {
      Square& square = At(lamp.at);
      Fine& fine = FineAt(lamp.at);
      hang(square.trim, square.trims, lamp, lamp.faces);
      hang(fine.triangles, fine.stands, lamp, lamp.fine);
    }
  }

  int IndexAt(float x, float z) const {
    const Place corner = terrain_.corner();
    const auto along = [this](float past) {
      return std::clamp(static_cast<int>(past / kSize), 0, across_ - 1);
    };
    return along(z - corner.z) * across_ + along(x - corner.x);
  }
  Square& At(float x, float z) { return squares_[IndexAt(x, z)]; }
  Square& At(Vector3 at) { return At(at.x, at.z); }
  // Row and column of the patch.
  static std::pair<int, int> CellAt(Vector3 at) {
    return {static_cast<int>(std::floor(at.z / kPatch)),
            static_cast<int>(std::floor(at.x / kPatch))};
  }

  Fine& FineAt(Vector3 at) { return fines_[CellAt(at)]; }

  // The square that a patch is in.
  int IndexOf(std::pair<int, int> cell) const {
    return IndexAt((static_cast<float>(cell.second) + 0.5f) * kPatch,
                   (static_cast<float>(cell.first) + 0.5f) * kPatch);
  }

  // Pressed down or bare, by a share of the earth.
  void Mark(Vector2 at, Vector2 way, float along, float wide, float share) {
    AddMark(At(at.x, at.y).marks, terrain_, at, way, along, wide,
            soil_.At(at.x, at.y).litter, share);
  }

  // Along a wall, outside of what's paved.
  void Tread(Vector3 at) {
    const auto [x, z] = terrain_.Local(at.x, at.z);
    const float out = std::hypot(x, z);
    if (out > 0.0f && paved_.Inside(at.x, at.z) < -1.5f) {
      Mark({at.x, at.z}, {-z / out, x / out}, 3.4f, 2.2f, 0.65f);
    }
  }

  // Null for a species of the land.
  const Borderland::Grown* GrownBy(const Tree& planted) const {
    const int past =
        planted.wild - own_.wild_size() - own_.old_wood().wild_size();
    return past < 0 || past >= std::ssize(borderland_.grown())
               ? nullptr
               : &borderland_.grown()[past];
  }

  const world::Wild& WildOf(const Tree& planted) const {
    if (const Borderland::Grown* grown = GrownBy(planted)) {
      return grown->wild;
    }
    const int own_wild = own_.wild_size();
    return planted.wild < 0 ? plain_
           : planted.wild < own_wild
               ? own_.wild(planted.wild)
               : own_.old_wood().wild(planted.wild - own_wild);
  }

  void AddTree(const Tree& planted) {
    const int index = IndexAt(planted.x, planted.z);
    Square& square = squares_[index];
    GrownTree tree = GrowWildTree(WildOf(planted), planted, terrain_);
    std::vector<Face>& grown = tree.faces;
    const Butt& butt = tree.butt;
    const Borderland::Grown* from = GrownBy(planted);
    const Color tint = from == nullptr ? look_.trees : from->tint;
    const Vector3 at{planted.x, 0.0f, planted.z};
    const Bed bed(at, butt);
    bed.AddTo(square.marks, soil_);
    if (sketched_) {
      square.sketches.push_back(SketchOf(grown, at, butt.girth, tint));
    }
    const int first = square.land.size();
    const std::vector<Face> bark = TakeBark(grown);
    Stand(square.land, square.stands, bark, MatrixIdentity(), tint,
          Parting::Of::kLeaves, static_cast<int>(trunks_.size()));
    trunks_.push_back(
        TrunkOf(bark, {at.x, terrain_.Height(at.x, at.z), at.z}, butt.girth));
    Blend(square.land, first, at, butt, bed, soil_);
    leafage_.push_back(LeafageOf(tree, tint));
    crowns_.push_back(
        {.square = index, .tint = tint, .leaves = std::move(grown)});
  }

  void AddRock(const Rock& rock, const Stones& colours) {
    // Not on a cliff, where there's no earth to press down.
    const bool pressed = std::abs(terrain_.Height(rock.x + 1.0f, rock.z) -
                                  terrain_.Height(rock.x - 1.0f, rock.z)) +
                             std::abs(terrain_.Height(rock.x, rock.z + 1.0f) -
                                      terrain_.Height(rock.x, rock.z - 1.0f)) <
                         2.0f;
    const float worn = !pressed ? 0.0f : rock.size > 1.0f ? 0.6f : 0.4f;
    if (pressed) {
      Mark({rock.x, rock.z}, {std::cos(rock.yaw), std::sin(rock.yaw)},
           1.5f * rock.size + 0.3f, 1.3f * rock.size + 0.3f, worn);
    }
    Square& square = At(rock.x, rock.z);
    const int first = square.land.size();
    const std::vector<Face> stone = GrowRock(rock.seed, rock.size, colours);
    const Matrix lies = RockTransform(rock, terrain_);
    AddFaces(square.land, stone, lies, WHITE);
    if (sketched_ && rock.size >= Terrain::kBoulder) {
      Chunk::Sketch& sketch = square.sketches.emplace_back();
      for (const Face& face : stone) {
        sketch.faces.push_back({.a = Vector3Transform(face.a, lies),
                                .b = Vector3Transform(face.b, lies),
                                .c = Vector3Transform(face.c, lies),
                                .color = FromAfar(face, colours)});
      }
    }
    BlendRock(square.land, first, rock.size, worn, colours, soil_);
  }

  Chunk::WallFace AddWallPiece(const WallPiece& piece) {
    Square& square = At(piece.at);
    const int first = square.land.size();
    Stand(square.land, square.stands, piece.stones, MatrixIdentity(), WHITE,
          Parting::Of::kBuilt);
    BlendWall(square.land, first, own_.town().stone_wall(), soil_);
    AddLeaves(square.land, square.stands, piece.leaves);
    square.built = true;
    return {.first = first,
            .count = square.land.size() - first,
            .at = piece.at,
            .out = piece.out};
  }

  static Model ModelWith(const Mesh& mesh, Shader shader) {
    Model model = LoadModelFromMesh(mesh);
    model.materials[0].shader = shader;
    return model;
  }

  // On the GPU alone.
  static std::pair<Model, BoundingBox> Loaded(const Triangles& triangles,
                                              Shader shader) {
    Mesh mesh = triangles.UploadStill();
    const BoundingBox box = GetMeshBoundingBox(mesh);
    FreeCopies(&mesh);
    return {ModelWith(mesh, shader), box};
  }

  static Chunk LoadChunk(Square square, Shader shader) {
    const Mesh mesh = square.land.UploadStill();
    // A square inside the rock of a cave has no triangles, and raylib reads
    // the first corner of a mesh in any case.
    const bool bare = square.land.size() == 0;
    Chunk chunk{.model = ModelWith(mesh, shader),
                .bark = square.bark,
                .box = bare ? BoundingBox{} : GetMeshBoundingBox(mesh),
                .sketches = std::move(square.sketches),
                .built = square.built,
                .stands = std::move(square.stands),
                .rocks = std::move(square.rocks),
                .wall = std::move(square.wall)};
    if (square.marks.size() > 0) {
      chunk.marks = Loaded(square.marks, shader).first;
    }
    if (square.trim.size() > 0) {
      const auto [trim, box] = Loaded(square.trim, shader);
      chunk.box = bare ? box
                       : BoundingBox{Vector3Min(chunk.box.min, box.min),
                                     Vector3Max(chunk.box.max, box.max)};
      chunk.trim = trim;
      chunk.trims = std::move(square.trims);
    }
    return chunk;
  }

  static Chunk::Patch::Rooms LoadRooms(Fine& fine, const Lamplight& lamplight,
                                       Shader shader) {
    lamplight.Paint(fine.rooms, {.where = Lamplight::Where::kIndoors,
                                 .walls = true,
                                 .end = fine.glass});
    lamplight.Paint(fine.rooms, {.first = fine.glass});
    const auto [model, box] = Loaded(fine.rooms, shader);
    return {.model = model,
            .box = box,
            .stands = std::move(fine.rooms_stand),
            .glass = fine.glass};
  }

  static Chunk::Patch LoadPatch(Triangles& triangles,
                                std::vector<Chunk::Stand> stands,
                                const Lamplight& lamplight, Shader shader) {
    lamplight.Paint(triangles);
    const auto [model, box] = Loaded(triangles, shader);
    return {.model = model, .box = box, .stands = std::move(stands)};
  }

  const Terrain& terrain_;
  const Look& look_;
  const Borderland& borderland_;
  const world::Land& own_;
  std::vector<Raised> town_;
  // For FarLand.
  bool sketched_;
  // Squares along a side of the land.
  int across_;
  std::vector<Square> squares_;
  Paved paved_;
  Soil soil_;
  std::vector<Vector3> campfires_;
  const world::Wild plain_ = Filled(world::Wild());
  std::vector<Trunk> trunks_;
  std::vector<Leafage> leafage_;
  std::vector<Crown> crowns_;
  // By row and column of kPatch meters.
  std::map<std::pair<int, int>, Fine> fines_;
};

template <typename Visit>
void EachModel(const std::vector<Chunk>& chunks, const Visit& visit) {
  for (const Chunk& chunk : chunks) {
    visit(chunk.model);
    if (chunk.marks) {
      visit(*chunk.marks);
    }
    if (chunk.trim) {
      visit(*chunk.trim);
    }
    for (const Chunk::Patch& patch : chunk.fine) {
      visit(patch.model);
      if (patch.rooms) {
        visit(patch.rooms->model);
      }
    }
    for (const Chunk::Sign& sign : chunk.signs) {
      visit(sign.model);
    }
  }
}

}  // namespace

Scenery LoadChunks(const Terrain& terrain, const Look& look,
                   const Borderland& borderland, const GroundPaint& paint,
                   const world::Land& own, int land, const Plants& kinds,
                   std::span<const Planted> plants,
                   const std::vector<Placed>& placed, std::vector<Raised> town,
                   std::span<const Brook> brooks, const Lamplight& lamplight,
                   Shader shader, bool sketched) {
  ChunkBuilder builder(terrain, look, borderland, paint, own, std::move(town),
                       sketched);
  // The bark comes first in a mesh, as the places on the limbs are in a buffer
  // that ends with it.
  builder.AddTrees();
  builder.AddTownBark();
  builder.AddGrounds();
  // Before the rest, as these take the most memory while they're added.
  builder.AddTown();
  builder.AddPanes();
  builder.AddWalls();
  builder.AddCrowns();
  builder.AddRocks();
  builder.AddBrooks(brooks);
  builder.MarkBuildings(placed);
  builder.AddFootbridges();
  builder.AddCanyons();
  builder.AddLandmarks();
  builder.MarkPlants(plants, kinds);
  builder.AddLanterns();
  builder.MarkGathering(land);
  return builder.Load(lamplight, shader);
}

void FreeCopies(std::vector<Chunk>& chunks) {
  EachModel(chunks, [](const Model& model) { FreeCopies(&model.meshes[0]); });
}

void UnloadChunks(std::vector<Chunk>& chunks) {
  EachModel(chunks, [](const Model& model) { UnloadModel(model); });
  chunks.clear();
}

bool InSight(const BoundingBox& box, Vector3 eye, const Matrix& view_projection,
             float farthest) {
  const Vector3 nearest = Vector3Clamp(eye, box.min, box.max);
  if (Vector3Distance(eye, nearest) > farthest) {
    return false;
  }
  // Out of sight with all the corners past the same side of the view.
  std::array<int, 6> past{};
  for (int corner = 0; corner < 8; ++corner) {
    const Vector3 point{corner & 1 ? box.max.x : box.min.x,
                        corner & 2 ? box.max.y : box.min.y,
                        corner & 4 ? box.max.z : box.min.z};
    const Matrix& m = view_projection;
    const std::array<float, 3> clip = {
        m.m0 * point.x + m.m4 * point.y + m.m8 * point.z + m.m12,
        m.m1 * point.x + m.m5 * point.y + m.m9 * point.z + m.m13,
        m.m2 * point.x + m.m6 * point.y + m.m10 * point.z + m.m14};
    const float w = m.m3 * point.x + m.m7 * point.y + m.m11 * point.z + m.m15;
    for (int axis = 0; axis < 3; ++axis) {
      past[2 * axis] += clip[axis] < -w;
      past[2 * axis + 1] += clip[axis] > w;
    }
  }
  return std::ranges::none_of(past, [](int corners) { return corners == 8; });
}

Vector3 FocusOf(const Camera3D& camera) {
  const Vector3 ahead = Vector3Subtract(camera.target, camera.position);
  const float far = Vector3Length(ahead);
  const float reach = std::clamp(2.0f * kFocusReach - far, 0.0f, far);
  return far > 0.0f
             ? Vector3Add(camera.position, Vector3Scale(ahead, reach / far))
             : camera.position;
}

}  // namespace nanommo
