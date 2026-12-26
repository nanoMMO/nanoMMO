#include "client/scenery/canyons.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <numbers>
#include <utility>
#include <vector>

#include <raymath.h>

#include "client/figures/emblems.h"
#include "client/scenery/shapes.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// In meters, from a column's middle to its corners, and half way to a
// neighbor's middle over the cosine of 30 degrees.
constexpr float kColumn = 1.12f;
constexpr float kApart = 1.08f;
// Meters into the rock. The stubs stand in front of the wall.
constexpr float kDeep = 7.5f;
constexpr float kStubs = -0.35f;
constexpr float kFront = 0.15f;
// Up to here a column has its whole sides, for a view with its neighbors cut.
constexpr float kWhole = 2.4f;
// How far down a gap between two columns shows.
constexpr float kGap = 0.4f;

// The steps to a column's neighbors, in the order of its sides.
constexpr std::array<std::pair<int, int>, 6> kNeighbours = {
    {{1, 0}, {0, 1}, {-1, 1}, {-1, 0}, {0, -1}, {1, -1}}};

struct Column {
  float height = 0.0f;
  // Meters into the rock.
  float out = 0.0f;
  // Of the top, in meters a meter.
  Vector2 slope{};

  float At(Vector2 off) const {
    return height + slope.x * off.x + slope.y * off.y;
  }
};

Vector2 Middle(const Terrain& terrain, int q, int r) {
  const float across = kApart * std::numbers::sqrt3_v<float>;
  const auto [x, z] = terrain.InWorld(
      {.x = across * (static_cast<float>(q) + 0.5f * static_cast<float>(r)),
       .z = 1.5f * kApart * static_cast<float>(r)});
  return {x, z};
}

Column Grown(const Terrain& terrain, const world::Canyons& canyons, Vector2 at,
             float out, uint32_t roll) {
  const float lean = kTurn * Roll(roll, 0, 1);
  const float steep = 0.5f * Roll(roll, 0, 2);
  Column column{.out = out,
                .slope = {steep * std::cos(lean), steep * std::sin(lean)}};
  if (out < kFront) {
    column.height = canyons.floor() + 0.2f + 1.3f * Roll(roll, 0, 3);
    return column;
  }
  const float ground = std::max(terrain.Height(at.x, at.y), canyons.top());
  const auto [x, z] = terrain.Local(at.x, at.y);
  const float steps = 1.6f * Noise(terrain.seed() + 5330, x / 5.0f, z / 5.0f);
  // The first row is lower, and few stand out against the sky.
  const float back = std::min(out / 3.0f, 1.0f);
  const float spire = Roll(roll, 0, 4) < 0.05f ? 4.0f * Roll(roll, 0, 5) : 0.0f;
  column.height = ground - 3.2f * (1.0f - back) + steps +
                  2.4f * (Roll(roll, 0, 3) - 0.35f) + spire;
  return column;
}

Color Glassy(Color color, float shade) {
  Color glass = Shade(color, shade);
  glass.a = kGlass;
  return glass;
}

// Round a court, in radians clockwise from north.
Vector3 OnRing(const world::Canyons::Court& court, float radius, float angle,
               float y) {
  return {court.x() + radius * std::sin(angle), y,
          court.z() - radius * std::cos(angle)};
}

// The walls stand on the rock at the edge of a court, in the place of the first
// columns, since players walk up to that edge.
//
//      court  |  wall   | room |  columns
//             |-kThick--|-kRoom-|
constexpr float kWallTall = 5.4f;
constexpr float kThick = 1.1f;
constexpr float kRoom = 1.2f;
constexpr float kArchTall = 10.5f;
constexpr float kPost = 1.3f;
// Of the middle of a post, over the edge of the court and past the side of the
// way through it.
constexpr float kPostOut = kPost - 0.1f;
constexpr float kPostAside = kPost + 0.4f;

struct Masons {
  std::vector<CanyonPiece>& pieces;
  const world::Canyons::Court& court;
  float floor;
  uint32_t seed;

