#include "client/scenery/chunks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/triangles.h"
#include "client/scenery/buildings.h"
#include "client/scenery/campfires.h"
#include "client/scenery/firs.h"
#include "client/scenery/ground.h"
#include "client/scenery/landmarks.h"
#include "client/scenery/palisade.h"
#include "client/scenery/plants.h"
#include "client/scenery/roads.h"
#include "client/scenery/rocks.h"
#include "client/scenery/stone_wall.h"
#include "client/scenery/trees.h"
#include "common/content/trees.h"
#include "common/terrain/lands.h"

namespace nanommo {

std::vector<Chunk> LoadChunks(const Terrain& terrain, const Look& look,
                              const GroundPaint& paint, const world::Land& own,
                              int land, const world::Biome& biome,
                              std::span<const Planted> plants, Shader shader) {
  const int across = (terrain.cells() + kChunkCells - 1) / kChunkCells;
  std::vector<Triangles> squares(across * across);
  const Grid<Triangles> grid(squares.data(), across, across);
  std::vector<Triangles> marked(across * across);
  const Grid<Triangles> marks(marked.data(), across, across);
  const float size = kChunkCells * Terrain::kCell;
  const auto square = [&](float x, float z) -> std::pair<int, int> {
    return {std::clamp(static_cast<int>((z + terrain.half_size()) / size), 0,
                       across - 1),
            std::clamp(static_cast<int>((x + terrain.half_size()) / size), 0,
                       across - 1)};
  };
  const Color earth = EarthOf(look);
  const auto mark = [&](Vector2 at, Vector2 way, float along, float wide,
                        float share) {
    const auto [j, i] = square(at.x, at.y);
    AddMark(marks[j, i], terrain, at, way, along, wide, earth, share);
  };
  for (int j = 0; j < across; ++j) {
    for (int i = 0; i < across; ++i) {
      AddGround(grid[j, i], terrain, paint, i * kChunkCells, j * kChunkCells,
                kChunkCells);
    }
  }
  const world::Wild plain = Filled(world::Wild());
  std::vector<Face> fir;
  for (const Tree& planted : terrain.trees()) {
    const float roots = 1.2f + 0.6f * planted.scale;
    mark({planted.x, planted.z}, {1.0f, 0.0f}, roots, roots, 0.5f);
    const auto [j, i] = square(planted.x, planted.z);
    const int own_wild = own.wild_size();
    const world::Wild& wild =
        planted.wild < 0 ? plain
        : planted.wild < own_wild
            ? own.wild(planted.wild)
            : own.old_wood().wild(planted.wild - own_wild);
    if (wild.has_fir()) {
      fir.clear();
      AddWildFir(fir, wild.fir(), planted, terrain);
      AddFaces(grid[j, i], fir, MatrixIdentity(), look.trees);
      continue;
    }
    const float metres = wild.broadleaf().height() * planted.scale;
    AddFaces(grid[j, i], GrowTree(TreeSeed(planted), metres),
             TreeTransform(planted, terrain, metres), look.trees);
  }
  const std::vector<Vector3> campfires = CampfireSpots(terrain, own.town());
  const std::vector<Rock> stones = CampfireStones(campfires);
  const Stones colours = StonesOf(own.stones());
  for (const std::vector<Rock>* rocks : {&terrain.rocks(), &stones}) {
    for (const Rock& rock : *rocks) {
      mark({rock.x, rock.z}, {std::cos(rock.yaw), std::sin(rock.yaw)},
           1.5f * rock.size + 0.3f, 1.3f * rock.size + 0.3f,
           rock.size > 1.0f ? 0.6f : 0.4f);
      const int i =
          std::clamp(static_cast<int>((rock.x + terrain.half_size()) / size), 0,
                     across - 1);
      const int j =
          std::clamp(static_cast<int>((rock.z + terrain.half_size()) / size), 0,
                     across - 1);
      AddFaces(grid[j, i], GrowRock(rock.seed, rock.size, colours),
               RockTransform(rock, terrain), WHITE);
    }
  }
  std::vector<Piece> walls = Palisade(terrain, own.town());
  for (Piece& piece : StoneWall(terrain, own.town())) {
    walls.push_back(std::move(piece));
  }
  for (const Piece& piece : walls) {
    const float out = std::hypot(piece.at.x, piece.at.z);
    if (out > 0.0f) {
      mark({piece.at.x, piece.at.z}, {-piece.at.z / out, piece.at.x / out},
           3.4f, 2.2f, 0.65f);
    }
    const int i =
        std::clamp(static_cast<int>((piece.at.x + terrain.half_size()) / size),
                   0, across - 1);
    const int j =
        std::clamp(static_cast<int>((piece.at.z + terrain.half_size()) / size),
                   0, across - 1);
    AddFaces(grid[j, i], piece.faces, MatrixIdentity(), WHITE);
  }
  const std::vector<Placed> placed = PlaceBuildings(terrain, own.town());
  for (const Placed& building : placed) {
    const Vector3& at = building.frame.origin;
    mark({at.x, at.z}, {building.frame.right.x, building.frame.right.z},
         2.0f * building.half_x + 1.6f, 2.0f * building.half_z + 1.6f, 0.55f);
  }
  for (const Piece& piece : BuildingPieces(placed, own.town())) {
    const auto [j, i] = square(piece.at.x, piece.at.z);
    AddFaces(grid[j, i], piece.faces, MatrixIdentity(), WHITE);
  }

  for (const world::Landmark& landmark : own.landmarks()) {
    const auto [j, i] = square(landmark.x(), landmark.z());
    AddFaces(grid[j, i], BuildLandmark(terrain, own.stones(), landmark),
             MatrixIdentity(), WHITE);
  }

  // What's too big to stand on the ground without a trace.
  for (const Planted& plant : plants) {
    const world::Plant& kind = biome.plants(plant.plant);
    const float grown = plant.scale * UsualSize(kind);
    const Vector2 at{plant.at.x, plant.at.z};
    const Vector2 way{std::cos(plant.yaw), std::sin(plant.yaw)};
    if (kind.has_log() && !kind.log().standing()) {
      mark(at, way, 1.2f * grown, 1.0f, 0.5f);
    } else if (kind.has_log() || kind.has_bush() || kind.has_crystals()) {
      const float wide = kind.has_crystals() ? 0.9f * grown : 1.9f * grown;
      mark(at, way, wide, wide, 0.5f);
    }
  }

  std::vector<Face> post;
  for (const Lantern& lantern : RoadLanterns(terrain, own)) {
    post.clear();
    AddLantern(post, lantern);
    const auto [j, i] = square(lantern.foot.x, lantern.foot.z);
    AddFaces(grid[j, i], post, MatrixIdentity(), WHITE);
    mark({lantern.foot.x, lantern.foot.z}, {1.0f, 0.0f}, 1.1f, 1.1f, 0.6f);
  }

  for (const Gate& gate : Gates()) {
    if (gate.land == land) {
      mark({gate.place.x, gate.place.z}, {1.0f, 0.0f}, 10.5f, 10.5f, 0.55f);
    }
  }
  for (const Vector3& spot : campfires) {
    mark({spot.x, spot.z}, {1.0f, 0.0f}, 3.4f, 3.4f, 0.8f);
  }

  std::vector<Chunk> chunks;
  for (std::size_t k = 0; k < squares.size(); ++k) {
    const Mesh mesh = squares[k].Upload();
    Chunk chunk{.model = LoadModelFromMesh(mesh),
                .box = GetMeshBoundingBox(mesh)};
    chunk.model.materials[0].shader = shader;
    if (marked[k].size() > 0) {
      chunk.marks = LoadModelFromMesh(marked[k].Upload());
      chunk.marks->materials[0].shader = shader;
    }
    chunks.push_back(chunk);
  }
  return chunks;
}

void UnloadChunks(std::vector<Chunk>& chunks) {
  for (Chunk& chunk : chunks) {
    UnloadModel(chunk.model);
    if (chunk.marks) {
      UnloadModel(*chunk.marks);
    }
  }
  chunks.clear();
}

bool InSight(const BoundingBox& box, Vector3 eye, const Matrix& view_projection,
             float farthest) {
  const Vector3 nearest = Vector3Clamp(eye, box.min, box.max);
  if (Vector3Distance(eye, nearest) > farthest) {
    return false;
  }
  // Out of sight with all its corners past the same side of the view.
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

}  // namespace nanommo
