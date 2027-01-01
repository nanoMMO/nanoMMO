#include "client/scenery/castle/rooms.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>

#include "client/render/shade.h"
#include "client/render/steps.h"
#include "client/scenery/castle/cave.h"
#include "client/scenery/castle/graves.h"
#include "client/scenery/castle/worn_floor.h"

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
        // By a wall as well, which may have a doorway there.
        if (!height(i + di, j + dj)) {
          const Vector3 down{0.0f, -kThick - 0.05f, 0.0f};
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
    tread.tint = Shade(tread.tint, 0.95f + 0.12f * Dice(5, k, 1));
    Skin riser = quarry.trim;
    riser.tint = Shade(riser.tint, 0.72f);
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

// Those that a light with this reach can get to.
std::vector<const CastleWall*> Partitions(const CastlePlan& plan, Vector3 light,
                                          float reach) {
  std::vector<const CastleWall*> walls;
  for (const CastleWall& wall : plan.walls) {
    const float x = std::clamp(light.x, std::min(wall.from.x, wall.to.x),
                               std::max(wall.from.x, wall.to.x));
    const float z = std::clamp(light.z, std::min(wall.from.z, wall.to.z),
                               std::max(wall.from.z, wall.to.z));
    if (wall.kind == CastleWall::Kind::kPartition &&
        std::hypot(x - light.x, z - light.z) < reach) {
      walls.push_back(&wall);
    }
  }
  return walls;
}

// The light in a room, from its torches and its windows.
class RoomLight {
 public:
  RoomLight(const std::vector<Lamp>& lamps,
            const std::vector<Daylight>& daylight, const CastlePlan& plan,
            std::vector<Blocker> blockers, float tallest)
      : lamps_(lamps),
        daylight_(daylight),
        blockers_(std::move(blockers)),
        tallest_(tallest) {
    constexpr float kFlameWide = 0.5f;
    for (const Lamp& lamp : lamps_) {
      walls_.push_back(Partitions(plan, lamp.at, lamp.reach));
      shadows_.emplace_back(lamp.at, kFlameWide, lamp.reach, blockers_);
    }
    for (const Daylight& window : daylight_) {
      walls_.push_back(Partitions(plan, window.at, kFar));
      shadows_.emplace_back(window.at, std::min(std::sqrt(window.area), 2.0f),
                            kFar, blockers_);
    }
  }

  Vector2 At(Vector3 corner, Vector3 normal) const {
    constexpr float kDusk = 0.17f;
    constexpr float kMostSky = 0.9f;
    const Vector3 at = Vector3Add(corner, Vector3Scale(normal, 0.05f));
    Sum torches;
    for (std::size_t k = 0; k < lamps_.size(); ++k) {
      const Lamp& lamp = lamps_[k];
      const Vector3 way = Vector3Subtract(lamp.at, at);
      const float far = Vector3Length(way);
      if (far >= lamp.reach || std::abs(way.y) > tallest_ ||
          Walled(walls_[k], lamp.at, at)) {
        continue;
      }
      const float fall = 1.0f - far / lamp.reach;
      const float turned =
          Vector3DotProduct(normal, way) / std::max(far, 0.01f);
      torches.Add(
          lamp.power * fall * fall * (0.3f + 0.7f * std::max(turned, 0.0f)),
          shadows_[k].Reaches(at));
    }
    Sum sky;
    for (std::size_t k = 0; k < daylight_.size(); ++k) {
      const Daylight& window = daylight_[k];
      const Vector3 way = Vector3Subtract(at, window.at);
      const float far = Vector3Length(way);
      if (far > kFar || std::abs(way.y) > tallest_ + 4.0f) {
        continue;
      }
      const float leaves =
          Vector3DotProduct(window.in, way) / std::max(far, 0.01f);
      const float lands =
          0.25f - 0.75f * Vector3DotProduct(normal, way) / std::max(far, 0.01f);
      if (leaves <= -0.1f || lands <= 0.0f ||
          Walled(walls_[lamps_.size() + k], window.at, at)) {
        continue;
      }
      // More than its true share, as eyes get used to a dim room.
      constexpr float kUsedTo = 3.2f;
      sky.Add(kUsedTo * window.area * (0.12f + leaves) * lands /
                  (PI * (far * far + window.area)),
              shadows_[lamps_.size() + k].Reaches(at));
    }
    const float beside = Beside(blockers_, at, normal);
    return {
        beside * std::min(kDusk + sky.all * sky.Left(), kMostSky),
        beside * torches.Left() * 1.15f * torches.all / (0.55f + torches.all)};
  }

 private:
  static constexpr float kFar = 24.0f;

  // Of several lights, whose shadow is mostly that of the strongest. A true sum
  // has none in a room with torches all round.
  struct Sum {
    float all = 0.0f;
    float squares = 0.0f;
    float arrives = 0.0f;

    void Add(float light, float share) {
      all += light;
      squares += light * light;
      arrives += light * light * share;
    }
    float Left() const {
      // What still comes off the walls.
      constexpr float kBounced = 0.25f;
      return squares > 0.0f ? std::lerp(kBounced, 1.0f, arrives / squares)
                            : 1.0f;
    }
  };

  const std::vector<Lamp>& lamps_;
  const std::vector<Daylight>& daylight_;
  std::vector<Blocker> blockers_;
  // Those of the lamps and then of the windows.
  std::vector<std::vector<const CastleWall*>> walls_;
  std::vector<Shadow> shadows_;
  float tallest_;
};

// Keeps what it worked out last, since faces that join have the same corners.
class KeptLight {
 public:
  explicit KeptLight(RoomLight light) : light_(std::move(light)) {}

  Vector2 At(Vector3 at, Vector3 normal) {
    const auto bits = [](float value) {
      return std::bit_cast<uint32_t>(value);
    };
    uint32_t hash = 0;
    for (const float value : {at.x, at.y, at.z, normal.x, normal.y, normal.z}) {
      hash = (std::rotl(hash, 5) ^ bits(value)) * 0x9e3779b1u;
    }
    Entry& entry = entries_[hash >> (32 - kBits)];
    if (!entry.used || !Same(entry.at, at) || !Same(entry.normal, normal)) {
      entry = {at, normal, light_.At(at, normal), true};
    }
    return entry.light;
  }

  void Bake(Masonry& masonry, int corner) {
    const Vector2 light = At(masonry.At(corner), masonry.NormalAt(corner));
    masonry.Light(corner, light.x, light.y);
  }

 private:
  static constexpr int kBits = 14;
  struct Entry {
    Vector3 at;
    Vector3 normal;
    Vector2 light;
    bool used = false;
  };

  static bool Same(Vector3 a, Vector3 b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
  }

  RoomLight light_;
  std::vector<Entry> entries_ = std::vector<Entry>(1 << kBits);
};

// The lines between the bays of a vault, and the height its ribs start at.
struct Bays {
  std::vector<float> xs;
  std::vector<float> zs;
  float spring = 0.0f;
};

// A bay to each pillar.
Bays BaysByPillars(const castle::Castle& castle, const CastlePlan& plan,
                   int storey, const Inner& in, float high) {
  Bays bays{.xs = {in.x0, in.x1}, .zs = {in.z0, in.z1}, .spring = high - 1.9f};
  const float low = FloorOf(castle, storey);
  for (const CastleWall& wall : plan.walls) {
    if (wall.kind == CastleWall::Kind::kPartition &&
        std::abs(wall.low - low) < 0.5f && wall.from.x == wall.to.x &&
        in.Has(wall.from.x, (wall.from.z + wall.to.z) / 2.0f)) {
      bays.xs.push_back(wall.from.x);
    }
  }
  for (const CastleFitting& fitting : plan.fittings) {
    if (fitting.kind == castle::Fitting::PILLAR &&
        std::abs(fitting.y - low) < 0.5f && in.Has(fitting.x, fitting.z)) {
      bays.xs.push_back(fitting.x);
      bays.zs.push_back(fitting.z);
      bays.spring = fitting.y + fitting.height - 0.05f;
    }
  }
  const auto tidy = [](std::vector<float>& lines) {
    std::ranges::sort(lines);
    const auto same = std::ranges::unique(
        lines, [](float a, float b) { return b - a < 0.5f; });
    lines.erase(same.begin(), same.end());
  };
  tidy(bays.xs);
  tidy(bays.zs);
  return bays;
}

// Bays of one size, as close to the vault's own as the room divides into.
Bays BaysOf(const castle::Wing::Vault& vault, const Inner& in, float low) {
  const auto lines = [](float from, float to, float side) {
    const int count =
        std::max(1, static_cast<int>(std::lround((to - from) / side)));
    std::vector<float> at;
    for (int k = 0; k <= count; ++k) {
      at.push_back(std::lerp(
          from, to, static_cast<float>(k) / static_cast<float>(count)));
    }
    return at;
  };
  return {.xs = lines(in.x0, in.x1, vault.x()),
          .zs = lines(in.z0, in.z1, vault.z()),
          .spring = low + vault.spring()};
}

// Groined in stone. `arches` adds ribs between the bays.
void AddVault(Masonry& masonry, const Quarry& quarry, const Bays& bays,
              float high, bool arches) {
  const std::vector<float>& xs = bays.xs;
  const std::vector<float>& zs = bays.zs;
  const float spring = bays.spring;
  constexpr int kParts = 6;
  const auto share = [](int k) {
    // Closer together where the arch is steep.
    return std::sin(PI * (static_cast<float>(k) / kParts - 0.5f));
  };
  Skin vault = quarry.stone;
  vault.tint = Shade(vault.tint, 0.92f);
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
      if (!arches) {
        continue;
      }
      for (int k = 0; k < kParts; ++k) {
        if (column + 2 < xs.size()) {
          AddBeam(masonry, at(1.0f, share(k), 0.06f),
                  at(1.0f, share(k + 1), 0.06f), 0.24f, 0.16f, quarry.trim);
        }
        if (row + 2 < zs.size()) {
          AddBeam(masonry, at(share(k), 1.0f, 0.06f),
                  at(share(k + 1), 1.0f, 0.06f), 0.24f, 0.16f, quarry.trim);
        }
      }
    }
  }
}