  std::vector<Face>& At(float angle) {
    pieces.push_back({.at = OnRing(court, court.radius(), angle, floor)});
    return pieces.back().faces;
  }
};

// Courses of blocks along a chord, with a merlon on each second length.
void AddWall(Masons& masons, float from, float to) {
  constexpr float kLength = 1.7f;
  constexpr int kCourses = 5;
  const float radius = masons.court.radius();
  // As deep as the relief. The camera looks through the wall from behind.
  constexpr float kFace = 0.12f;
  const int count = std::max(
      1, static_cast<int>(std::lround((to - from) * radius / kLength)));
  const Color stone = ColorOf(masons.court.stone());
  for (int k = 0; k < count; ++k) {
    const float step = (to - from) / static_cast<float>(count);
    const float middle = from + step * (static_cast<float>(k) + 0.5f);
    std::vector<Face>& faces = masons.At(middle);
    const Vector3 at =
        OnRing(masons.court, radius + kThick / 2.0f, middle, masons.floor);
    // The front is toward the middle of the court.
    const Frame frame = FrameAt(at, middle + std::numbers::pi_v<float>);
    const float half = step * (radius + kThick / 2.0f) / 2.0f + 0.04f;
    const int block = 100 * static_cast<int>(1000.0f * middle);
    for (int course = 0; course < kCourses; ++course) {
      const float low = kWallTall * static_cast<float>(course) / kCourses;
      const float high = kWallTall * static_cast<float>(course + 1) / kCourses;
      const float proud = 0.1f * Roll(masons.seed, block + course, 0);
      const float joint =
          half * (0.2f + 0.6f * Roll(masons.seed, block + course, 1));
      AddBox(faces, frame, {-half, low, kThick / 2.0f - kFace},
             {joint, high, kThick / 2.0f + proud},
             Stone(stone, masons.seed, block + 2 * course));
      AddBox(faces, frame, {joint, low, kThick / 2.0f - kFace},
             {half, high, kThick / 2.0f + 0.1f - proud},
             Stone(stone, masons.seed, block + 2 * course + 1));
    }
    AddBox(faces, frame, {-half, kWallTall, -kThick / 2.0f - 0.1f},
           {half, kWallTall + 0.25f, kThick / 2.0f + 0.22f},
           Shade(stone, 1.1f));
    if (k % 2 == 0) {
      AddBox(faces, frame, {-0.8f * half, kWallTall + 0.25f, -0.1f},
             {0.8f * half, kWallTall + 1.35f, kThick / 2.0f + 0.12f},
             Stone(stone, masons.seed, block + 40));
    }
  }
}

// Two posts and the arch between them, over the way into the court.
void AddArch(Masons& masons, const Gateway& gateway) {
  constexpr int kStones = 13;
  constexpr float kBlock = 1.5f;
  const Color stone = ColorOf(masons.court.stone());
  const float radius = masons.court.radius() + kPostOut;
  const float wide = gateway.half + kPostAside / radius;
  std::vector<Face>& faces = masons.At(gateway.middle);
  const Frame frame = FrameAt(OnRing(masons.court, radius * std::cos(wide),
                                     gateway.middle, masons.floor),
                              gateway.middle + std::numbers::pi_v<float>);
  const float half = radius * std::sin(wide);
  const int block = static_cast<int>(7000.0f * gateway.middle);
  for (const float side : {-1.0f, 1.0f}) {
    for (int course = 0; course < 7; ++course) {
      const float low = kArchTall * 0.72f * static_cast<float>(course) / 7.0f;
      const float high =
          kArchTall * 0.72f * static_cast<float>(course + 1) / 7.0f;
      const float post = kPost + 0.08f * Roll(masons.seed, block + course, 2);
      AddBox(faces, frame, {side * half - post, low, -post},
             {side * half + post, high, post},
             Stone(stone, masons.seed, block + course));
    }
    AddBox(
        faces, frame,
        {side * half - kPost - 0.25f, 0.72f * kArchTall, -kPost - 0.25f},
        {side * half + kPost + 0.25f, 0.72f * kArchTall + 0.5f, kPost + 0.25f},
        Shade(stone, 1.12f));
  }
  // The blocks of the arch, as wedges between two ellipses.
  const auto on = [&](float share, float grown, float ahead) {
    const float angle = std::numbers::pi_v<float> * share;
    return frame.At(-(half + grown) * std::cos(angle),
                    0.72f * kArchTall + 0.5f +
                        (0.24f * kArchTall + grown) * std::sin(angle),
                    ahead);
  };
  for (int k = 0; k < kStones; ++k) {
    const float a = static_cast<float>(k) / kStones;
    const float b = static_cast<float>(k + 1) / kStones;
    const float proud = k == kStones / 2 ? 0.25f : 0.0f;
    const float deep = kBlock / 2.0f + proud;
    AddSolid(faces,
             {on(a, 0.0f, -deep), on(b, 0.0f, -deep), on(b, 0.0f, deep),
              on(a, 0.0f, deep)},
             {on(a, kBlock + proud, -deep), on(b, kBlock + proud, -deep),
              on(b, kBlock + proud, deep), on(a, kBlock + proud, deep)},
             Stone(stone, masons.seed, block + 60 + k), Shade(stone, 1.08f));
  }
}

