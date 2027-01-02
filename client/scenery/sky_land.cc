#include "client/scenery/sky_land.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/scenery/bark.h"
#include "client/scenery/ground_paint.h"
#include "client/scenery/paving.h"
#include "client/scenery/rocks.h"
#include "client/scenery/roots.h"
#include "client/scenery/shapes.h"
#include "client/scenery/survey.h"
#include "client/scenery/trees.h"
#include "common/content/trees.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

// Point on the edge, with its position along it in [0, 1).
struct Knot {
  Vector3 at{};
  float along = 0.0f;
};

// Corner of the top mesh, with the distance to the edge.
struct Corner {
  Vector3 at{};
  Vector3 up{};
  Vector3 color{};
  float out = 0.0f;
};

Vector3 Values(Color color) {
  return {static_cast<float>(color.r), static_cast<float>(color.g),
          static_cast<float>(color.b)};
}

Color Mixed(Vector3 values) {
  const auto channel = [](float value) {
    return static_cast<unsigned char>(
        std::lround(std::clamp(value, 0.0f, 255.0f)));
  };
  return {channel(values.x), channel(values.y), channel(values.z), 255};
}

std::vector<Knot> Knots(const std::vector<Vector3>& rim) {
  std::vector<Knot> knots;
  float total = 0.0f;
  for (std::size_t k = 0; k < rim.size(); ++k) {
    knots.push_back({.at = rim[k], .along = total});
    total += Vector3Distance(rim[k], rim[(k + 1) % rim.size()]);
  }
  for (Knot& knot : knots) {
    knot.along /= total;
  }
  return knots;
}

Vector3 AlongRim(const std::vector<Knot>& rim, float along) {
  along -= std::floor(along);
  const auto next = std::ranges::upper_bound(rim, along, {}, &Knot::along);
  const Knot& from = *(next - 1);
  const Knot& to = next == rim.end() ? rim.front() : *next;
  const float end = next == rim.end() ? 1.0f : to.along;
  return Vector3Lerp(from.at, to.at,
                     (along - from.along) / std::max(end - from.along, 1e-6f));
}

float Around(const std::vector<Vector3>& rim) {
  float total = 0.0f;
  for (std::size_t k = 0; k < rim.size(); ++k) {
    total += Vector3Distance(rim[k], rim[(k + 1) % rim.size()]);
  }
  return total;
}

// Triangles between two rings with different numbers of knots, as a zipper.
template <typename Paint>
void Join(std::vector<Face>& faces, const std::vector<Knot>& above,
          const std::vector<Knot>& below, Vector3 core, const Paint& paint) {
  const auto at = [](const std::vector<Knot>& ring, std::size_t k) {
    return ring[k % ring.size()].at;
  };
  const auto along = [](const std::vector<Knot>& ring, std::size_t k) {
    const std::size_t turns = k / ring.size();
    return ring[k % ring.size()].along + static_cast<float>(turns);
  };
  const auto add = [&](Vector3 a, Vector3 b, Vector3 c) {
    const Vector3 middle =
        Vector3Scale(Vector3Add(Vector3Add(a, b), c), 1.0f / 3.0f);
    const Vector3 inside{std::lerp(middle.x, core.x, 0.3f), middle.y + 1.5f,
                         std::lerp(middle.z, core.z, 0.3f)};
    AddFacing(faces, a, b, c, inside, paint(middle));
  };
  std::size_t i = 0;
  std::size_t j = 0;
  while (i < above.size() || j < below.size()) {
    const bool upper =
        j >= below.size() ||
        (i < above.size() && along(above, i + 1) <= along(below, j + 1));
    if (upper) {
      add(at(above, i), at(above, i + 1), at(below, j));
      ++i;
    } else {
      add(at(above, i), at(below, j + 1), at(below, j));
      ++j;
    }
  }
}

