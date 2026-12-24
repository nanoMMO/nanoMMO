#include "client/scenery/chunks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/render/triangles.h"
#include "client/scenery/bark.h"
#include "client/scenery/buildings.h"
#include "client/scenery/campfires.h"
#include "client/scenery/castle/courts.h"
#include "client/scenery/castle/ivy.h"
#include "client/scenery/firs.h"
#include "client/scenery/footbridge.h"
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
#include "common/content/trees.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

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

void HangSign(Triangles& triangles, const HungSign& sign) {
  constexpr float kSwing = 0.13f;
  AddSwaying(triangles, sign.faces, sign.along, [&](Vector3 at) {
    return kSwing * std::max(0.0f, sign.at.y - at.y);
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
           std::vector<Chunk::Stand>& stands, bool built, int trunk = -1) {
  constexpr int kRun = 48;
  while (first < triangles.size()) {
    const int count = std::min(kRun, triangles.size() - first);
    stands.push_back({.first = first,
                      .count = count,
                      .box = triangles.Box(first, count),
                      .built = built,
                      .trunk = trunk});
    first += count;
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
  return sketch;
}

void Stand(Triangles& triangles, std::vector<Chunk::Stand>& stands,
           const std::vector<Face>& faces, const Matrix& transform, Color tint,
           bool built = false, int trunk = -1) {
  const int first = triangles.size();
  AddFaces(triangles, faces, transform, tint);
  Stand(triangles, first, stands, built, trunk);
}

Trunk TrunkOf(const std::vector<Face>& bark, Vector3 foot, float girth) {
  // The stem leans, and its boughs reach further out.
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
  Stand(triangles, first, stands, true);
}

}  // namespace

Scenery LoadChunks(const Terrain& terrain, const Look& look,
                   const GroundPaint& paint, const world::Land& own, int land,
                   const world::Biome& biome, std::span<const Planted> plants,
                   const std::vector<Placed>& placed,
                   const std::vector<Raised>& town, const Lamplight& lamplight,
                   Shader shader) {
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
  const Paved paved(own);
  const Soil soil(terrain, paint, paved, earth);
  const auto mark = [&](Vector2 at, Vector2 way, float along, float wide,
                        float share) {
    const auto [j, i] = square(at.x, at.y);
    AddMark(marks[j, i], terrain, at, way, along, wide,
            soil.At(at.x, at.y).litter, share);
  };
  std::optional<Courts> courts;
  if (own.has_castle()) {
    courts.emplace(own.castle());
  }
  std::vector<std::vector<Chunk::Stand>> standing(across * across);
  const Grid<std::vector<Chunk::Stand>> stands(standing.data(), across, across);
  std::vector<std::vector<Chunk::Sketch>> sketched(across * across);
  const Grid<std::vector<Chunk::Sketch>> sketches(sketched.data(), across,
                                                  across);
  const bool far = terrain.sky() != nullptr;
  std::vector<unsigned char> raised(across * across);
  const Grid<unsigned char> built(raised.data(), across, across);
  // The bark comes first in a mesh, as its places on the limbs are in a buffer
  // that ends with it.
  struct Crown {
    int j = 0;
    int i = 0;
    std::vector<Face> leaves;
  };
  std::vector<Trunk> trunks;
  std::vector<Crown> crowns;
  crowns.reserve(terrain.trees().size());
  const world::Wild plain = Filled(world::Wild());
  for (const Tree& planted : terrain.trees()) {
    const auto [j, i] = square(planted.x, planted.z);
    const int own_wild = own.wild_size();
    const world::Wild& wild =
        planted.wild < 0 ? plain
        : planted.wild < own_wild
            ? own.wild(planted.wild)
            : own.old_wood().wild(planted.wild - own_wild);
    std::vector<Face> grown;
    const Butt butt = AddWildTree(grown, wild, planted, terrain);
    const Vector3 at{planted.x, 0.0f, planted.z};
    const Bed bed(at, butt);
    bed.AddTo(marks[j, i], soil);
    if (far) {
      sketches[j, i].push_back(SketchOf(grown, at, butt.girth, look.trees));
    }
    const int first = grid[j, i].size();
    const std::vector<Face> bark = TakeBark(grown);
    Stand(grid[j, i], stands[j, i], bark, MatrixIdentity(), look.trees, false,
          static_cast<int>(trunks.size()));
    trunks.push_back(
        TrunkOf(bark, {at.x, terrain.Height(at.x, at.z), at.z}, butt.girth));
    Blend(grid[j, i], first, at, butt, bed, soil);
    crowns.push_back({.j = j, .i = i, .leaves = std::move(grown)});
  }
  std::vector<std::vector<Face>> solids;
  solids.reserve(town.size());
  for (const Raised& piece : town) {
    const auto [j, i] = square(piece.at.x, piece.at.z);
    solids.push_back(piece.parts.solid);
    const std::vector<Face> bark = TakeBark(solids.back());
    if (bark.empty()) {
      continue;
    }
    Stand(grid[j, i], stands[j, i], bark, MatrixIdentity(), WHITE, piece.stands,
          static_cast<int>(trunks.size()));
    trunks.push_back(TrunkOf(bark, piece.at, piece.parts.girth));
  }
  std::vector<int> barks;
  barks.reserve(squares.size());
  for (const Triangles& triangles : squares) {
    barks.push_back(triangles.size());
  }
  for (int j = 0; j < across; ++j) {
    for (int i = 0; i < across; ++i) {
      AddGround(grid[j, i], terrain, soil, paved, i * kChunkCells,
                j * kChunkCells, kChunkCells, courts ? &*courts : nullptr);
    }
  }
  for (const Crown& crown : crowns) {
    Stand(grid[crown.j, crown.i], stands[crown.j, crown.i], crown.leaves,
          MatrixIdentity(), look.trees);
  }
  const std::vector<Vector3> campfires = CampfireSpots(terrain, own.town());
  const std::vector<Rock> stones = CampfireStones(campfires);
  const Stones colours = StonesOf(own.stones());
  for (const std::vector<Rock>* rocks : {&terrain.rocks(), &stones}) {
    for (const Rock& rock : *rocks) {
      // Not on a cliff, where there's no earth to press down.
      const bool pressed = std::abs(terrain.Height(rock.x + 1.0f, rock.z) -
                                    terrain.Height(rock.x - 1.0f, rock.z)) +
                               std::abs(terrain.Height(rock.x, rock.z + 1.0f) -
                                        terrain.Height(rock.x, rock.z - 1.0f)) <
                           2.0f;
      const float worn = !pressed ? 0.0f : rock.size > 1.0f ? 0.6f : 0.4f;
      if (pressed) {
        mark({rock.x, rock.z}, {std::cos(rock.yaw), std::sin(rock.yaw)},
             1.5f * rock.size + 0.3f, 1.3f * rock.size + 0.3f, worn);
      }
      const int i =
          std::clamp(static_cast<int>((rock.x + terrain.half_size()) / size), 0,
                     across - 1);
      const int j =
          std::clamp(static_cast<int>((rock.z + terrain.half_size()) / size), 0,
                     across - 1);
      const int first = grid[j, i].size();
      const std::vector<Face> stone = GrowRock(rock.seed, rock.size, colours);
      const Matrix lies = RockTransform(rock, terrain);
      AddFaces(grid[j, i], stone, lies, WHITE);
      if (far && rock.size >= Terrain::kBoulder) {
        Chunk::Sketch& sketch = sketches[j, i].emplace_back();
        for (const Face& face : stone) {
          sketch.faces.push_back({.a = Vector3Transform(face.a, lies),
                                  .b = Vector3Transform(face.b, lies),
                                  .c = Vector3Transform(face.c, lies),
                                  .color = face.color});
        }
      }
      BlendRock(grid[j, i], first, rock.size, worn, soil);
    }
  }
  const auto tread = [&](Vector3 at) {
    const float out = std::hypot(at.x, at.z);
    if (out > 0.0f && paved.Inside(at.x, at.z) < -1.5f) {
      mark({at.x, at.z}, {-at.z / out, at.x / out}, 3.4f, 2.2f, 0.65f);
    }
  };
  for (const Piece& piece : Palisade(terrain, own.town())) {
    tread(piece.at);
    const auto [j, i] = square(piece.at.x, piece.at.z);
    Stand(grid[j, i], stands[j, i], piece.faces, MatrixIdentity(), WHITE, true);
    built[j, i] = 1;
  }
  std::vector<std::vector<Chunk::WallFace>> walls(across * across);
  const auto wall_up = [&](const WallPiece& piece) {
    const auto [j, i] = square(piece.at.x, piece.at.z);
    const int first = grid[j, i].size();
    Stand(grid[j, i], stands[j, i], piece.stones, MatrixIdentity(), WHITE,
          true);
    BlendWall(grid[j, i], first, own.town().stone_wall(), soil);
    AddLeaves(grid[j, i], stands[j, i], piece.leaves);
    built[j, i] = 1;
    return Chunk::WallFace{.first = first,
                           .count = grid[j, i].size() - first,
                           .at = piece.at,
                           .out = piece.out};
  };
  std::vector<WallPiece> wall = StoneWall(terrain, own.town());
  const std::vector<WallPiece> faces = TakeFaces(wall, own.town().stone_wall());
  for (const WallPiece& piece : wall) {
    tread(piece.at);
    wall_up(piece);
  }
  for (const WallPiece& face : faces) {
    const auto [j, i] = square(face.at.x, face.at.z);
    walls[j * across + i].push_back(wall_up(face));
  }
  for (const Placed& building : placed) {
    const Vector3& at = building.frame.origin;
    if (building.building.has_lamp() || building.building.has_prop() ||
        paved.Inside(at.x, at.z) > 0.0f) {
      continue;
    }
    mark({at.x, at.z}, {building.frame.right.x, building.frame.right.z},
         2.0f * building.half_x + 1.6f, 2.0f * building.half_z + 1.6f, 0.55f);
  }
  std::vector<Triangles> trims(across * across);
  const Grid<Triangles> trim(trims.data(), across, across);
  std::vector<std::vector<Chunk::Stand>> trimmed(across * across);
  const Grid<std::vector<Chunk::Stand>> trims_of(trimmed.data(), across,
                                                 across);
  struct Square {
    Triangles triangles;
    std::vector<Chunk::Stand> stands;
  };
  std::map<std::pair<int, int>, Square> patches;
  std::size_t nth = 0;
  for (const Raised& piece : town) {
    const auto [j, i] = square(piece.at.x, piece.at.z);
    const BuiltParts& parts = piece.parts;
    Square& patch =
        patches[{static_cast<int>(std::floor(piece.at.z / kPatch)),
                 static_cast<int>(std::floor(piece.at.x / kPatch))}];
    const auto add = [&](Triangles& triangles,
                         std::vector<Chunk::Stand>& standing_there,
                         const std::vector<Face>& faces) {
      if (piece.stands) {
        Stand(triangles, standing_there, faces, MatrixIdentity(), WHITE, true);
      } else {
        AddFaces(triangles, faces, MatrixIdentity(), WHITE);
      }
    };
    add(grid[j, i], stands[j, i], solids[nth++]);
    built[j, i] = 1;
    add(trim[j, i], trims_of[j, i], parts.trim);
    add(patch.triangles, patch.stands, parts.fine);
    for (const HungLine& line : parts.lines) {
      HangLine(trim[j, i], line);
    }
  }

  for (const Footbridge& bridge : BuildFootbridges(terrain, own)) {
    const auto [j, i] = square(bridge.at.x, bridge.at.z);
    AddFaces(grid[j, i], bridge.parts.solid, MatrixIdentity(), WHITE);
    AddFaces(trim[j, i], bridge.parts.trim, MatrixIdentity(), WHITE);
    AddFaces(patches[{static_cast<int>(std::floor(bridge.at.z / kPatch)),
                      static_cast<int>(std::floor(bridge.at.x / kPatch))}]
                 .triangles,
             bridge.parts.fine, MatrixIdentity(), WHITE);
    AddLeaves(grid[j, i], stands[j, i], bridge.leaves);
    built[j, i] = 1;
  }

  if (own.has_castle()) {
    for (const IvyPatch& patch : CastleIvy(own.castle())) {
      const auto [j, i] = square(patch.at.x, patch.at.z);
      AddLeaves(grid[j, i], stands[j, i], patch.leaves);
      built[j, i] = 1;
    }
  }

  for (const world::Landmark& landmark : own.landmarks()) {
    const auto [j, i] = square(landmark.x(), landmark.z());
    AddFaces(grid[j, i], BuildLandmark(terrain, own.stones(), landmark),
             MatrixIdentity(), WHITE);
    built[j, i] = 1;
  }
  for (const world::Terminal& terminal : own.terminals()) {
    const auto [j, i] = square(terminal.x(), terminal.z());
    AddFaces(grid[j, i], BuildTerminal(terrain, terminal), MatrixIdentity(),
             WHITE);
    built[j, i] = 1;
    mark({terminal.x(), terminal.z()}, {1.0f, 0.0f}, 2.6f, 2.6f, 0.6f);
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

  const auto model = [shader](const Mesh& mesh) {
    Model loaded = LoadModelFromMesh(mesh);
    loaded.materials[0].shader = shader;
    return loaded;
  };
  std::vector<Chunk> chunks;
  for (int j = 0; j < across; ++j) {
    for (int i = 0; i < across; ++i) {
      const float left = static_cast<float>(i) * size - terrain.half_size();
      const float top = static_cast<float>(j) * size - terrain.half_size();
      if (lamplight.Touches(
              {{left, 0.0f, top}, {left + size, 0.0f, top + size}})) {
        lamplight.Paint(grid[j, i]);
        lamplight.Paint(trim[j, i]);
      }
      const Mesh mesh = grid[j, i].Upload();
      Chunk chunk{.model = model(mesh),
                  .bark = barks[j * across + i],
                  .box = GetMeshBoundingBox(mesh),
                  .sketches = std::move(sketches[j, i]),
                  .built = built[j, i] != 0,
                  .stands = std::move(stands[j, i]),
                  .wall = std::move(walls[j * across + i])};
      if (marks[j, i].size() > 0) {
        chunk.marks = model(marks[j, i].Upload());
      }
      if (trim[j, i].size() > 0) {
        const Mesh trimming = trim[j, i].Upload();
        const BoundingBox box = GetMeshBoundingBox(trimming);
        chunk.box = {Vector3Min(chunk.box.min, box.min),
                     Vector3Max(chunk.box.max, box.max)};
        chunk.trim = model(trimming);
        chunk.trims = std::move(trims_of[j, i]);
      }
      chunks.push_back(std::move(chunk));
    }
  }
  for (auto& [cell, patch] : patches) {
    if (patch.triangles.size() == 0) {
      continue;
    }
    lamplight.Paint(patch.triangles);
    const Mesh mesh = patch.triangles.Upload();
    const auto [j, i] =
        square((static_cast<float>(cell.second) + 0.5f) * kPatch,
               (static_cast<float>(cell.first) + 0.5f) * kPatch);
    chunks[j * across + i].fine.push_back({.model = model(mesh),
                                           .box = GetMeshBoundingBox(mesh),
                                           .stands = std::move(patch.stands)});
  }
  for (const Raised& piece : town) {
    for (const HungSign& sign : piece.parts.signs) {
      Triangles hung;
      HangSign(hung, sign);
      lamplight.Paint(hung);
      const Mesh mesh = hung.Upload();
      const auto [j, i] = square(piece.at.x, piece.at.z);
      chunks[j * across + i].signs.push_back(
          {.model = model(mesh), .box = GetMeshBoundingBox(mesh)});
    }
  }
  return {.chunks = std::move(chunks), .trunks = std::move(trunks)};
}

void UnloadChunks(std::vector<Chunk>& chunks) {
  for (Chunk& chunk : chunks) {
    UnloadModel(chunk.model);
    if (chunk.marks) {
      UnloadModel(*chunk.marks);
    }
    if (chunk.trim) {
      UnloadModel(*chunk.trim);
    }
    for (const std::vector<Chunk::Patch>* patches :
         {&chunk.fine, &chunk.signs}) {
      for (const Chunk::Patch& patch : *patches) {
        UnloadModel(patch.model);
      }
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

Vector3 FocusOf(const Camera3D& camera) {
  const Vector3 ahead = Vector3Subtract(camera.target, camera.position);
  const float far = Vector3Length(ahead);
  const float reach = std::clamp(2.0f * kFocusReach - far, 0.0f, far);
  return far > 0.0f
             ? Vector3Add(camera.position, Vector3Scale(ahead, reach / far))
             : camera.position;
}

}  // namespace nanommo