// Rings of flags and the emblem, over the level ground of the court.
void AddFloor(Masons& masons) {
  constexpr float kOver = 0.04f;
  constexpr int kSides = 40;
  constexpr float kMedallion = 6.5f;
  const Color cloth = Shade(ColorOf(masons.court.cloth()), 0.62f);
  const Color stone = ColorOf(masons.court.stone());
  std::vector<Face> faces;
  const auto ring = [&](float inner, float outer, float up, auto&& dye) {
    for (int k = 0; k < kSides; ++k) {
      const float a = kTurn * static_cast<float>(k) / kSides;
      const float b = kTurn * static_cast<float>(k + 1) / kSides;
      const float y = masons.floor + up;
      const Vector3 under{masons.court.x(), y - 1.0f, masons.court.z()};
      const Vector3 out_a = OnRing(masons.court, outer, a, y);
      const Vector3 out_b = OnRing(masons.court, outer, b, y);
      const Vector3 in_a = OnRing(masons.court, inner, a, y);
      const Vector3 in_b = OnRing(masons.court, inner, b, y);
      AddFacing(faces, out_a, out_b, in_b, under, dye(k));
      AddFacing(faces, out_a, in_b, in_a, under, dye(k));
    }
  };
  ring(0.0f, kMedallion, kOver, [&](int) { return cloth; });
  ring(kMedallion, kMedallion + 0.8f, kOver,
       [&](int k) { return Stone(stone, masons.seed + 3, k); });
  ring(kMedallion + 0.8f, kMedallion + 2.6f, kOver,
       [&](int k) { return Shade(Stone(stone, masons.seed + 4, k), 0.72f); });
  ring(kMedallion + 2.6f, kMedallion + 3.0f, kOver, [&](int) { return cloth; });
  // Up is toward the back of the court, as its front gate leads to the middle
  // of the land.
  const Vector2 up =
      Vector2Normalize({masons.court.x() + 1e-3f, masons.court.z()});
  const auto laid = [&](Vector2 point) {
    const float size = 0.74f * kMedallion;
    return Vector3{masons.court.x() + size * (point.y * up.x - point.x * up.y),
                   masons.floor + 2.0f * kOver,
                   masons.court.z() + size * (point.y * up.y + point.x * up.x)};
  };
  const Color ink = EmblemInk(cloth);
  TraceEmblem(masons.court.emblem(),
              [&](Vector2 a, Vector2 b, Vector2 c, Vector2 d) {
                const Vector3 under{masons.court.x(), masons.floor - 1.0f,
                                    masons.court.z()};
                AddFacing(faces, laid(a), laid(b), laid(c), under, ink);
                AddFacing(faces, laid(a), laid(c), laid(d), under, ink);
              });
  masons.pieces.push_back(
      {.at = {masons.court.x(), masons.floor, masons.court.z()},
       .faces = std::move(faces)});
}