// Tapered, leaning rock with its top inside the island.
void AddCrag(std::vector<Face>& faces, Vector3 top, Vector3 tip, float radius,
             uint32_t seed, const auto& paint) {
  constexpr int kSides = 7;
  constexpr std::array<float, 5> kDown = {0.0f, 0.28f, 0.52f, 0.76f, 0.92f};
  constexpr std::array<float, 5> kWide = {1.0f, 0.86f, 0.6f, 0.38f, 0.17f};
  std::vector<std::vector<Knot>> rings;
  for (std::size_t r = 0; r < kDown.size(); ++r) {
    const Vector3 middle = Vector3Lerp(top, tip, kDown[r]);
    const int row = static_cast<int>(r);
    std::vector<Knot> ring;
    for (int k = 0; k < kSides; ++k) {
      const float along = static_cast<float>(k) / kSides;
      const float turn =
          2.0f * PI * (along + 0.09f * (Roll(seed, 10 * row + k, 0) - 0.5f));
      const float out =
          radius * kWide[r] * (0.72f + 0.5f * Roll(seed, 10 * row + k, 1));
      ring.push_back(
          {.at = {middle.x + out * std::cos(turn),
                  middle.y +
                      0.16f * radius * (Roll(seed, 10 * row + k, 2) - 0.5f),
                  middle.z + out * std::sin(turn)},
           .along = along});
    }
    rings.push_back(std::move(ring));
  }
  rings.push_back({{.at = tip, .along = 0.0f}});
  for (std::size_t r = 1; r < rings.size(); ++r) {
    Join(faces, rings[r - 1], rings[r], Vector3Lerp(top, tip, 0.5f), paint);
  }
}

// Hangs from the earth below the turf, thinner towards its end.
void AddRoot(std::vector<Face>& faces, Vector3 from, Vector2 outward,
             float length, float half, uint32_t seed, Color color) {
  constexpr int kJoints = 6;
  Vector3 at = from;
  for (int k = 0; k < kJoints; ++k) {
    const float step = length / kJoints * (0.7f + 0.6f * Roll(seed, k, 1));
    // Out over the ledge first, and then down.
    const float out = k == 0 ? 0.35f : 0.22f * (Roll(seed, k, 2) - 0.62f);
    const float aside = 0.5f * (Roll(seed, k, 3) - 0.5f);
    const Vector3 to{at.x + out * outward.x - aside * outward.y, at.y - step,
                     at.z + out * outward.y + aside * outward.x};
    AddBar(faces, at, to, half, Shade(color, 0.85f + 0.3f * Roll(seed, k, 4)));
    at = to;
    half *= 0.72f;
  }
}

}  // namespace

float BobOf(const SkyIsland& island, float seconds) {
  if (island.bob <= 0.0f) {
    return 0.0f;
  }
  const float period = 26.0f + 2.0f * static_cast<float>(island.seed % 7);
  return island.bob * std::sin(2.0f * PI * seconds / period +
                               static_cast<float>(island.seed));
}