// One storey of a wing from inside, or all of a hall.
class WingRooms {
 public:
  WingRooms(Works& works, const Quarry& quarry, const castle::Castle& castle,
            const CastlePlan& plan, const Storeys& storeys, int index,
            int storey, std::vector<Daylight>& daylight)
      : works_(works),
        main_(works.main),
        quarry_(quarry),
        castle_(castle),
        plan_(plan),
        storeys_(storeys),
        daylight_(daylight),
        wing_(castle.wings(index)),
        index_(index),
        storey_(storey),
        top_(wing_.lowest() + wing_.floors() - 1),
        hall_(wing_.hall() > 0.0f),
        open_roof_((hall_ || storey == top_) &&
                   (wing_.roof() == castle::Wing::GABLE_EAST ||
                    wing_.roof() == castle::Wing::GABLE_SOUTH)),
        vaulted_(wing_.has_vault() || (storey < 0 && storey < top_)),
        plain_(castle.buried() ||
               (!hall_ && (storey <= 0 || wing_.floors() < 3))),
        low_(FloorOf(castle, storey)),
        high_(hall_ ? low_ + wing_.hall()
                    : low_ + castle.storey() - (open_roof_ ? 0.0f : kThick)),
        in_{.x0 = castle.x() + wing_.in().x0() + wing_.wall(),
            .z0 = castle.z() + wing_.in().z0() + wing_.wall(),
            .x1 = castle.x() + wing_.in().x1() - wing_.wall(),
            .z1 = castle.z() + wing_.in().z1() - wing_.wall()},
        over_(wing_.wild()      ? quarry.rock
              : plain_ || hall_ ? quarry.stone
                                : quarry.plaster) {}