// The arcs of wall between the gateways, from one angle on to a larger one.
// Each ends inside a post.
std::vector<std::pair<float, float>> ArcsBetween(
    const std::vector<Gateway>& gateways, float radius) {
  std::vector<std::pair<float, float>> arcs;
  for (std::size_t k = 0; k < gateways.size(); ++k) {
    const Gateway& next = gateways[(k + 1) % gateways.size()];
    const float from =
        gateways[k].middle + gateways[k].half + kPostAside / radius;
    float to = next.middle - next.half - kPostAside / radius;
    while (to <= from) {
      to += kTurn;
    }
    arcs.emplace_back(from, to);
  }
  if (arcs.empty()) {
    arcs.emplace_back(0.0f, kTurn);
  }
  return arcs;
}

// Of a flag, at the middle of its rod.
struct Hanging {
  float angle = 0.0f;
  Frame frame;
  float drop = 0.0f;
  bool on_wall = false;
};

std::vector<Hanging> HangingsOf(const world::Canyons::Court& court, float floor,
                                const std::vector<Gateway>& gateways) {
  constexpr float kInArch = 3.6f;
  constexpr float kOnWall = 6.2f;
  constexpr float kApartOnWall = 13.0f;
  std::vector<Hanging> hangings;
  const auto hang = [&](float angle, float radius, float up, float drop,
                        bool on_wall) {
    hangings.push_back(
        {.angle = angle,
         .frame = FrameAt(OnRing(court, radius, angle, floor + up),
                          angle + std::numbers::pi_v<float>),
         .drop = drop,
         .on_wall = on_wall});
  };
  for (const Gateway& gateway : gateways) {
    hang(gateway.middle,
         (court.radius() + kPostOut) * std::cos(gateway.half) - 0.9f,
         0.96f * kArchTall + 0.4f, kInArch, false);
  }
  for (const auto& [from, to] : ArcsBetween(gateways, court.radius())) {
    const int count =
        static_cast<int>((to - from) * court.radius() / kApartOnWall);
    for (int k = 0; k < count; ++k) {
      hang(from + (to - from) * (static_cast<float>(k) + 0.5f) /
                      static_cast<float>(count),
           court.radius() - 0.8f, kWallTall + 3.4f, kOnWall, true);
    }
  }
  return hangings;
}

// A rod with a knob at each end, on two poles behind the battlements where it's
// on the wall and on two hooks where it's in an arch.
void AddRod(Masons& masons, const Hanging& hanging) {
  constexpr Color kIron{58, 54, 52, 255};
  constexpr Color kBrass{214, 176, 74, 255};
  std::vector<Face>& faces = masons.At(hanging.angle);
  const Frame& frame = hanging.frame;
  const float half = kFlagHalf * hanging.drop + 0.15f;
  AddBar(faces, frame.At(-half, 0.0f, 0.0f), frame.At(half, 0.0f, 0.0f), 0.05f,
         kIron);
  for (const float side : {-1.0f, 1.0f}) {
    AddKnob(faces, frame.At(side * (half + 0.05f), 0.0f, 0.0f), 0.12f, kBrass);
    const float x = side * 0.8f * half;
    if (hanging.on_wall) {
      const float down = frame.origin.y - masons.floor - kWallTall;
      AddBar(faces, frame.At(x, -down, -1.05f), frame.At(x, 0.35f, -1.05f),
             0.07f, kIron);
      AddBar(faces, frame.At(x, 0.0f, -1.05f), frame.At(x, 0.0f, 0.0f), 0.04f,
             kIron);
    } else {
      AddBar(faces, frame.At(x, 0.0f, 0.0f), frame.At(x, 1.2f, -0.5f), 0.04f,
             kIron);
    }
  }
}

struct Circle {
  Vector2 middle{};
  float radius = 0.0f;
};