void AddSkyTop(Triangles& triangles, const SkyIslands& sky, int island,
               const Soil& soil, std::vector<Vector3>& rim) {
  const Terrain& ground = sky.ground();
  const SkyIsland& of = sky.islands()[island];
  const Place from = ground.corner();
  const int last = ground.cells();
  const auto cell = [&](float past) {
    return std::clamp(static_cast<int>(std::floor(past / Terrain::kCell)), 0,
                      last - 1);
  };
  const auto corner = [&](int i, int j) {
    const Place at = ground.CornerAt(i, j);
    return Corner{.at = {at.x, ground.Corner(i, j), at.z},
                  .up = soil.CornerUp(i, j),
                  .color = Values(soil.CornerColor(i, j)),
                  .out = ground.OutAt(i, j)};
  };
  const auto add = [&](const std::array<Corner, 3>& of_face, uint32_t hash) {
    const Vector3 flat =
        FaceNormal(of_face[0].at, of_face[1].at, of_face[2].at);
    const float shade =
        0.975f + 0.05f * static_cast<float>(hash & 0xff) / 255.0f;
    std::array<Vector3, 3> at;
    std::array<Vector3, 3> normals;
    std::array<Color, 3> colors;
    for (std::size_t k = 0; k < 3; ++k) {
      at[k] = of_face[k].at;
      normals[k] =
          Vector3Normalize(Vector3Lerp(flat, of_face[k].up, kGroundSmooth));
      colors[k] = Mixed(Vector3Scale(of_face[k].color, shade));
    }
    triangles.Add(at, normals, colors);
  };
  std::vector<Vector3> edge;
  const auto clip = [&](const std::array<Corner, 3>& whole, uint32_t hash) {
    // Sutherland-Hodgman against the edge.
    std::vector<Corner> kept;
    for (std::size_t k = 0; k < 3; ++k) {
      const Corner& from = whole[k];
      const Corner& to = whole[(k + 1) % 3];
      if (from.out <= 0.0f) {
        kept.push_back(from);
      }
      if ((from.out <= 0.0f) != (to.out <= 0.0f)) {
        const float share = from.out / (from.out - to.out);
        kept.push_back({.at = Vector3Lerp(from.at, to.at, share),
                        .up = Vector3Lerp(from.up, to.up, share),
                        .color = Vector3Lerp(from.color, to.color, share)});
        edge.push_back(kept.back().at);
      }
    }
    for (std::size_t k = 2; k < kept.size(); ++k) {
      add({kept[0], kept[k - 1], kept[k]}, hash);
    }
  };
  const float reach = of.reach();
  const int bottom = cell(of.z + reach - from.z);
  const int right = cell(of.x + reach - from.x);
  for (int j = cell(of.z - reach - from.z); j <= bottom; ++j) {
    for (int i = cell(of.x - reach - from.x); i <= right; ++i) {
      clip({corner(i, j), corner(i + 1, j + 1), corner(i + 1, j)},
           Hash(of.seed, 2 * i, j));
      clip({corner(i, j), corner(i, j + 1), corner(i + 1, j + 1)},
           Hash(of.seed, 2 * i + 1, j));
    }
  }
  // The outline is star-shaped around the center. See SkyIslands::Out().
  std::ranges::sort(edge, {}, [&](Vector3 at) {
    return std::atan2(at.z - of.z, at.x - of.x);
  });
  for (const Vector3& at : edge) {
    if (rim.empty() || Vector3Distance(rim.back(), at) > 0.05f) {
      rim.push_back(at);
    }
  }
  if (rim.size() > 1 && Vector3Distance(rim.front(), rim.back()) <= 0.05f) {
    rim.pop_back();
  }
}