  void Build() {
    AddWalls();
    AddOwnFloor();
    if (wing_.wild()) {
      AddRock();
      return;
    }
    if (hall_) {
      AddGalleries();
    }
    if (wing_.has_vault()) {
      AddVault(main_, quarry_, BaysOf(wing_.vault(), in_, low_), high_, true);
      AddPiers();
    } else if (vaulted_) {
      AddVault(main_, quarry_,
               BaysByPillars(castle_, plan_, storey_, in_, high_), high_,
               false);
    } else if (!hall_ && storey_ < top_) {
      AddFloor(main_, storeys_, storey_ + 1, in_, std::nullopt, false,
               quarry_.wood, quarry_.wood);
    } else if (!hall_ && !open_roof_) {
      AddCeiling();
    }
    if (open_roof_) {
      AddRafters(main_, quarry_, castle_, wing_);
      AddGableInsides();
    } else if (!vaulted_) {
      AddBeams();
    }
    AddFlights();
  }

 private:
  bool Has(const CastleWall& wall) const {
    return in_.Has((wall.from.x + wall.to.x) / 2.0f,
                   (wall.from.z + wall.to.z) / 2.0f);
  }

  void AddWalls() {
    uint32_t seed = 100u * static_cast<uint32_t>(index_) +
                    1000u * static_cast<uint32_t>(storey_ + 2);
    int side = 0;
    for (const CastleWall& wall : plan_.walls) {
      if (wall.wing == index_) {
        const bool corners = side % 2 == 0;
        const float end = corners ? wall.thickness : 0.0f;
        AddWall(wall, false, end, wall.length() - end, seed += 7);
        ++side;
      }
      if (wall.kind == CastleWall::Kind::kPartition && wall.low < low_ + 0.1f &&
          wall.high > low_ + 1.0f && Has(wall)) {
        AddWall(wall, true, 0.0f, wall.length(), seed += 7);
        AddWall(wall, false, 0.0f, wall.length(), seed += 7);
      }
      if (wall.kind == CastleWall::Kind::kRail && wall.low > low_ - 0.1f &&
          wall.low < high_ - 0.5f && Has(wall)) {
        AddRail(main_, quarry_, wall);
      }
    }
  }