// Where the walls and the posts of the bases stand in place of columns.
std::vector<Circle> BuiltOver(const Terrain& terrain,
                              const world::Canyons& canyons) {
  std::vector<Circle> built;
  for (const world::Canyons::Court& court : canyons.courts()) {
    if (court.emblem() == factions::EMBLEM_NONE) {
      continue;
    }
    built.push_back({.middle = {court.x(), court.z()},
                     .radius = court.radius() + kThick + kRoom});
    const float radius = court.radius() + kPostOut;
    for (const Gateway& gateway : GatewaysOf(terrain, court)) {
      for (const float side : {-1.0f, 1.0f}) {
        const Vector3 post = OnRing(
            court, radius,
            gateway.middle + side * (gateway.half + kPostAside / radius), 0.0f);
        built.push_back({.middle = {post.x, post.z}, .radius = kPost + kRoom});
      }
    }
  }
  return built;
}

}  // namespace

std::vector<CanyonPiece> CanyonColumns(const Terrain& terrain,
                                       const world::Canyons& canyons) {
  const std::vector<Circle> built = BuiltOver(terrain, canyons);
  std::map<std::pair<int, int>, Column> columns;
  const float across = kApart * std::numbers::sqrt3_v<float>;
  const int rows = static_cast<int>(terrain.half_size() / (1.5f * kApart));
  const int wide = static_cast<int>(terrain.half_size() / across);
  for (int r = -rows; r <= rows; ++r) {
    for (int k = -wide; k <= wide; ++k) {
      const int q = k - r / 2;
      const Vector2 at = Middle(terrain, q, r);
      const float out = terrain.FromCanyons(at.x, at.y);
      const uint32_t roll = Hash(terrain.seed() + 5340, q, r);
      const bool stub = out < kFront;
      if (out < kStubs || out > kDeep || (stub && Roll(roll, 0, 0) > 0.4f) ||
          std::ranges::any_of(built, [&at](const Circle& circle) {
            return Vector2Distance(at, circle.middle) < circle.radius;
          })) {
        continue;
      }
      columns.try_emplace({q, r}, Grown(terrain, canyons, at, out, roll));
    }
  }
  std::vector<CanyonPiece> pieces;
  pieces.reserve(columns.size());
  const Color sides = ColorOf(canyons.sides());
  const Color tops = ColorOf(canyons.tops());
  std::array<Vector2, 6> corners;
  for (int k = 0; k < 6; ++k) {
    const float turn = kTurn * (static_cast<float>(k) - 0.5f) / 6.0f;
    corners[k] = {kColumn * std::cos(turn), kColumn * std::sin(turn)};
  }
  for (const auto& [cell, column] : columns) {
    const auto [q, r] = cell;
    const Vector2 middle = Middle(terrain, q, r);
    const uint32_t roll = Hash(terrain.seed() + 5350, q, r);
    CanyonPiece& piece = pieces.emplace_back(
        CanyonPiece{.at = {middle.x, canyons.floor(), middle.y}});
    std::array<Vector3, 6> ring;
    for (int k = 0; k < 6; ++k) {
      ring[k] = {middle.x + corners[k].x, column.At(corners[k]),
                 middle.y + corners[k].y};
    }
    const float shade = 0.8f + 0.4f * Roll(roll, 0, 0);
    const int glint = static_cast<int>(12.0f * Roll(roll, 0, 1));
    for (int k = 0; k < 6; ++k) {
      const auto next =
          columns.find({q + kNeighbours[k].first, r + kNeighbours[k].second});
      const float low = next == columns.end() || column.out < kWhole
                            ? canyons.floor() - 0.6f
                            : next->second.height - kGap;
      const Vector3 a = ring[k];
      const Vector3 b = ring[(k + 1) % 6];
      if (low >= std::min(a.y, b.y)) {
        continue;
      }
      const Vector3 c{b.x, low, b.z};
      const Vector3 d{a.x, low, a.z};
      const Vector3 within{middle.x, (low + column.height) / 2.0f, middle.y};
      const Color side = k == glint
                             ? Glassy(tops, shade)
                             : Glassy(sides, shade * (0.88f + 0.05f * (k % 4)));
      AddFacing(piece.faces, a, b, c, within, side);
      AddFacing(piece.faces, a, c, d, within, side);
    }
    const Vector3 inside{middle.x, column.height - 2.0f, middle.y};
    for (int k = 1; k + 1 < 6; ++k) {
      AddFacing(piece.faces, ring[0], ring[k], ring[k + 1], inside,
                Glassy(tops, shade));
    }
  }
  return pieces;
}