std::vector<Face> SkyUnderside(const SkyIslands& sky, int island,
                               const std::vector<Vector3>& rim,
                               const Look& look, const Stones& stones) {
  const SkyIsland& of = sky.islands()[island];
  const std::vector<SkySpur>& spurs = sky.spurs(island);
  const Vector3 tip{spurs[0].at.x, of.height - spurs[0].length, spurs[0].at.z};
  const uint32_t seed = of.seed + 700;
  const std::vector<Knot> edge = Knots(rim);
  const float around = Around(rim);
  const Vector3 grass = Values(LevelColor(look));
  const Vector3 earth = Values(Color{98, 70, 46, 255});
  const Vector3 rock = Values(stones.color);
  const auto grain = [&](Vector3 at) {
    const auto [x, z] = sky.ground().Local(at.x, at.z);
    return 0.92f + 0.16f * Roll(seed, static_cast<int>(x * 7.0f),
                                static_cast<int>(z * 7.0f + at.y * 5.0f));
  };
  const auto fractal = [&](uint32_t salt, Vector3 at, float wide) {
    const auto [x, z] = sky.ground().Local(at.x, at.z);
    return Fractal(seed + salt, x / wide, z / wide, 2);
  };
  const auto turf = [&](Vector3 at) {
    return Mixed(Vector3Scale(grass, 0.86f * grain(at)));
  };
  const auto soil = [&](Vector3 at) {
    return Mixed(Vector3Scale(earth, grain(at)));
  };
  // Layers that dip a little to one side.
  const auto stone = [&](Vector3 at) {
    const float down = of.height - at.y;
    const float layer =
        std::floor((down + 0.09f * (at.x - of.x) - 0.06f * (at.z - of.z) +
                    1.1f * fractal(1, at, 7.0f)) /
                   2.6f);
    // A darker rock in the lower part, with an uneven border.
    const float border = of.deep * (0.36f + 0.22f * fractal(6, at, 9.0f));
    const float lower = std::clamp((down - border) / 0.8f, 0.0f, 1.0f);
    const float shade =
        (0.82f + 0.3f * Roll(seed, static_cast<int>(layer), 7)) *
        std::lerp(1.0f, 0.5f, lower);
    const float moss =
        std::clamp(1.0f - down / 9.0f, 0.0f, 1.0f) *
        std::clamp(0.2f + 1.8f * fractal(2, at, 5.0f), 0.0f, 0.6f);
    return Mixed(Vector3Lerp(Vector3Scale(rock, shade * grain(at)),
                             Vector3Scale(grass, 0.7f), moss));
  };

  // Rings from the edge to the tip. `in` is the share of the way to the tip,
  // `down` is meters below the edge or -1 for SkyIslands::Depth().
  struct Row {
    float in;
    float down;
    float facet;
    float rough;
  };
  constexpr std::array<Row, 14> kRows = {{
      {-0.012f, 0.35f, 1.1f, 0.25f},
      {0.004f, 0.85f, 1.3f, 0.45f},
      {0.022f, 1.7f, 1.9f, 0.4f},
      {-0.006f, 2.3f, 2.2f, 0.6f},
      {0.03f, -1.0f, 2.4f, 0.9f},
      {0.09f, -1.0f, 2.5f, 1.1f},
      {0.17f, -1.0f, 2.6f, 1.3f},
      {0.27f, -1.0f, 2.7f, 1.4f},
      {0.38f, -1.0f, 2.7f, 1.4f},
      {0.5f, -1.0f, 2.6f, 1.3f},
      {0.62f, -1.0f, 2.4f, 1.2f},
      {0.74f, -1.0f, 2.2f, 1.0f},
      {0.85f, -1.0f, 1.9f, 0.8f},
      {0.94f, -1.0f, 1.5f, 0.5f},
  }};
  // Ribs from the edge to the tip, cut into uneven ledges.
  const auto carved = [&](Vector3 from, float in, Vector3 at) {
    constexpr float kLedge = 3.6f;
    const float ribs = std::min(0.16f * of.deep, 5.5f) *
                       fractal(5, from, 5.0f) *
                       std::sin(PI * std::clamp(in, 0.0f, 1.0f));
    const float depth = sky.Depth(island, at.x, at.z) + ribs;
    const float ledge = depth / kLedge + 0.1f * (at.x - of.x) / kLedge;
    const float share =
        std::clamp((ledge - std::floor(ledge)) * 2.2f - 0.9f, 0.0f, 1.0f);
    const float cut =
        kLedge * (std::floor(ledge) + share) - 0.1f * (at.x - of.x);
    return std::lerp(depth, cut, 0.55f);
  };
  std::vector<Face> faces;
  std::vector<Knot> above = edge;
  for (std::size_t r = 0; r < kRows.size(); ++r) {
    const Row& row = kRows[r];
    const int nth = static_cast<int>(r);
    const int count =
        std::max(5, static_cast<int>(around * (1.0f - row.in) / row.facet));
    const float phase = Roll(seed, nth, 1) / static_cast<float>(count);
    std::vector<Knot> ring;
    for (int k = 0; k < count; ++k) {
      const auto roll = [&](int die) { return Roll(seed + nth, k, die); };
      const float along = (static_cast<float>(k) + 0.55f * (roll(2) - 0.5f)) /
                              static_cast<float>(count) +
                          phase;
      const Vector3 from = AlongRim(edge, along);
      const float in =
          row.in + 0.05f * (roll(3) - 0.5f) * (row.down < 0.0f ? 1.0f : 0.25f);
      Vector3 at{std::lerp(from.x, tip.x, in), from.y,
                 std::lerp(from.z, tip.z, in)};
      const float rough = row.rough * (roll(4) - 0.5f);
      at.y = row.down >= 0.0f
                 ? from.y - row.down + rough
                 : std::min(of.height - carved(from, in, at) + rough,
                            from.y - 2.6f);
      ring.push_back({.at = at, .along = along});
    }
    Join(faces, above, ring, tip, [&](Vector3 at) {
      return r < 2 ? turf(at) : r == 2 ? soil(at) : stone(at);
    });
    above = std::move(ring);
  }
  Join(faces, above, {{.at = tip, .along = 0.0f}}, tip, stone);

  for (std::size_t s = 1; s < spurs.size(); ++s) {
    const SkySpur& spur = spurs[s];
    const auto roll = [&](int die) {
      return Roll(seed + 50, static_cast<int>(s), die);
    };
    const float depth = sky.Depth(island, spur.at.x, spur.at.z);
    // Leans away from the center.
    const float lean = 0.12f + 0.12f * roll(0);
    const Vector3 end{spur.at.x + lean * (spur.at.x - tip.x),
                      of.height - depth - (0.12f + 0.2f * roll(1)) * of.deep,
                      spur.at.z + lean * (spur.at.z - tip.z)};
    const Vector3 top{spur.at.x, of.height - 0.62f * depth, spur.at.z};
    AddCrag(faces, top, end, (0.42f + 0.16f * roll(2)) * spur.radius,
            seed + 60 + static_cast<uint32_t>(s), stone);
  }

  // Every fourth one is a thick root that hangs far down.
  const int roots = static_cast<int>(around / 4.5f);
  for (int k = 0; k < roots; ++k) {
    const auto roll = [&](int die) { return Roll(seed + 80, k, die); };
    const Vector3 from = AlongRim(
        edge, (static_cast<float>(k) + roll(0)) / static_cast<float>(roots));
    const Vector2 outward = Vector2Normalize({from.x - of.x, from.z - of.z});
    AddRoot(
        faces,
        {from.x - 0.3f * outward.x, from.y - 1.0f, from.z - 0.3f * outward.y},
        outward,
        k % 4 == 0 ? of.deep * (0.2f + 0.2f * roll(1))
                   : 2.0f + 4.0f * roll(1) * roll(1),
        k % 4 == 0 ? 0.24f + 0.1f * roll(2) : 0.07f + 0.09f * roll(2),
        seed + 90 + static_cast<uint32_t>(k), {112, 82, 56, 255});
  }

  // Loose rocks near the edge.
  const int loose = static_cast<int>(of.across / 11.0f);
  for (int k = 0; k < loose; ++k) {
    const auto roll = [&](int die) { return Roll(seed + 85, k, die); };
    const Vector3 from = AlongRim(edge, roll(0));
    const Vector2 outward = Vector2Normalize({from.x - of.x, from.z - of.z});
    const float size = 1.1f + 2.4f * roll(1) * roll(1);
    const float out = size + 1.5f + 4.5f * roll(2);
    const Vector3 at{from.x + out * outward.x,
                     from.y - 3.0f - 0.4f * of.deep * roll(3),
                     from.z + out * outward.y};
    for (const Face& face :
         GrowRock(seed + 95 + static_cast<uint32_t>(k), size, stones)) {
      faces.push_back({.a = Vector3Add(face.a, at),
                       .b = Vector3Add(face.b, at),
                       .c = Vector3Add(face.c, at),
                       .color = face.color});
    }
  }
  return faces;
}