  // The left or the right face of a wall, from u0 to u1 along it.
  void AddWall(const CastleWall& wall, bool left, float u0, float u1,
               uint32_t seed) {
    const WallFrame frame = FaceOf(wall, left);
    FaceShape shape{.u0 = u0,
                    .u1 = u1,
                    .v0 = low_,
                    .v1 = high_,
                    .step_u = kTile,
                    .step_v = kTile};
    for (std::size_t k = 0; k < wall.openings.size(); ++k) {
      const CastleOpening& opening = wall.openings[k];
      if (opening.sill <= high_ - 0.5f && opening.top >= low_ + 0.5f) {
        shape.gaps.push_back(Dress(opening, frame, wall.thickness,
                                   seed + static_cast<uint32_t>(k)));
      }
    }
    for (const CastleFitting& fitting : plan_.fittings) {
      if (fitting.kind == castle::Fitting::NICHES && !wing_.wild()) {
        AddNiches(frame, fitting, shape);
      }
    }
    Skin skin = over_;
    skin.shift = {11.0f * static_cast<float>(seed % 97), 0.0f};
    skin.foot = 0.62f;
    skin.head = 0.7f;
    if (plain_) {
      AddOver(frame, shape, skin, seed);
    } else {
      AddPanelled(frame, shape, skin, seed);
    }
  }

  // Of stone or of plaster, by the room.
  void AddOver(const WallFrame& frame, const FaceShape& face, const Skin& skin,
               uint32_t seed) {
    if (skin.stuff == Stuff::kAshlar) {
      AddStones(main_, frame, face, quarry_.blocks, skin, seed);
    } else {
      AddFace(main_, frame, face, skin);
    }
  }

  // Cuts those of a fitting on this face into it.
  void AddNiches(const WallFrame& frame, const CastleFitting& fitting,
                 FaceShape& shape) {
    int k = 0;
    for (const Gap& gap : NicheGaps(frame, fitting)) {
      if (gap.middle - gap.half < shape.u0 + 0.1f ||
          gap.middle + gap.half > shape.u1 - 0.1f || gap.sill < shape.v0 ||
          gap.top > shape.v1) {
        continue;
      }
      const Vector3 at = frame.At(gap.middle, gap.sill, 0.0f);
      const auto seed = static_cast<uint32_t>(
          static_cast<int32_t>(4000.0f + 17.0f * at.x + 53.0f * at.z) + ++k);
      AddNiche(works_, quarry_, frame, gap, seed);
      shape.gaps.push_back(gap);
    }
  }

  // Square ones at the ends of the partitions, under the ribs of the vault.
  void AddPiers() {
    std::vector<Vector2> built;
    const float spring = low_ + wing_.vault().spring();
    for (const CastleWall& wall : plan_.walls) {
      if (wall.kind != CastleWall::Kind::kPartition || !Has(wall)) {
        continue;
      }
      const float half = wall.thickness / 2.0f + 0.11f;
      for (const auto& end : {wall.from, wall.to}) {
        const Vector2 at{end.x, end.z};
        if (std::ranges::any_of(built, [at](Vector2 other) {
              return Vector2Distance(other, at) < 0.5f;
            })) {
          continue;
        }
        built.push_back(at);
        const auto box = [&](float from, float to, float out,
                             const Skin& skin) {
          AddBox(main_, {at.x, low_ + (from + to) / 2.0f, at.y},
                 {half + out, (to - from) / 2.0f, half + out}, 0.0f, skin);
        };
        const float head = spring - low_;
        box(0.0f, 0.3f, 0.09f, quarry_.trim);
        box(0.3f, head - 0.34f, 0.0f, quarry_.stone);
        box(head - 0.34f, head - 0.18f, 0.06f, quarry_.trim);
        box(head - 0.18f, head + 0.02f, 0.14f, quarry_.trim);
        box(head + 0.02f, high_ - low_, 0.0f, quarry_.stone);
      }
    }
  }