float UnderColumns(const Terrain& terrain, float x, float z, float height) {
  // Meters into the rock. The slope begins in front of the columns, and shows
  // in a notch between two of them unless it's behind the second row.
  constexpr float kSlope = -1.0f;
  constexpr float kHides = 5.0f;
  const float out = terrain.FromCanyons(x, z);
  return out > kSlope && out < kHides
             ? std::min(height, terrain.shape().canyons.floor)
             : height;
}

Color BesideColumns(const Terrain& terrain, const world::Canyons& canyons,
                    float x, float z, Color ground) {
  constexpr float kFade = 4.0f;
  const float out = terrain.FromCanyons(x, z);
  if (out <= 0.0f) {
    return ground;
  }
  const float share = std::clamp(1.0f - (out - kDeep) / kFade, 0.0f, 1.0f);
  Color rock =
      ColorLerp(ColorOf(canyons.sides()), ColorOf(canyons.tops()), 0.5f);
  rock.a = ground.a;
  return ColorLerp(ground, rock, share);
}

std::vector<Gateway> GatewaysOf(const Terrain& terrain,
                                const world::Canyons::Court& court) {
  constexpr int kSteps = 720;
  constexpr float kBeyond = 2.5f;
  const auto open = [&](int k) {
    const float angle = kTurn * static_cast<float>(k) / kSteps;
    const Vector3 at = OnRing(court, court.radius() + kBeyond, angle, 0.0f);
    return terrain.FromCanyons(at.x, at.z) < 0.0f;
  };
  int start = 0;
  while (start < kSteps && open(start)) {
    ++start;
  }
  std::vector<Gateway> gateways;
  for (int k = start; k < start + kSteps; ++k) {
    if (!open(k % kSteps)) {
      continue;
    }
    const int from = k;
    while (k < start + kSteps && open(k % kSteps)) {
      ++k;
    }
    const float step = kTurn / kSteps;
    gateways.push_back(
        {.middle = step * static_cast<float>(from + k - 1) / 2.0f,
         .half = step * static_cast<float>(k - from) / 2.0f});
  }
  return gateways;
}

std::vector<CanyonPiece> Strongholds(const Terrain& terrain,
                                     const world::Canyons& canyons) {
  std::vector<CanyonPiece> pieces;
  for (const world::Canyons::Court& court : canyons.courts()) {
    if (court.emblem() == factions::EMBLEM_NONE) {
      continue;
    }
    Masons masons{
        .pieces = pieces,
        .court = court,
        .floor = canyons.floor(),
        .seed = terrain.seed() + 5400 + static_cast<uint32_t>(court.emblem())};
    const std::vector<Gateway> gateways = GatewaysOf(terrain, court);
    for (const auto& [from, to] : ArcsBetween(gateways, court.radius())) {
      AddWall(masons, from, to);
    }
    for (const Gateway& gateway : gateways) {
      AddArch(masons, gateway);
    }
    for (const Hanging& hanging : HangingsOf(court, masons.floor, gateways)) {
      AddRod(masons, hanging);
    }
    AddFloor(masons);
  }
  return pieces;
}

std::vector<Mover> StrongholdFlags(const Terrain& terrain,
                                   const world::Canyons& canyons) {
  std::vector<Mover> flags;
  for (const world::Canyons::Court& court : canyons.courts()) {
    if (court.emblem() == factions::EMBLEM_NONE) {
      continue;
    }
    for (const Hanging& hanging :
         HangingsOf(court, canyons.floor(), GatewaysOf(terrain, court))) {
      flags.push_back({.kind = Mover::Kind::kHung,
                       .at = hanging.frame.origin,
                       .ahead = hanging.frame.ahead,
                       .right = hanging.frame.right,
                       .drop = hanging.drop,
                       .cloth = ColorOf(court.cloth()),
                       .phase = 1.9f * static_cast<float>(flags.size()),
                       .emblem = court.emblem()});
    }
  }
  return flags;
}

}  // namespace nanommo