SkyLand::SkyLand(ProgramPool& programs, const SkyIslands& sky, const Look& look,
                 const world::Land& own, const world::Biome& biome,
                 Shader shader)
    : sky_(sky) {
  const Terrain& ground = sky.ground();
  const world::Land none;
  constexpr int kNowhere = -1;
  const Survey survey(ground, none, kNowhere);
  const GroundPaint paint(ground, look, biome, survey);
  const Soil soil(ground, paint, Paved(none), EarthOf(look));
  const Stones stones = StonesOf(own.stones());
  std::vector<Leafage> leafage;
  for (int k = 0; k < std::ssize(sky.islands()); ++k) {
    Triangles triangles;
    std::vector<Face> leaves;
    for (const Tree& tree : ground.trees()) {
      if (sky.At(tree.x, tree.z) != k) {
        continue;
      }
      GrownTree grown = GrowWildTree(
          tree.wild < 0 ? Filled(world::Wild()) : own.wild(tree.wild), tree,
          ground);
      leafage.push_back(LeafageOf(grown, look.trees));
      const Vector3 at{tree.x, 0.0f, tree.z};
      const int first = triangles.size();
      AddFaces(triangles, TakeBark(grown.faces), MatrixIdentity(), look.trees);
      Blend(triangles, first, at, grown.butt, Bed(at, grown.butt), soil);
      leaves.insert(leaves.end(), grown.faces.begin(), grown.faces.end());
    }
    const int bark = triangles.size();
    AddFaces(triangles, leaves, MatrixIdentity(), look.trees);
    std::vector<Vector3> rim;
    AddSkyTop(triangles, sky, k, soil, rim);
    AddFaces(triangles, SkyUnderside(sky, k, rim, look, stones),
             MatrixIdentity(), WHITE);
    for (const Rock& rock : ground.rocks()) {
      if (sky.At(rock.x, rock.z) != k) {
        continue;
      }
      const int first = triangles.size();
      AddFaces(triangles, GrowRock(rock.seed, rock.size, stones),
               RockTransform(rock, ground), WHITE);
      BlendRock(triangles, first, rock.size, 0.0f, stones, soil);
    }
    const Mesh mesh = triangles.Upload();
    Island island{.model = LoadModelFromMesh(mesh),
                  .box = GetMeshBoundingBox(mesh),
                  .triangles = triangles.size(),
                  .bark = bark};
    island.model.materials[0].shader = shader;
    FreeCopies(&island.model.meshes[0]);
    islands_.push_back(island);
  }
  foliage_ = std::make_unique<Foliage>(programs, leafage);
  if (!biome.plants().empty()) {
    undergrowth_ = std::make_unique<Undergrowth>(programs, ground, survey,
                                                 biome, world::Land());
  }
  if (biome.turf().cover() > 0.0f) {
    grass_ = std::make_unique<Grass>(programs, ground, paint, biome.turf(),
                                     none, kNowhere);
  }
  if (std::ranges::any_of(sky.islands(), [](const SkyIsland& island) {
        return island.bob > 0.0f;
      })) {
    const auto lift = [this](float x, float z) { return LiftAt(x, z); };
    foliage_->set_lift(lift);
    if (undergrowth_) {
      undergrowth_->set_lift(lift);
    }
    if (grass_) {
      grass_->set_lift(lift);
    }
  }
}