  void AddRock() {
    std::vector<Vector2> doors;
    doors.reserve(plan_.walk.doorways.size());
    for (const Doorway& door : plan_.walk.doorways) {
      doors.push_back({door.x, door.z});
    }
    AddCave(works_, quarry_,
            {.room = {in_.x0, in_.z0, in_.x1 - in_.x0, in_.z1 - in_.z0},
             .floor = low_,
             .spring = low_ + wing_.vault().spring(),
             .crown = high_,
             .doors = doors},
            static_cast<uint32_t>(index_));
  }

  // Returns the gap that the opening leaves in the face.
  Gap Dress(const CastleOpening& opening, const WallFrame& frame,
            float thickness, uint32_t seed) {
    const Gap gap = GapOf(opening);
    if (!opening.window()) {
      DressArch(works_, quarry_, frame, gap);
      return gap;
    }
    DressInside(main_, quarry_, frame, opening, gap, thickness, seed);
    const Gap splayed =
        gap.Inside(opening.kind == CastleOpening::Kind::kSlit ? -0.35f : -0.3f);
    const float v = (splayed.sill + splayed.top) / 2.0f;
    daylight_.push_back({.at = frame.At(splayed.middle, v, 0.15f),
                         .in = frame.Out(splayed.middle),
                         .area = opening.width * (opening.top - opening.sill)});
    return splayed;
  }

  // Stone or plaster over a dado of oak.
  void AddPanelled(const WallFrame& frame, FaceShape face, const Skin& skin,
                   uint32_t seed) {
    const float panels = hall_ ? 2.7f : 1.15f;
    const float rail = low_ + panels;
    FaceShape dado = face;
    dado.v1 = rail;
    Skin oak = quarry_.wood;
    oak.tint = Shade(oak.tint, 0.85f);
    AddFace(main_, frame, dado, oak);
    face.v0 = rail;
    AddOver(frame, face, skin, seed);
    for (const Vector2& run : Runs(face.u0, face.u1, rail, face.gaps)) {
      AddMould(
          main_, frame, std::vector<Vector2>{{run.x, rail}, {run.y, rail}},
          false,
          std::vector<Vector2>{
              {-0.05f, 0.0f}, {-0.04f, 0.05f}, {0.03f, 0.07f}, {0.05f, 0.0f}},
          quarry_.wood);
      const int stiles = std::max(1, static_cast<int>((run.y - run.x) / 0.9f));
      for (int k = 0; k <= stiles; ++k) {
        const float u =
            std::lerp(run.x + 0.06f, run.y - 0.06f,
                      static_cast<float>(k) / static_cast<float>(stiles));
        const Vector3 at = frame.At(u, low_ + panels / 2.0f, 0.01f);
        const Vector3 out = frame.Out(u);
        AddBox(main_, at, {0.05f, panels / 2.0f - 0.03f, 0.02f},
               std::atan2(out.x, out.z), quarry_.wood);
      }
    }
  }

  bool OnCarpet(float x, float z) const {
    return std::ranges::any_of(
        plan_.fittings, [&](const CastleFitting& fitting) {
          if (fitting.kind != castle::Fitting::CARPET) {
            return false;
          }
          const FittingFrame frame = FittingFrame::Of(fitting);
          const Vector3 to{x - frame.foot.x, 0.0f, z - frame.foot.z};
          return std::abs(Vector3DotProduct(to, frame.right)) <
                     fitting.width / 2.0f &&
                 std::abs(Vector3DotProduct(to, frame.ahead)) <
                     fitting.depth / 2.0f;
        });
  }

