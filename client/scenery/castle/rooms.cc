#include "client/scenery/castle/rooms.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/steps.h"

namespace nanommo {

namespace {

constexpr float kThick = 0.4f;
constexpr float kTile = 2.0f;

struct Inner {
  float x0;
  float z0;
  float x1;
  float z1;

  bool Has(float x, float z) const {
    return x > x0 && x < x1 && z > z0 && z < z1;
  }
};

std::vector<float> Lines(float from, float to, std::vector<float> stops) {
  std::erase_if(
      stops, [&](float at) { return at <= from + 0.01f || at >= to - 0.01f; });
  stops.push_back(from);
  stops.push_back(to);
  std::ranges::sort(stops);
  std::vector<float> lines{from};
  for (const float stop : stops) {
    const float gap = stop - lines.back();
    if (gap < 0.01f) {
      continue;
    }
    const float start = lines.back();
    const int parts = std::max(1, static_cast<int>(std::ceil(gap / kTile)));
    for (int k = 1; k <= parts; ++k) {
      lines.push_back(start +
                      gap * static_cast<float>(k) / static_cast<float>(parts));
    }
  }
  return lines;
}

// A storey's flat floors in the room, tile by tile as walkers find them.
void AddFloor(Masonry& masonry, const Storeys& storeys, int storey,
              const Inner& in, std::optional<float> ground, bool up,
              const Skin& skin, const Skin& edge) {
  std::vector<float> xs;
  std::vector<float> zs;
  for (const Floor& floor : storeys.sites().front().plan().floors) {
    if (floor.storey == storey && !floor.round) {
      xs.insert(xs.end(), {floor.x0, floor.x1});
      zs.insert(zs.end(), {floor.z0, floor.z1});
    }
  }
  xs = Lines(in.x0, in.x1, xs);
  zs = Lines(in.z0, in.z1, zs);
  const auto columns = static_cast<int>(xs.size()) - 1;
  const auto rows = static_cast<int>(zs.size()) - 1;
  const auto height = [&](int i, int j) -> std::optional<float> {
    if (i < 0 || j < 0 || i >= columns || j >= rows) {
      return std::nullopt;
    }
    const float x = (xs[i] + xs[i + 1]) / 2.0f;
    const float z = (zs[j] + zs[j + 1]) / 2.0f;
    if (ground) {
      return storeys.GroundOpen(x, z) ? ground : std::nullopt;
    }
    const std::optional<float> own = storeys.Height(storey, x, z);
    // A stair's tiles aren't flat.
    if (!own || storeys.Height(storey, x + 0.2f, z) != own ||
        storeys.Height(storey, x, z + 0.2f) != own) {
      return std::nullopt;
    }
    return own;
  };
  const auto inside = [&](int i, int j) {
    return i >= 0 && j >= 0 && i < columns && j < rows;
  };
  for (int j = 0; j < rows; ++j) {
    for (int i = 0; i < columns; ++i) {
      const std::optional<float> own = height(i, j);
      if (!own) {
        continue;
      }
      const float y = up ? *own + 0.012f : *own - kThick;
      const Vector3 normal{0.0f, up ? 1.0f : -1.0f, 0.0f};
      const auto corner = [&](float x, float z) {
        return Masonry::Corner{
            {x, y, z}, normal, Vector2Add({z, x}, skin.shift), skin.tint};
      };
      masonry.Add(corner(xs[i], zs[j]), corner(xs[i + 1], zs[j]),
                  corner(xs[i + 1], zs[j + 1]), corner(xs[i], zs[j + 1]),
                  skin.stuff);
      if (!up || ground) {
        continue;
      }
      const auto side = [&](int di, int dj, Vector3 a, Vector3 b) {
        if (inside(i + di, j + dj) && !height(i + di, j + dj)) {
          const Vector3 down{0.0f, -kThick - 0.012f, 0.0f};
          masonry.AddFlat(
              a, b, Vector3Add(b, down), Vector3Add(a, down),
              {static_cast<float>(di), 0.0f, static_cast<float>(dj)}, edge);
        }
      };
      side(-1, 0, {xs[i], y, zs[j]}, {xs[i], y, zs[j + 1]});
      side(1, 0, {xs[i + 1], y, zs[j]}, {xs[i + 1], y, zs[j + 1]});
      side(0, -1, {xs[i], y, zs[j]}, {xs[i + 1], y, zs[j]});
      side(0, 1, {xs[i], y, zs[j + 1]}, {xs[i + 1], y, zs[j + 1]});
    }
  }
}

void AddFlight(Masonry& masonry, const Quarry& quarry,
               const castle::Castle& castle, const castle::Steps& flight) {
  const float low = FloorOf(castle, flight.storey() - 1);
  const Place way = WayOf(flight.up());
  const bool along_x = way.x != 0.0f;
  const float x0 = castle.x() + flight.in().x0();
  const float z0 = castle.z() + flight.in().z0();
  const float x1 = castle.x() + flight.in().x1();
  const float z1 = castle.z() + flight.in().z1();
  const float length = along_x ? x1 - x0 : z1 - z0;
  const float half = (along_x ? z1 - z0 : x1 - x0) / 2.0f;
  const Vector3 up{way.x, 0.0f, way.z};
  const Vector3 across{-way.z, 0.0f, way.x};
  const Vector3 foot{(x0 + x1) / 2.0f - up.x * length / 2.0f, low,
                     (z0 + z1) / 2.0f - up.z * length / 2.0f};
  const auto at = [&](float u, float side, float v) {
    return Vector3{foot.x + up.x * u + across.x * side, low + v,
                   foot.z + up.z * u + across.z * side};
  };
  const int steps = static_cast<int>(std::round(castle.storey() / 0.176f));
  const float deep = length / static_cast<float>(steps);
  const float tall = castle.storey() / static_cast<float>(steps);
  for (int k = 0; k < steps; ++k) {
    const float a = deep * static_cast<float>(k);
    const float b = a + deep;
    const float v = tall * (static_cast<float>(k) + 0.5f);
    Skin tread = quarry.flags;
    tread.tint = Tinted(tread.tint, 0.95f + 0.12f * Dice(5, k, 1));
    Skin riser = quarry.trim;
    riser.tint = Tinted(riser.tint, 0.72f);
    masonry.AddFlat(at(a - 0.02f, -half, v), at(a - 0.02f, half, v),
                    at(b, half, v), at(b, -half, v), {0, 1, 0}, tread);
    masonry.AddFlat(at(a, -half, v - tall), at(a, half, v - tall),
                    at(a, half, v), at(a, -half, v), Vector3Negate(up), riser);
    for (const float side : {-1.0f, 1.0f}) {
      masonry.AddFlat(at(a, side * half, 0.0f), at(b, side * half, 0.0f),
                      at(b, side * half, v), at(a, side * half, v),
                      Vector3Scale(across, side), quarry.stone);
      if (k % 2 == 0) {
        AddLathe(
            masonry, at(a + deep, side * (half - 0.1f), v),
            std::vector<Vector2>{
                {0.05f, 0.0f}, {0.085f, 0.28f}, {0.045f, 0.62f}, {0.06f, 1.0f}},
            5, true, quarry.trim);
      }
    }
  }
  masonry.AddFlat(at(length, -half, 0.0f), at(length, half, 0.0f),
                  at(length, half, castle.storey()),
                  at(length, -half, castle.storey()), up, quarry.stone);
  for (const float side : {-1.0f, 1.0f}) {
    AddBeam(masonry, at(0.0f, side * (half - 0.1f), 1.0f),
            at(length, side * (half - 0.1f), castle.storey() + 1.0f), 0.11f,
            0.07f, quarry.trim);
    for (const float end : {0.1f, length - 0.1f}) {
      const Vector3 post =
          at(end, side * (half - 0.1f), end > 1.0f ? castle.storey() : 0.0f);
      AddBox(masonry, {post.x, post.y + 0.62f, post.z}, {0.17f, 0.62f, 0.17f},
             0.0f, quarry.trim);
      AddLathe(masonry, {post.x, post.y + 1.24f, post.z},
               std::vector<Vector2>{
                   {0.1f, 0.0f}, {0.19f, 0.16f}, {0.12f, 0.32f}, {0.0f, 0.4f}},
               8, true, quarry.trim);
    }
  }
}

// Whether a wall stands between two places, but for its doorways.
bool Walled(const std::vector<const CastleWall*>& walls, Vector3 from,
            Vector3 to) {
  for (const CastleWall* wall : walls) {
    const bool along_x = wall->from.z == wall->to.z;
    const float line = along_x ? wall->from.z : wall->from.x;
    const float a = along_x ? from.z : from.x;
    const float b = along_x ? to.z : to.x;
    if ((a - line) * (b - line) >= 0.0f) {
      continue;
    }
    const float share = (line - a) / (b - a);
    const Vector3 at = Vector3Lerp(from, to, share);
    const float start = along_x ? wall->from.x : wall->from.z;
    const float end = along_x ? wall->to.x : wall->to.z;
    const float along = (along_x ? at.x : at.z) - start;
    const float length = end - start;
    if (along * length < 0.0f || std::abs(along) > std::abs(length) ||
        at.y < wall->low || at.y > wall->high) {
      continue;
    }
    const bool through =
        std::ranges::any_of(wall->openings, [&](const CastleOpening& opening) {
          return !opening.window() && at.y > opening.sill &&
                 at.y < opening.top &&
                 std::abs(std::abs(along) - opening.at) < opening.width / 2.0f;
        });
    if (!through) {
      return true;
    }
  }
  return false;
}

std::vector<const CastleWall*> Partitions(const CastlePlan& plan) {
  std::vector<const CastleWall*> walls;
  for (const CastleWall& wall : plan.walls) {
    if (wall.kind == CastleWall::Kind::kPartition) {
      walls.push_back(&wall);
    }
  }
  return walls;
}

void BakeCorner(Masonry& masonry, int k, const std::vector<Lamp>& lamps,
                const std::vector<Daylight>& daylight,
                const std::vector<const CastleWall*>& walls, float tallest) {
  constexpr float kDusk = 0.17f;
  constexpr float kMostSky = 0.9f;
  constexpr float kFar = 24.0f;
  const Vector3 normal = masonry.NormalAt(k);
  const Vector3 at = Vector3Add(masonry.At(k), Vector3Scale(normal, 0.05f));
  float torches = 0.0f;
  for (const Lamp& lamp : lamps) {
    const Vector3 way = Vector3Subtract(lamp.at, at);
    const float far = Vector3Length(way);
    if (far >= lamp.reach || std::abs(way.y) > tallest ||
        Walled(walls, lamp.at, at)) {
      continue;
    }
    const float fall = 1.0f - far / lamp.reach;
    const float turned = Vector3DotProduct(normal, way) / std::max(far, 0.01f);
    torches +=
        lamp.power * fall * fall * (0.3f + 0.7f * std::max(turned, 0.0f));
  }
  float sky = kDusk;
  for (const Daylight& window : daylight) {
    const Vector3 way = Vector3Subtract(at, window.at);
    const float far = Vector3Length(way);
    if (far > kFar || std::abs(way.y) > tallest + 4.0f) {
      continue;
    }
    const float leaves =
        Vector3DotProduct(window.in, way) / std::max(far, 0.01f);
    const float lands =
        0.25f - 0.75f * Vector3DotProduct(normal, way) / std::max(far, 0.01f);
    if (leaves <= -0.1f || lands <= 0.0f || Walled(walls, window.at, at)) {
      continue;
    }
    // More than its true share, as eyes get used to a dim room.
    constexpr float kUsedTo = 3.2f;
    sky += kUsedTo * window.area * (0.12f + leaves) * lands /
           (PI * (far * far + window.area));
  }
  masonry.Light(k, std::min(sky, kMostSky),
                1.15f * torches / (0.55f + torches));
}

// Groined in stone, a bay to each pillar.
void AddVault(Masonry& masonry, const Quarry& quarry,
              const castle::Castle& castle, const CastlePlan& plan, int storey,
              const Inner& in, float high) {
  std::vector<float> xs{in.x0, in.x1};
  std::vector<float> zs{in.z0, in.z1};
  const float low = FloorOf(castle, storey);
  for (const CastleWall& wall : plan.walls) {
    if (wall.kind == CastleWall::Kind::kPartition &&
        std::abs(wall.low - low) < 0.5f && wall.from.x == wall.to.x &&
        in.Has(wall.from.x, (wall.from.z + wall.to.z) / 2.0f)) {
      xs.push_back(wall.from.x);
    }
  }
  float spring = high - 1.9f;
  for (const CastleFitting& fitting : plan.fittings) {
    if (fitting.kind == castle::Fitting::PILLAR &&
        std::abs(fitting.y - low) < 0.5f && in.Has(fitting.x, fitting.z)) {
      xs.push_back(fitting.x);
      zs.push_back(fitting.z);
      spring = fitting.y + fitting.height - 0.05f;
    }
  }
  const auto tidy = [](std::vector<float>& lines) {
    std::ranges::sort(lines);
    const auto same = std::ranges::unique(
        lines, [](float a, float b) { return b - a < 0.5f; });
    lines.erase(same.begin(), same.end());
  };
  tidy(xs);
  tidy(zs);
  constexpr int kParts = 6;
  const auto share = [](int k) {
    // Closer together where the arch is steep.
    return std::sin(PI * (static_cast<float>(k) / kParts - 0.5f));
  };
  Skin vault = quarry.stone;
  vault.tint = Tinted(vault.tint, 0.92f);
  for (std::size_t column = 0; column + 1 < xs.size(); ++column) {
    for (std::size_t row = 0; row + 1 < zs.size(); ++row) {
      const float middle_x = (xs[column] + xs[column + 1]) / 2.0f;
      const float middle_z = (zs[row] + zs[row + 1]) / 2.0f;
      const float half_x = (xs[column + 1] - xs[column]) / 2.0f;
      const float half_z = (zs[row + 1] - zs[row]) / 2.0f;
      const auto up = [&](float u) {
        return std::sqrt(std::max(1.0f - u * u, 0.0f));
      };
      const auto at = [&](float u, float v, float under) {
        return Vector3{middle_x + half_x * u,
                       std::lerp(spring, high, std::max(up(u), up(v))) - under,
                       middle_z + half_z * v};
      };
      // Whether the arch at the place springs from the east and the west.
      const auto web = [&](Vector2 a, Vector2 b, Vector2 c, bool east) {
        const Vector3 p = at(a.x, a.y, 0.0f);
        const Vector3 q = at(b.x, b.y, 0.0f);
        const Vector3 r = at(c.x, c.y, 0.0f);
        Vector3 out = Vector3Normalize(
            Vector3CrossProduct(Vector3Subtract(q, p), Vector3Subtract(r, p)));
        if (out.y > 0.0f) {
          out = Vector3Negate(out);
        }
        const auto corner = [&](Vector3 place, Vector2 own) {
          const float round =
              std::asin(std::clamp(east ? own.x : own.y, -1.0f, 1.0f));
          const Vector2 uv =
              east ? Vector2{place.z, round * (half_x + high - spring) / 2.0f}
                   : Vector2{place.x, round * (half_z + high - spring) / 2.0f};
          return Masonry::Corner{place, out, Vector2Add(uv, vault.shift),
                                 vault.tint};
        };
        masonry.Add(corner(p, a), corner(q, b), corner(r, c), vault.stuff);
      };
      for (int j = 0; j < kParts; ++j) {
        for (int i = 0; i < kParts; ++i) {
          const Vector2 a{share(i), share(j)};
          const Vector2 b{share(i + 1), share(j)};
          const Vector2 c{share(i + 1), share(j + 1)};
          const Vector2 d{share(i), share(j + 1)};
          // Halved along the groins.
          for (const auto& [p, q, r] :
               i + j == kParts - 1
                   ? std::array{std::array{a, b, d}, std::array{b, c, d}}
                   : std::array{std::array{a, b, c}, std::array{a, c, d}}) {
            const float u = std::abs(p.x + q.x + r.x);
            const float v = std::abs(p.y + q.y + r.y);
            web(p, q, r, u < v);
          }
        }
      }
      for (const float way : {-1.0f, 1.0f}) {
        for (int k = 0; k < kParts; ++k) {
          AddBeam(masonry, at(share(k), way * share(k), 0.03f),
                  at(share(k + 1), way * share(k + 1), 0.03f), 0.12f, 0.09f,
                  quarry.trim);
        }
      }
    }
  }
}

}  // namespace

void AddRooms(Works& works, const Quarry& quarry, const castle::Castle& castle,
              const CastlePlan& plan, const Storeys& storeys, int index,
              int storey, std::vector<Daylight>& daylight) {
  const castle::Wing& wing = castle.wings(index);
  const bool hall = wing.hall() > 0.0f;
  const int top = wing.lowest() + wing.floors() - 1;
  const bool open_roof =
      (hall || storey == top) && (wing.roof() == castle::Wing::GABLE_EAST ||
                                  wing.roof() == castle::Wing::GABLE_SOUTH);
  const float low = FloorOf(castle, storey);
  const float high = hall ? low + wing.hall()
                          : low + castle.storey() - (open_roof ? 0.0f : kThick);
  const Inner in{.x0 = castle.x() + wing.in().x0() + wing.wall(),
                 .z0 = castle.z() + wing.in().z0() + wing.wall(),
                 .x1 = castle.x() + wing.in().x1() - wing.wall(),
                 .z1 = castle.z() + wing.in().z1() - wing.wall()};
  const bool plain = !hall && (storey <= 0 || wing.floors() < 3);
  // In meters, how far up the oak goes.
  const float panels = hall ? 2.7f : 1.15f;
  const Skin& over = plain || hall ? quarry.stone : quarry.plaster;
  Masonry& main = works.main;
  const auto face = [&](const CastleWall& wall, bool left, float u0, float u1,
                        uint32_t seed) {
    const WallFrame frame = FaceOf(wall, left);
    FaceShape shape{.u0 = u0,
                    .u1 = u1,
                    .v0 = low,
                    .v1 = high,
                    .step_u = kTile,
                    .step_v = kTile};
    for (std::size_t k = 0; k < wall.openings.size(); ++k) {
      const CastleOpening& opening = wall.openings[k];
      if (opening.sill > high - 0.5f || opening.top < low + 0.5f) {
        continue;
      }
      Gap gap = GapOf(opening);
      if (opening.window()) {
        DressInside(main, quarry, frame, opening, gap, wall.thickness,
                    seed + static_cast<uint32_t>(k));
        gap = gap.Inside(opening.kind == CastleOpening::Kind::kSlit ? -0.35f
                                                                    : -0.3f);
        const float v = (gap.sill + gap.top) / 2.0f;
        daylight.push_back(
            {.at = frame.At(gap.middle, v, 0.15f),
             .in = frame.Out(gap.middle),
             .area = opening.width * (opening.top - opening.sill)});
      } else {
        DressArch(works, quarry, frame, gap);
      }
      shape.gaps.push_back(gap);
    }
    Skin skin = over;
    skin.shift = {11.0f * static_cast<float>(seed % 97), 0.0f};
    skin.foot = 0.62f;
    skin.head = 0.7f;
    if (plain) {
      AddFace(main, frame, shape, skin);
      return;
    }
    // Plaster over a dado of oak.
    FaceShape dado = shape;
    dado.v1 = low + panels;
    Skin oak = quarry.wood;
    oak.tint = Tinted(oak.tint, 0.85f);
    AddFace(main, frame, dado, oak);
    shape.v0 = low + panels;
    AddFace(main, frame, shape, skin);
    for (const Vector2& run : Runs(u0, u1, low + panels, shape.gaps)) {
      AddMould(
          main, frame,
          std::vector<Vector2>{{run.x, low + panels}, {run.y, low + panels}},
          false,
          std::vector<Vector2>{
              {-0.05f, 0.0f}, {-0.04f, 0.05f}, {0.03f, 0.07f}, {0.05f, 0.0f}},
          quarry.wood);
      const int stiles = std::max(1, static_cast<int>((run.y - run.x) / 0.9f));
      for (int k = 0; k <= stiles; ++k) {
        const float u =
            std::lerp(run.x + 0.06f, run.y - 0.06f,
                      static_cast<float>(k) / static_cast<float>(stiles));
        const Vector3 at = frame.At(u, low + panels / 2.0f, 0.01f);
        const Vector3 out = frame.Out(u);
        AddBox(main, at, {0.05f, panels / 2.0f - 0.03f, 0.02f},
               std::atan2(out.x, out.z), quarry.wood);
      }
    }
  };
  uint32_t seed = 100u * static_cast<uint32_t>(index) +
                  1000u * static_cast<uint32_t>(storey + 2);
  int side = 0;
  for (const CastleWall& wall : plan.walls) {
    if (wall.wing == index) {
      const bool corners = side % 2 == 0;
      const float end = corners ? wall.thickness : 0.0f;
      face(wall, false, end, wall.length() - end, seed += 7);
      ++side;
    }
    if (wall.kind == CastleWall::Kind::kPartition && wall.low < low + 0.1f &&
        wall.high > low + 1.0f &&
        in.Has((wall.from.x + wall.to.x) / 2.0f,
               (wall.from.z + wall.to.z) / 2.0f)) {
      face(wall, true, 0.0f, wall.length(), seed += 7);
      face(wall, false, 0.0f, wall.length(), seed += 7);
    }
    if (wall.kind == CastleWall::Kind::kRail && wall.low > low - 0.1f &&
        wall.low < high - 0.5f &&
        in.Has((wall.from.x + wall.to.x) / 2.0f,
               (wall.from.z + wall.to.z) / 2.0f)) {
      AddRail(main, quarry, wall);
    }
  }
  const bool vaulted = storey < 0 && storey < top;
  const Skin& floor = storey <= 0 || hall ? quarry.flags : quarry.wood;
  AddFloor(main, storeys, storey, in,
           storey == 0 ? std::optional<float>(low + 0.015f) : std::nullopt,
           true, floor, quarry.trim);
  if (hall) {
    // Galleries and daises are separate storeys in it.
    for (const int other : storeys.storeys()) {
      if (other <= storey) {
        continue;
      }
      const std::optional<float> any = [&]() -> std::optional<float> {
        for (const castle::Slab& slab : castle.slabs()) {
          const float x = castle.x() + (slab.in().x0() + slab.in().x1()) / 2.0f;
          const float z = castle.z() + (slab.in().z0() + slab.in().z1()) / 2.0f;
          if (slab.storey() == other && !slab.hole() && in.Has(x, z)) {
            return storeys.Height(other, x, z);
          }
        }
        return std::nullopt;
      }();
      if (!any) {
        continue;
      }
      const bool raised = *any < low + 2.0f;
      AddFloor(main, storeys, other, in, std::nullopt, true,
               raised ? quarry.flags : quarry.wood,
               raised ? quarry.trim : quarry.wood);
      if (!raised) {
        AddFloor(main, storeys, other, in, std::nullopt, false, quarry.wood,
                 quarry.wood);
      }
    }
  } else if (vaulted) {
    AddVault(main, quarry, castle, plan, storey, in, high);
  } else if (storey < top) {
    AddFloor(main, storeys, storey + 1, in, std::nullopt, false, quarry.wood,
             quarry.wood);
  } else if (!open_roof) {
    Skin boards = quarry.wood;
    for (const float x : Steps(in.x0, in.x1 - 0.1f, kTile)) {
      const float to = std::min(x + kTile, in.x1);
      for (const float z : Steps(in.z0, in.z1 - 0.1f, kTile)) {
        const float down = std::min(z + kTile, in.z1);
        main.AddFlat({x, high, z}, {to, high, z}, {to, high, down},
                     {x, high, down}, {0, -1, 0}, boards);
      }
    }
  }
  if (open_roof) {
    AddRafters(main, quarry, castle, wing);
    // The gables' insides, over the walls.
    for (const CastleWall& wall : plan.walls) {
      const bool along_x = wall.from.z == wall.to.z;
      if (wall.wing != index ||
          along_x != (wing.roof() == castle::Wing::GABLE_SOUTH)) {
        continue;
      }
      const float end = along_x ? wall.thickness : 0.0f;
      const float length = wall.length();
      // As high as the roof is over the walls' inner faces.
      const float shoulder =
          2.0f * wing.rise() * wall.thickness / length - 0.3f;
      FaceShape gable{.u0 = end,
                      .u1 = length - end,
                      .v0 = high,
                      .v1 = high,
                      .crest = {{end, high + shoulder},
                                {length / 2.0f, high + wing.rise() - 0.1f},
                                {length - end, high + shoulder}},
                      .step_u = kTile,
                      .step_v = kTile};
      for (const CastleOpening& opening : wall.openings) {
        if (opening.kind == CastleOpening::Kind::kRose) {
          gable.gaps.push_back(GapOf(opening).Inside(-0.3f));
        }
      }
      AddFace(main, FaceOf(wall, false), gable, over);
    }
  } else if (!vaulted) {
    // Beams across the shorter way.
    const bool across_x = in.x1 - in.x0 < in.z1 - in.z0;
    const float length = across_x ? in.z1 - in.z0 : in.x1 - in.x0;
    const int beams = static_cast<int>(length / 3.2f);
    for (int k = 0; k < beams; ++k) {
      const float along =
          length * (static_cast<float>(k) + 0.5f) / static_cast<float>(beams);
      const Vector3 a = across_x ? Vector3{in.x0, high - 0.17f, in.z0 + along}
                                 : Vector3{in.x0 + along, high - 0.17f, in.z0};
      const Vector3 b = across_x ? Vector3{in.x1, high - 0.17f, in.z0 + along}
                                 : Vector3{in.x0 + along, high - 0.17f, in.z1};
      // Where there's a floor over it to carry.
      const auto carried = [&](float share) {
        const Vector3 at = Vector3Lerp(a, b, share);
        return storey == top || storeys.Height(storey + 1, at.x, at.z);
      };
      float from = -1.0f;
      constexpr int kParts = 24;
      for (int part = 0; part <= kParts; ++part) {
        const float share = static_cast<float>(part) / kParts;
        const bool on =
            part < kParts && carried(share + 0.5f / static_cast<float>(kParts));
        if (on && from < 0.0f) {
          from = share;
        } else if (!on && from >= 0.0f) {
          AddBeam(main, Vector3Lerp(a, b, from), Vector3Lerp(a, b, share),
                  0.15f, 0.18f, quarry.wood);
          from = -1.0f;
        }
      }
    }
  }
  for (const castle::Steps& flight : castle.steps()) {
    if (flight.storey() == storey + 1 &&
        in.Has(castle.x() + (flight.in().x0() + flight.in().x1()) / 2.0f,
               castle.z() + (flight.in().z0() + flight.in().z1()) / 2.0f)) {
      AddFlight(main, quarry, castle, flight);
    }
  }
}

void BakeNight(Masonry& masonry, const std::vector<Lamp>& lamps) {
  for (const Lamp& lamp : lamps) {
    for (int k = 0; k < masonry.corners(); ++k) {
      const Vector3 way = Vector3Subtract(lamp.at, masonry.At(k));
      const float far = Vector3Length(way);
      if (far < lamp.reach) {
        const float fall = 1.0f - far / lamp.reach;
        const float turned =
            Vector3DotProduct(masonry.NormalAt(k), way) / std::max(far, 0.01f);
        masonry.Warm(k, lamp.power * fall * fall *
                            (0.15f + 0.85f * std::max(turned, 0.0f)));
      }
    }
  }
}

std::vector<Daylight> DaylightOf(const CastleRing& ring) {
  std::vector<Daylight> daylight;
  for (const CastleOpening& opening : ring.openings) {
    if (!opening.window()) {
      continue;
    }
    const float angle = 2.0f * PI * opening.at;
    const Vector3 out{std::cos(angle), 0.0f, std::sin(angle)};
    daylight.push_back(
        {.at = {ring.x + out.x * (ring.inner - 0.15f),
                (opening.sill + opening.top) / 2.0f,
                ring.z + out.z * (ring.inner - 0.15f)},
         .in = Vector3Negate(out),
         .area = 1.6f * opening.width * (opening.top - opening.sill)});
  }
  return daylight;
}

void Bake(Masonry& masonry, const std::vector<Lamp>& lamps,
          const std::vector<Daylight>& daylight, const CastlePlan& plan,
          float tallest) {
  const std::vector<const CastleWall*> walls = Partitions(plan);
  for (int k = 0; k < masonry.corners(); ++k) {
    BakeCorner(masonry, k, lamps, daylight, walls, tallest);
  }
}

void BakeWithin(Masonry& masonry, const std::vector<Lamp>& lamps,
                const std::vector<Daylight>& daylight,
                const castle::Castle& castle, const CastlePlan& plan) {
  const std::vector<const CastleWall*> walls = Partitions(plan);
  const auto within = [&](Vector3 at) {
    return std::ranges::any_of(castle.wings(), [&](const castle::Wing& wing) {
      const float x = at.x - castle.x();
      const float z = at.z - castle.z();
      const castle::Rect& in = wing.in();
      return x > in.x0() + wing.wall() && x < in.x1() - wing.wall() &&
             z > in.z0() + wing.wall() && z < in.z1() - wing.wall() &&
             at.y > FloorOf(castle, wing.lowest()) - 0.5f &&
             at.y < EavesOf(castle, wing);
    });
  };
  for (int k = 0; k < masonry.corners(); ++k) {
    if (within(Vector3Add(masonry.At(k),
                          Vector3Scale(masonry.NormalAt(k), 0.1f)))) {
      BakeCorner(masonry, k, lamps, daylight, walls, castle.storey());
    }
  }
}

void AddWalks(Works& works, const Quarry& quarry,
              const castle::Castle& castle) {
  const auto pave = [&](float x0, float z0, float x1, float z1, float y) {
    for (const float x : Steps(x0, x1 - 0.1f, kTile)) {
      for (const float z : Steps(z0, z1 - 0.1f, kTile)) {
        const float to = std::min(x + kTile, x1);
        const float down = std::min(z + kTile, z1);
        works.main.AddFlat({x, y, z}, {to, y, z}, {to, y, down}, {x, y, down},
                           {0, 1, 0}, quarry.flags);
      }
    }
  };
  for (const castle::Rampart& rampart : castle.ramparts()) {
    const float half = rampart.thickness() / 2.0f;
    const bool along_x = rampart.z0() == rampart.z1();
    const float x0 = castle.x() + std::min(rampart.x0(), rampart.x1());
    const float z0 = castle.z() + std::min(rampart.z0(), rampart.z1());
    const float x1 = castle.x() + std::max(rampart.x0(), rampart.x1());
    const float z1 = castle.z() + std::max(rampart.z0(), rampart.z1());
    pave(x0 - (along_x ? 0.0f : half), z0 - (along_x ? half : 0.0f),
         x1 + (along_x ? 0.0f : half), z1 + (along_x ? half : 0.0f),
         FloorOf(castle, rampart.storey()) + 0.01f);
  }
  for (const castle::Wing& wing : castle.wings()) {
    if (wing.roof() == castle::Wing::WALK) {
      pave(castle.x() + wing.in().x0(), castle.z() + wing.in().z0(),
           castle.x() + wing.in().x1(), castle.z() + wing.in().z1(),
           FloorOf(castle, wing.lowest() + wing.floors()) + 0.01f);
    }
  }
}

}  // namespace nanommo