void SkyLand::Update(float seconds, const Breeze& breeze, Vector2 middle,
                     std::span<const Foot> feet) {
  clock_ += seconds;
  foliage_->set_breeze(breeze);
  if (undergrowth_) {
    undergrowth_->Update(seconds, breeze);
  }
  if (grass_) {
    grass_->Update(seconds, breeze, middle, feet);
  }
}

float SkyLand::LiftAt(float x, float z) const {
  const std::vector<SkyIsland>& islands = sky_.islands();
  const auto nearest =
      std::ranges::min_element(islands, {}, [&](const SkyIsland& island) {
        return std::hypot(island.x - x, island.z - z);
      });
  return Lift(static_cast<int>(nearest - islands.begin()));
}

float SkyLand::Carry(Vector3 at) const {
  // Meters.
  constexpr float kFades = 3.0f;
  constexpr float kEnds = 20.0f;
  // Level of the turf at the edge, under SkyIsland::height.
  constexpr float kRim = 0.9f;
  float lifts = 0.0f;
  float weights = 0.0f;
  for (int k = 0; k < std::ssize(sky_.islands()); ++k) {
    const float out = sky_.Out(k, at.x, at.z);
    const float rim = sky_.islands()[k].height - kRim;
    const float top = out <= 0.0f ? sky_.Top(at.x, at.z).value_or(rim) : rim;
    const float under =
        out <= 0.0f ? sky_.Underside(at.x, at.z).value_or(rim) : rim;
    const float away = std::hypot(std::max(out, 0.0f),
                                  std::max({at.y - top, under - at.y, 0.0f}));
    const float gone =
        std::clamp((away - kFades) / (kEnds - kFades), 0.0f, 1.0f);
    const float share = 1.0f - gone * gone * (3.0f - 2.0f * gone);
    // By inverse distance, which blends from one island to the next.
    const float weight = 1.0f / (away * away + 1e-4f);
    lifts += weight * share * Lift(k);
    weights += weight;
  }
  return lifts / weights;
}

std::vector<float> SkyLand::Lifts() const {
  std::vector<float> lifts;
  lifts.reserve(sky_.islands().size());
  for (int k = 0; k < std::ssize(sky_.islands()); ++k) {
    lifts.push_back(Lift(k));
  }
  return lifts;
}

// UnloadModel leaves the shader alone.
SkyLand::~SkyLand() {
  for (const Island& island : islands_) {
    UnloadModel(island.model);
  }
}

}  // namespace nanommo