  void AddOwnFloor() {
    if (castle_.buried() && !wing_.wild()) {
      AddWornFloor(
          works_, quarry_,
          {.room = {in_.x0, in_.z0, in_.x1 - in_.x0, in_.z1 - in_.z0},
           .height = low_ + 0.015f,
           .open = [this](float x,
                          float z) { return storeys_.GroundOpen(x, z); },
           .carpet = [this](float x, float z) { return OnCarpet(x, z); }},
          400u + static_cast<uint32_t>(index_));
      return;
    }
    const Skin& floor = wing_.wild()            ? quarry_.rock
                        : storey_ <= 0 || hall_ ? quarry_.flags
                                                : quarry_.wood;
    AddFloor(main_, storeys_, storey_, in_,
             storey_ == 0 ? std::optional<float>(low_ + 0.015f) : std::nullopt,
             true, floor, quarry_.trim);
  }

  // Galleries and daises are separate storeys in a hall.
  void AddGalleries() {
    for (const int other : storeys_.storeys()) {
      const std::optional<float> height =
          other > storey_ ? HeightInHall(other) : std::nullopt;
      if (!height) {
        continue;
      }
      const bool raised = *height < low_ + 2.0f;
      AddFloor(main_, storeys_, other, in_, std::nullopt, true,
               raised ? quarry_.flags : quarry_.wood,
               raised ? quarry_.trim : quarry_.wood);
      if (!raised) {
        AddFloor(main_, storeys_, other, in_, std::nullopt, false, quarry_.wood,
                 quarry_.wood);
      }
    }
  }

  std::optional<float> HeightInHall(int storey) const {
    for (const castle::Slab& slab : castle_.slabs()) {
      const float x = castle_.x() + (slab.in().x0() + slab.in().x1()) / 2.0f;
      const float z = castle_.z() + (slab.in().z0() + slab.in().z1()) / 2.0f;
      if (slab.storey() == storey && !slab.hole() && in_.Has(x, z)) {
        return storeys_.Height(storey, x, z);
      }
    }
    return std::nullopt;
  }

  void AddCeiling() {
    for (const float x : Steps(in_.x0, in_.x1 - 0.1f, kTile)) {
      const float to = std::min(x + kTile, in_.x1);
      for (const float z : Steps(in_.z0, in_.z1 - 0.1f, kTile)) {
        const float down = std::min(z + kTile, in_.z1);
        main_.AddFlat({x, high_, z}, {to, high_, z}, {to, high_, down},
                      {x, high_, down}, {0, -1, 0}, quarry_.wood);
      }
    }
  }

  // Over the walls, up to the roof.
  void AddGableInsides() {
    for (const CastleWall& wall : plan_.walls) {
      const bool along_x = wall.from.z == wall.to.z;
      if (wall.wing != index_ ||
          along_x != (wing_.roof() == castle::Wing::GABLE_SOUTH)) {
        continue;
      }
      const float end = along_x ? wall.thickness : 0.0f;
      const float length = wall.length();
      // As high as the roof is over the walls' inner faces.
      const float shoulder =
          2.0f * wing_.rise() * wall.thickness / length - 0.3f;
      FaceShape gable{.u0 = end,
                      .u1 = length - end,
                      .v0 = high_,
                      .v1 = high_,
                      .crest = {{end, high_ + shoulder},
                                {length / 2.0f, high_ + wing_.rise() - 0.1f},
                                {length - end, high_ + shoulder}},
                      .step_u = kTile,
                      .step_v = kTile};
      for (const CastleOpening& opening : wall.openings) {
        if (opening.kind == CastleOpening::Kind::kRose) {
          gable.gaps.push_back(GapOf(opening).Inside(-0.3f));
        }
      }
      AddOver(FaceOf(wall, false), gable, over_,
              static_cast<uint32_t>(31 * index_) + (along_x ? 5u : 3u) +
                  static_cast<uint32_t>(std::abs(wall.from.x + wall.from.z)));
    }
  }

  // Across the shorter way.
  void AddBeams() {
    const bool across_x = in_.x1 - in_.x0 < in_.z1 - in_.z0;
    const float length = across_x ? in_.z1 - in_.z0 : in_.x1 - in_.x0;
    const float v = high_ - 0.17f;
    const int beams = static_cast<int>(length / 3.2f);
    for (int k = 0; k < beams; ++k) {
      const float along =
          length * (static_cast<float>(k) + 0.5f) / static_cast<float>(beams);
      if (across_x) {
        AddBeamWhereCarried({in_.x0, v, in_.z0 + along},
                            {in_.x1, v, in_.z0 + along});
      } else {
        AddBeamWhereCarried({in_.x0 + along, v, in_.z0},
                            {in_.x0 + along, v, in_.z1});
      }
    }
  }

  // Leaves out the parts of a beam without a floor over it.
  void AddBeamWhereCarried(Vector3 a, Vector3 b) {
    constexpr int kParts = 24;
    const auto carried = [&](float share) {
      const Vector3 at = Vector3Lerp(a, b, share);
      return storey_ == top_ || storeys_.Height(storey_ + 1, at.x, at.z);
    };
    float from = -1.0f;
    for (int part = 0; part <= kParts; ++part) {
      const float share = static_cast<float>(part) / kParts;
      const bool on =
          part < kParts && carried(share + 0.5f / static_cast<float>(kParts));
      if (on && from < 0.0f) {
        from = share;
      } else if (!on && from >= 0.0f) {
        AddBeam(main_, Vector3Lerp(a, b, from), Vector3Lerp(a, b, share), 0.15f,
                0.18f, quarry_.wood);
        from = -1.0f;
      }
    }
  }

  // The stairs up to the next storey.
  void AddFlights() {
    for (const castle::Steps& flight : castle_.steps()) {
      const castle::Rect& at = flight.in();
      if (flight.storey() == storey_ + 1 &&
          in_.Has(castle_.x() + (at.x0() + at.x1()) / 2.0f,
                  castle_.z() + (at.z0() + at.z1()) / 2.0f)) {
        AddFlight(main_, quarry_, castle_, flight);
      }
    }
  }

  Works& works_;
  Masonry& main_;
  const Quarry& quarry_;
  const castle::Castle& castle_;
  const CastlePlan& plan_;
  const Storeys& storeys_;
  std::vector<Daylight>& daylight_;
  const castle::Wing& wing_;
  int index_;
  int storey_;
  int top_;
  bool hall_;
  bool open_roof_;
  bool vaulted_;
  // Of bare stone.
  bool plain_;
  // In meters over the sea.
  float low_;
  float high_;
  // Between the inner faces of the walls.
  Inner in_;
  const Skin& over_;
};

}  // namespace

void AddRooms(Works& works, const Quarry& quarry, const castle::Castle& castle,
              const CastlePlan& plan, const Storeys& storeys, int index,
              int storey, std::vector<Daylight>& daylight) {
  WingRooms(works, quarry, castle, plan, storeys, index, storey, daylight)
      .Build();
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
                            (0.4f + 0.6f * std::max(turned, 0.0f)));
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

void Bake(Works& works, const std::vector<Lamp>& lamps,
          const std::vector<Daylight>& daylight, const CastlePlan& plan,
          const std::vector<Blocker>& blockers, float tallest) {
  constexpr float kMargin = 0.5f;
  Vector3 low{1e9f, 1e9f, 1e9f};
  Vector3 high = Vector3Negate(low);
  for (int k = 0; k < works.main.corners(); ++k) {
    low = Vector3Min(low, works.main.At(k));
    high = Vector3Max(high, works.main.At(k));
  }
  std::vector<Blocker> here;
  std::ranges::copy_if(
      blockers, std::back_inserter(here), [&](const Blocker& blocker) {
        const Vector3 at = blocker.middle;
        return at.x > low.x - kMargin && at.x < high.x + kMargin &&
               at.y > low.y - kMargin && at.y < high.y + kMargin &&
               at.z > low.z - kMargin && at.z < high.z + kMargin;
      });
  KeptLight light(RoomLight(lamps, daylight, plan, std::move(here), tallest));
  works.main = Refined(works.main, [&](Vector3 at, Vector3 normal) {
    return light.At(at, normal);
  });
  for (Masonry* masonry : {&works.main, &works.fine}) {
    for (int k = 0; k < masonry->corners(); ++k) {
      light.Bake(*masonry, k);
    }
  }
}

void BakeWithin(Masonry& masonry, const std::vector<Lamp>& lamps,
                const std::vector<Daylight>& daylight,
                const castle::Castle& castle, const CastlePlan& plan,
                const std::vector<Blocker>& blockers) {
  // Made for the first corner in a room, which most parts have none of.
  std::optional<KeptLight> light;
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
      if (!light) {
        light.emplace(
            RoomLight(lamps, daylight, plan, blockers, castle.storey()));
      }
      light->Bake(masonry, k);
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
