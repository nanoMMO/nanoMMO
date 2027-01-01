#include "client/scenery/falls.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/glsl.h"
#include "client/render/steps.h"
#include "client/render/triangles.h"

namespace nanommo {

namespace {

// In meters across and along the hill's top, and in seconds along the fall.
constexpr float kAcross = 0.5f;
constexpr float kAlong = 0.5f;
constexpr float kTick = 0.05f;
// In meters over the bed, clear of the cliff, up the hill and under the sea.
constexpr float kOver = 0.12f;
constexpr float kClear = 0.2f;
constexpr float kSource = 12.0f;
constexpr float kUnder = 0.1f;
// In meters the ground can dip on the hill's top before it's the cliff.
constexpr float kDrop = 0.3f;
// In m/s², and in m/s across the hill's top.
constexpr float kPull = 9.8f;
constexpr float kRunning = 1.2f;
// In meters along the stream's top before its lip, where the water speeds up
// to Falls::kLeaving, and where its curve over the lip begins.
constexpr float kRushing = 4.0f;
constexpr float kBends = 0.7f;
// Around the body of a fall. Even, for its two sides to meet.
constexpr int kRound = 20;
// Depth of the body to the front and to the back, as shares of its width, and
// the meters down in which it gets there.
constexpr float kFront = 0.3f;
constexpr float kBack = 0.12f;
constexpr float kFills = 1.6f;
// In meters, how far the lip's middle is ahead of its two ends.
constexpr float kBowed = 0.8f;
// In meters over the water it lands in, where the body spreads into foam.
constexpr float kFoot = 2.2f;
// Of a fall from an island that lands, how much is spray at its foot.
constexpr float kLands = 0.5f;
// In m/s, where the drag of the air holds the fall.
constexpr float kFastest = 15.0f;
// Of the way to the edge of a sheet, where the shader lets the water end. The
// body of a fall is as wide as that at its lip.
constexpr float kEnds = 0.85f;

void Set(Shader shader, const char* name, const void* value, int type) {
  SetShaderValue(shader, GetShaderLocation(shader, name), value, type);
}

void SetColor(Shader shader, const char* name, Color color) {
  const Vector4 normalized = ColorNormalize(color);
  Set(shader, name, &normalized, SHADER_UNIFORM_VEC4);
}

// The time is in seconds.
struct Step {
  float out;
  float y;
  float since;
  // Off the hill's top.
  bool falls;
};

// Speed of a stream in m/s, `left` meters before its curve begins.
float RushAt(float left) {
  return std::lerp(Falls::kLeaving, kRunning,
                   std::clamp(left / kRushing, 0.0f, 1.0f));
}

// Meters down after `t` seconds, up to the fastest in the drag of the air.
float DownAt(float t) {
  return kFastest * kFastest / kPull *
         std::log(std::cosh(kPull * t / kFastest));
}

// From 0 on level ground to 1 at the end of a long fall.
float FastAt(float speed) {
  return std::clamp((speed - kRunning) / (kFastest - kRunning), 0.0f, 1.0f);
}

// Meters ahead of where the water left, in the drag of the air.
float AheadAt(float t) { return Falls::kLeaving * t / (1.0f + 0.35f * t); }

// The middle of the stream, from its source to under the sea.
std::vector<Step> Course(const Terrain& terrain, const Fall& fall,
                         const std::vector<float>& acrosses) {
  const auto ground = [&](float out) {
    const auto [x, z] = fall.At(out, 0.0f);
    return terrain.Height(x, z);
  };
  const auto face = [&](float y, float lip) {
    float furthest = lip;
    for (const float across : acrosses) {
      float out = lip - 1.0f;
      while (out < fall.pool) {
        const auto [x, z] = fall.At(out, across);
        if (terrain.Height(x, z) <= y) {
          break;
        }
        out += 0.05f;
      }
      furthest = std::max(furthest, out);
    }
    return furthest;
  };
  std::vector<Step> course;
  const float source = std::min(kSource, 0.8f * fall.back());
  float since = 0.0f;
  for (int k = 0; -source + static_cast<float>(k) * kAlong <= -Fall::kNotch;
       ++k) {
    const float out = -source + static_cast<float>(k) * kAlong;
    const float y = ground(out) + kOver;
    if (!course.empty() && y < course.back().y - kDrop) {
      break;
    }
    course.push_back({out, y, since, false});
    since += kAlong / RushAt(-Fall::kNotch - out);
  }
  const float lip = course.empty() ? fall.height : course.back().y;
  const float edge = course.empty() ? 0.0f : course.back().out;
  const float clear = kClear + kBack * fall.width;
  const auto down = [lip](float t) {
    return std::max(lip - DownAt(t), Terrain::kSeaLevel - kUnder);
  };
  // As fast as it takes to clear the cliff in one arc.
  constexpr float kMost = 2.2f * Falls::kLeaving;
  float leaving = Falls::kLeaving;
  for (float t = kTick; down(t) > Terrain::kSeaLevel; t += kTick) {
    leaving = std::max(leaving, (face(down(t), edge) + clear - edge) /
                                    AheadAt(t) * Falls::kLeaving);
  }
  leaving = std::min(leaving, kMost);
  float out = edge;
  for (float t = kTick;; t += kTick) {
    const float y = down(t);
    out = std::max({out, edge + AheadAt(t) * leaving / Falls::kLeaving,
                    face(y, edge) + clear});
    course.push_back({out, y, since + t, true});
    if (y <= Terrain::kSeaLevel - kUnder) {
      break;
    }
  }
  return course;
}

// UnloadModel frees it, which calls for raylib's memory.
template <typename T>
T* Copied(const std::vector<T>& from) {
  T* to = static_cast<T*>(
      MemAlloc(static_cast<unsigned int>(from.size() * sizeof(T))));
  std::ranges::copy(from, to);
  return to;
}

// Mesh of a stream and its fall, a grid of rows along the water:
//
//   on the land                 in the air
//   -----*----*----*-----        .-*--*--*-.      front
//                               *           *
//                                `-*--*--*-'      back
class Sheets {
 public:
  // Point of a row, in the order of the columns.
  struct Drop {
    Vector3 at{};
    Vector3 normal{};
    // From the middle, in meters, which counts the depth of a fall's body too,
    // for strokes and foam to keep their width around its sides.
    float across = 0.0f;
    // From the middle at 0 to the edge at 1.
    float side = 0.0f;
    // In meters, how far the water surges out along the normal.
    float surge = 0.0f;
  };
  struct Row {
    std::vector<Drop> drops;
    // From 0 to 1, over the foot of a fall.
    float foot = 0.0f;
    // A closed body, whose sides the shader leaves whole.
    bool closed = false;
    float since = 0.0f;
    // From 0 to 1, by FastAt().
    float fast = 0.0f;
    float thinned = 0.0f;
    float spring = 1.0f;
  };
  // Of a triangle, on level water.
  struct Point {
    Drop drop;
    float since = 0.0f;
    float fast = 0.0f;
  };

  void Add(std::span<const Point> points) {
    for (std::size_t k = 0; k < points.size(); ++k) {
      indices_.push_back(static_cast<uint16_t>(positions_.size() / 3));
      Add(points[k].drop, {.since = points[k].since, .fast = points[k].fast},
          static_cast<int>(k % 3));
    }
  }

  void Add(const std::vector<Row>& rows) {
    if (rows.front().closed) {
      boxes_.push_back(Around(rows));
    }
    const int first = static_cast<int>(positions_.size() / 3);
    const int across = static_cast<int>(rows.front().drops.size());
    for (std::size_t k = 0; k < rows.size(); ++k) {
      for (int j = 0; j < across; ++j) {
        Add(rows[k].drops[j], rows[k],
            (static_cast<int>(k) % 3 + 3 - j % 3) % 3);
      }
    }
    for (int k = 0; k + 1 < static_cast<int>(rows.size()); ++k) {
      for (int j = 0; j + 1 < across; ++j) {
        const int a = first + k * across + j;
        const int b = a + across;
        for (const int i : {a, b, a + 1, a + 1, b, b + 1}) {
          indices_.push_back(static_cast<uint16_t>(i));
        }
      }
    }
  }

  std::optional<Model> Load(Shader shader) const {
    if (indices_.empty()) {
      return std::nullopt;
    }
    Mesh mesh{};
    mesh.vertexCount = static_cast<int>(positions_.size() / 3);
    mesh.triangleCount = static_cast<int>(indices_.size() / 3);
    mesh.vertices = Copied(positions_);
    mesh.texcoords = Copied(uvs_);
    mesh.texcoords2 = Copied(feet_);
    mesh.normals = Copied(normals_);
    mesh.colors = Copied(colors_);
    mesh.tangents = Copied(corners_);
    mesh.indices = Copied(indices_);
    UploadMesh(&mesh, false);
    FreeCopies(&mesh);
    Model model = LoadModelFromMesh(mesh);
    model.materials[0].shader = shader;
    return model;
  }

  // Around the closed bodies, with their surges.
  const std::vector<BoundingBox>& boxes() const { return boxes_; }

 private:
  static BoundingBox Around(const std::vector<Row>& rows) {
    const Vector3& first = rows.front().drops.front().at;
    BoundingBox box{first, first};
    for (const Row& row : rows) {
      for (const Drop& drop : row.drops) {
        box.min =
            Vector3Min(box.min, Vector3SubtractValue(drop.at, drop.surge));
        box.max = Vector3Max(box.max, Vector3AddValue(drop.at, drop.surge));
      }
    }
    return box;
  }

  // `nth` is the corner of its triangles.
  void Add(const Drop& drop, const Row& row, int nth) {
    positions_.insert(positions_.end(), {drop.at.x, drop.at.y, drop.at.z});
    uvs_.insert(uvs_.end(), {row.since, drop.across});
    feet_.insert(feet_.end(), {row.foot, row.closed ? 1.0f : 0.0f});
    normals_.insert(normals_.end(),
                    {drop.normal.x, drop.normal.y, drop.normal.z});
    corners_.insert(corners_.end(),
                    {nth == 0 ? 1.0f : 0.0f, nth == 1 ? 1.0f : 0.0f,
                     nth == 2 ? 1.0f : 0.0f, drop.surge});
    for (const float value : {row.fast, drop.side, row.thinned, row.spring}) {
      colors_.push_back(static_cast<unsigned char>(255.0f * value));
    }
  }

  std::vector<float> positions_;
  std::vector<float> uvs_;
  std::vector<float> feet_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  // 1 at one corner of each triangle, for the view for nerds, and the surge.
  std::vector<float> corners_;
  std::vector<uint16_t> indices_;
  std::vector<BoundingBox> boxes_;
};

// Where the middle of a fall is after it left the land, in the plane of its
// way out.
struct Drip {
  Vector3 at;
  float since = 0.0f;
  // From 0 to 1, how much of it is spray, and over the foot.
  float thinned = 0.0f;
  float foot = 0.0f;
};

// The edge that a stream runs over, in meters ahead of its middle, by the
// columns from its left to its right end.
using Lip = std::array<float, kRound / 2 + 1>;

// From where the water ends on the left, at -kEnds, to the right.
float SideOf(int column) {
  return -kEnds * std::cos(2.0f * PI * static_cast<float>(column) / kRound);
}

Lip Bow() {
  Lip lip{};
  for (int j = 0; j < static_cast<int>(lip.size()); ++j) {
    lip[j] = -kBowed * SideOf(j) * SideOf(j);
  }
  return lip;
}

// In m/s, `t` seconds after it left the land.
float SpeedAt(float t) {
  return std::hypot(Falls::kLeaving,
                    kFastest * std::tanh(kPull * t / kFastest));
}

// Of its width at the lip. A fall draws together as it speeds up, and spreads
// where it thins out and over its foot.
float WideAt(float fallen, const Drip& drip) {
  constexpr float kDrawn = 0.22f;
  constexpr float kWithin = 9.0f;
  return 1.0f - kDrawn * (1.0f - std::exp(-3.0f * fallen / kWithin)) +
         0.45f * drip.thinned + 0.5f * drip.foot * drip.foot;
}

// The body of a fall around `drips`. `out` is its way on the ground, and it's
// `width` wide at the lip.
std::vector<Sheets::Row> BodyOf(const std::vector<Drip>& drips, Vector2 out,
                                float width, const Lip& lip) {
  const Vector3 right{-out.y, 0.0f, out.x};
  std::vector<Sheets::Row> rows;
  for (std::size_t k = 0; k < drips.size(); ++k) {
    const Drip& drip = drips[k];
    const Vector3 down = Vector3Normalize(
        Vector3Subtract(drips[std::min(k + 1, drips.size() - 1)].at,
                        drips[k > 0 ? k - 1 : 0].at));
    const Vector3 front = Vector3CrossProduct(right, down);
    const float fallen = drips.front().at.y - drip.at.y;
    const float full = std::clamp(fallen / kFills, 0.0f, 1.0f);
    const float eased = full * full * (3.0f - 2.0f * full);
    const float spread = drip.foot * drip.foot;
    const float wide = width * WideAt(fallen, drip) / 2.0f;
    const float deep = 1.0f + 1.6f * spread;
    Sheets::Row row{.foot = drip.foot,
                    .closed = true,
                    .since = drip.since,
                    .fast = FastAt(SpeedAt(drip.since - drips.front().since)),
                    .thinned = drip.thinned};
    for (int j = 0; j <= kRound; ++j) {
      // From the left over the front to the right, and back behind.
      const float turn = 2.0f * PI * static_cast<float>(j) / kRound;
      const float side = SideOf(j);
      const float ahead = std::sin(turn);
      const float thick = eased * width * (ahead > 0.0f ? kFront : kBack);
      const Vector3 normal = Vector3Add(
          Vector3Scale(right, side * std::max(thick, 0.02f) / wide),
          Vector3Scale(front, j % kRound == 0   ? 0.0f
                              : 2 * j == kRound ? 0.0f
                              : ahead > 0.0f    ? std::max(ahead, 0.05f)
                                                : std::min(ahead, -0.05f)));
      row.drops.push_back(
          {.at = Vector3Add(
               Vector3Add(drip.at, Vector3Scale({out.x, 0.0f, out.y},
                                                lip[std::min(j, kRound - j)])),
               Vector3Add(Vector3Scale(right, side * wide),
                          Vector3Scale(front, ahead * thick * deep))),
           .normal = Vector3Normalize(normal),
           .across = side * (width / 2.0f +
                             (1.0f - std::abs(ahead)) * eased * width * kFront),
           .side = std::abs(side),
           .surge = eased * width * 0.13f * (1.0f + spread)});
    }
    rows.push_back(std::move(row));
  }
  return rows;
}

// Meters over the still water of a stream.
constexpr float kFilm = 0.03f;

Vector2 OutOf(const SkyStream& stream) {
  return {std::sin(2.0f * PI * stream.facing),
          -std::cos(2.0f * PI * stream.facing)};
}

// Where the island ends under each column of a stream.
Lip LipOf(const SkyIslands& sky, const SkyStream& stream) {
  constexpr float kBefore = 1.8f;
  constexpr float kPast = 0.8f;
  const Vector2 out = OutOf(stream);
  Lip lip{};
  for (int j = 0; j < static_cast<int>(lip.size()); ++j) {
    const float across = SideOf(j) * stream.width / 2.0f;
    float ahead = -kBefore;
    while (ahead < kPast &&
           sky.Out(stream.island, stream.lip.x - across * out.y + ahead * out.x,
                   stream.lip.z + across * out.x + ahead * out.y) < 0.0f) {
      ahead += 0.05f;
    }
    lip[j] = ahead;
  }
  return lip;
}

// The water on top of a floating island, from its spring to where its fall
// begins, cut out of a fine grid:
//
//     .-------.
//    /  pool   `--._________
//   |      *---- along -----*  end, where it bends over the lip
//    \         .--'
//     `-------'
class SkyWater {
 public:
  SkyWater(const SkyIslands& sky, const SkyStream& stream, const Lip& lip)
      : sky_(sky),
        stream_(stream),
        lip_(lip),
        out_(OutOf(stream)),
        spring_{stream.route.front().x, stream.route.front().z},
        end_{stream.lip.x - kBends * out_.x, stream.lip.z - kBends * out_.y},
        first_(Vector2Normalize(
            Vector2Subtract({stream.route[1].x, stream.route[1].z}, spring_))),
        all_(WayTo(end_).along) {}

  // Three for each triangle.
  std::vector<Sheets::Point> Points() const {
    constexpr float kGrid = 0.3f;
    const float reach = stream_.pool + kPastBanks;
    const float side = 0.5f * stream_.width + kPastBanks;
    const Vector2 least =
        Vector2SubtractValue(Vector2Min(Vector2SubtractValue(spring_, reach),
                                        Vector2SubtractValue(end_, side)),
                             1.0f);
    const Vector2 most =
        Vector2AddValue(Vector2Max(Vector2AddValue(spring_, reach),
                                   Vector2AddValue(end_, side)),
                        1.0f);
    const int wide = static_cast<int>((most.x - least.x) / kGrid) + 1;
    const int deep = static_cast<int>((most.y - least.y) / kGrid) + 1;
    struct Corner {
      Vector2 at;
      float off;
    };
    std::vector<Corner> corners;
    for (int j = 0; j <= deep; ++j) {
      for (int i = 0; i <= wide; ++i) {
        const Vector2 at{least.x + kGrid * static_cast<float>(i),
                         least.y + kGrid * static_cast<float>(j)};
        corners.push_back({at, Off(at)});
      }
    }
    std::vector<Sheets::Point> points;
    const auto cut = [&](const std::array<Corner, 3>& whole) {
      std::vector<Vector2> kept;
      for (std::size_t k = 0; k < 3; ++k) {
        const Corner& from = whole[k];
        const Corner& to = whole[(k + 1) % 3];
        if (from.off <= 0.0f) {
          kept.push_back(from.at);
        }
        if ((from.off <= 0.0f) != (to.off <= 0.0f)) {
          kept.push_back(
              Vector2Lerp(from.at, to.at, from.off / (from.off - to.off)));
        }
      }
      for (std::size_t k = 2; k < kept.size(); ++k) {
        for (const Vector2 at : {kept[0], kept[k - 1], kept[k]}) {
          points.push_back(PointAt(at));
        }
      }
    };
    for (int j = 0; j < deep; ++j) {
      for (int i = 0; i < wide; ++i) {
        const Corner* a = &corners[j * (wide + 1) + i];
        const Corner* b = a + wide + 1;
        cut({a[0], b[1], a[1]});
        cut({a[0], b[0], b[1]});
      }
    }
    return points;
  }

  // Seconds that the water takes from the spring to where it bends.
  float lasts() const { return Since(all_); }

 private:
  // Meters past the banks, which hide its sides.
  static constexpr float kPastBanks = 0.5f;
  // Meters it stays inside of the edge beside the lip.
  static constexpr float kInside = 0.45f;

  // Meters from the spring, and to the right of the way.
  struct Way {
    float along;
    float across;
  };

  Way WayTo(Vector2 at) const {
    const std::vector<Place>& route = stream_.route;
    Way nearest{};
    float least = std::numeric_limits<float>::infinity();
    float gone = 0.0f;
    for (std::size_t k = 1; k < route.size(); ++k) {
      const Vector2 from{route[k - 1].x, route[k - 1].z};
      const Vector2 leg = Vector2Subtract({route[k].x, route[k].z}, from);
      const float length = Vector2Length(leg);
      const Vector2 way = Vector2Scale(leg, 1.0f / length);
      const Vector2 off = Vector2Subtract(at, from);
      const float along = std::clamp(Vector2DotProduct(off, way), 0.0f, length);
      const float across = Vector2DotProduct(off, {-way.y, way.x});
      const float away = Vector2Distance(off, Vector2Scale(way, along));
      if (away < least) {
        least = away;
        nearest = {gone + along, std::copysign(away, across)};
      }
      gone += length;
    }
    return nearest;
  }

  // From 0 to 1 over the last meters before the end.
  static float EndsAt(float left) {
    return 1.0f - std::clamp(left / 2.0f, 0.0f, 1.0f);
  }

  float FromSpring(Vector2 at) const {
    return Vector2Distance(at, spring_) - stream_.pool - kPastBanks;
  }

  // Meters from the water, negative in it.
  float Off(Vector2 at) const {
    constexpr float kSoft = 1.2f;
    const Way way = WayTo(at);
    const float pool = FromSpring(at);
    const float brook = std::abs(way.across) - 0.5f * stream_.width -
                        kPastBanks * (1.0f - EndsAt(all_ - way.along));
    // Rounded where the stream leaves the pool.
    const float near = std::max(kSoft - std::abs(pool - brook), 0.0f) / kSoft;
    const float water = std::min(pool, brook) - 0.25f * kSoft * near * near;
    return std::max(water, PastLip(at));
  }

  // Meters past the row where the fall begins, and past the edge beside it.
  float PastLip(Vector2 at) const {
    // Under the first row of the fall.
    constexpr float kUnderFall = 0.05f;
    constexpr float kBeside = 0.5f;
    const Vector2 off = Vector2Subtract(at, end_);
    const float ahead = Vector2DotProduct(off, out_);
    if (ahead < -4.0f) {
      return ahead;
    }
    const float across = Vector2DotProduct(off, {-out_.y, out_.x});
    const float half = 0.5f * stream_.width;
    const float past = std::abs(across) - half;
    const float edge = sky_.Out(stream_.island, at.x, at.y) + kInside;
    if (past >= kBeside) {
      return edge;
    }
    float line = lip_.front();
    for (int j = 1; j < static_cast<int>(lip_.size()); ++j) {
      const float from = half * SideOf(j - 1);
      const float to = half * SideOf(j);
      line = std::lerp(line, lip_[j],
                       std::clamp((across - from) / (to - from), 0.0f, 1.0f));
    }
    return std::lerp(ahead - line - kUnderFall, edge,
                     std::max(past, 0.0f) / kBeside);
  }

  float Since(float along) const {
    constexpr int kParts = 16;
    const float part = along / kParts;
    float since = 0.0f;
    for (int k = 0; k < kParts; ++k) {
      since += part / RushAt(all_ - (static_cast<float>(k) + 0.5f) * part);
    }
    return since;
  }

  Sheets::Point PointAt(Vector2 at) const {
    // Straight in the pool, and along the route from there.
    const Vector2 off = Vector2Subtract(at, spring_);
    const float ahead = Vector2DotProduct(off, first_);
    const float share = std::clamp(ahead / stream_.pool, 0.0f, 1.0f);
    const Way way = WayTo(at);
    const float along = std::lerp(ahead, way.along, share);
    const float across = std::lerp(
        Vector2DotProduct(off, {-first_.y, first_.x}), way.across, share);
    const float left = std::max(all_ - along, 0.0f);
    // The banks show where it comes to the edge, but in a pool.
    const float bank =
        std::clamp(FromSpring(at) + 1.0f, 0.0f, 1.0f) * EndsAt(left);
    return {.drop = {.at = {at.x, stream_.level + kFilm, at.y},
                     .normal = {0.0f, 1.0f, 0.0f},
                     .across = across,
                     .side = bank *
                             std::min(std::abs(across) / (0.5f * stream_.width),
                                      1.0f)},
            .since = Since(along),
            .fast = FastAt(RushAt(left))};
  }

  const SkyIslands& sky_;
  const SkyStream& stream_;
  const Lip& lip_;
  Vector2 out_;
  Vector2 spring_;
  Vector2 end_;
  Vector2 first_;
  float all_;
};

// The fall of a floating island, from the bend of its stream at `since`, into
// the water under it or the pool of `brook`. Without one it parts into spray
// in the air.
std::vector<Drip> FallOf(const Terrain& terrain, const SkyStream& stream,
                         const Brook* brook, float since) {
  // How far down it goes of the way to the ground.
  constexpr float kShare = 0.74f;
  const Vector2 out = OutOf(stream);
  const float level = stream.level + kFilm;
  const auto ground = [&](float ahead) {
    return terrain.Height(stream.lip.x + ahead * out.x,
                          stream.lip.z + ahead * out.y);
  };
  const Place foot = terrain.InWorld(stream.foot);
  const bool wet =
      brook != nullptr || terrain.Height(foot.x, foot.z) < Terrain::kSeaLevel;
  const float drop =
      wet ? level + kUnder -
                (brook != nullptr ? brook->pool.at.y : Terrain::kSeaLevel)
          : kShare * (level - std::max(ground(0.0f), Terrain::kSeaLevel));
  // The wind takes it the rest of the way to the pool.
  Vector2 drift{0.0f, 0.0f};
  if (brook != nullptr) {
    float t = 0.0f;
    while (DownAt(t) < drop) {
      t += kTick;
    }
    const float ahead = AheadAt(t) - kBends;
    drift = {brook->pool.at.x - stream.lip.x - ahead * out.x,
             brook->pool.at.z - stream.lip.z - ahead * out.y};
  }
  std::vector<Drip> drips;
  for (float t = 0.0f;; t += t < 0.8f ? kTick : 3.0f * kTick) {
    const float down = std::min(DownAt(t), drop);
    const float ahead = AheadAt(t) - kBends;
    const float share = down / drop;
    drips.push_back(
        {.at = {stream.lip.x + ahead * out.x + share * share * drift.x,
                level - down,
                stream.lip.z + ahead * out.y + share * share * drift.y},
         .since = since + t,
         .thinned = share * (wet ? kLands : 1.0f),
         .foot = wet ? std::clamp(1.0f - (drop - down) / kFoot, 0.0f, 1.0f)
                     : 0.0f});
    if (down >= drop) {
      return drips;
    }
  }
}

// In meters over the ground, clear of the marks on it.
constexpr float kOverMarks = 0.09f;

// From the middle of the water at 0 to where it ends at kEnds, at a place in
// the pool, the brook or both.
float SideAt(const Brook& brook, float x, float z) {
  float side =
      std::hypot(x - brook.pool.at.x, z - brook.pool.at.z) / brook.pool.radius;
  for (const Brook::Step& step : brook.steps) {
    const Vector2 off{x - step.at.x, z - step.at.z};
    const float right = Vector2DotProduct(off, {-step.way.y, step.way.x});
    side = std::min(
        side, Vector2Length(off) / (right > 0.0f ? step.right : step.left));
  }
  return std::min(kEnds * side, 1.0f);
}

// The pool of a brook, in rings out from where the fall comes down. Its foam
// goes the same way. It's level up to its banks, and over the ground past them.
std::vector<Sheets::Row> PoolOf(const Terrain& terrain, const Brook& brook) {
  constexpr int kSides = 36;
  constexpr float kRing = 0.4f;
  // In m/s, at the foot of the fall and at the banks.
  constexpr float kNear = 3.4f;
  constexpr float kFar = 0.7f;
  const float reach = brook.pool.radius / kEnds;
  const int rings = static_cast<int>(std::ceil(reach / kRing));
  std::vector<Sheets::Row> rows;
  float since = 0.0f;
  for (int k = 0; k <= rings; ++k) {
    const float share = static_cast<float>(k) / static_cast<float>(rings);
    const float out = std::max(share * reach, 0.05f);
    // From 1 under the fall to 0 at the banks.
    const float churned = 1.0f - std::clamp((share - 0.5f) / 0.35f, 0.0f, 1.0f);
    const float speed = std::lerp(kFar, kNear, churned);
    // Up to where the shader would let the foot of a fall fray.
    Sheets::Row row{
        .foot = 0.52f * churned, .since = since, .fast = FastAt(speed)};
    for (int j = 0; j <= kSides; ++j) {
      const float turn = 2.0f * PI * (static_cast<float>(j) / kSides - 0.5f);
      const float x = brook.pool.at.x + out * std::cos(turn);
      const float z = brook.pool.at.z + out * std::sin(turn);
      const float y = out < brook.pool.radius
                          ? brook.pool.at.y
                          : terrain.Height(x, z) + Brook::kFull;
      row.drops.push_back({.at = {x, y, z},
                           .normal = {0.0f, 1.0f, 0.0f},
                           .across = 0.7f * turn * brook.pool.radius,
                           .side = SideAt(brook, x, z)});
    }
    rows.push_back(std::move(row));
    since += reach / static_cast<float>(rings) / speed;
  }
  return rows;
}

// A brook over the ground, from inside its pool.
std::vector<Sheets::Row> RowsOf(const Terrain& terrain, const Brook& brook) {
  constexpr int kColumns = 6;
  constexpr float kIn = 0.8f;
  const auto start =
      std::ranges::find_if(brook.steps, [&](const Brook::Step& step) {
        return std::hypot(step.at.x - brook.pool.at.x,
                          step.at.z - brook.pool.at.z) >
               brook.pool.radius - kIn;
      });
  std::vector<Sheets::Row> rows;
  float since = 0.0f;
  for (std::size_t k = start - brook.steps.begin(); k < brook.steps.size();
       ++k) {
    const Brook::Step& step = brook.steps[k];
    const Brook::Step& next =
        brook.steps[std::min(k + 1, brook.steps.size() - 1)];
    const float along = Vector3Distance(step.at, next.at);
    const float slope =
        along > 0.0f ? std::max(step.at.y - next.at.y, 0.0f) / along : 0.0f;
    const float speed =
        std::lerp(0.8f, 5.0f, std::clamp(slope / 0.8f, 0.0f, 1.0f));
    Sheets::Row row{.since = since, .fast = FastAt(speed)};
    for (int j = 0; j <= kColumns; ++j) {
      const float side = 2.0f * static_cast<float>(j) / kColumns - 1.0f;
      const float across =
          side * (side < 0.0f ? step.left : step.right) / kEnds;
      const float x = step.at.x - across * step.way.y;
      const float z = step.at.z + across * step.way.x;
      const float in_pool =
          kEnds * std::hypot(x - brook.pool.at.x, z - brook.pool.at.z) /
          brook.pool.radius;
      row.drops.push_back({.at = {x, terrain.Height(x, z) + kOverMarks, z},
                           .normal = {0.0f, 1.0f, 0.0f},
                           .across = across,
                           .side = std::min(std::abs(side), in_pool)});
    }
    rows.push_back(std::move(row));
    since += along / speed;
  }
  return rows;
}

}  // namespace

Falls::Falls(const Terrain& terrain, const Look& look,
             std::span<const Brook> brooks)
    : shader_(LoadGlslFiles("fall.vert", "fall.frag")) {
  Sheets land;
  const Lip bow = Bow();
  for (const Fall& fall : terrain.shape().falls) {
    const int columns =
        std::max(2, static_cast<int>(std::ceil(fall.width / kAcross)));
    std::vector<float> acrosses;
    for (int j = 0; j <= columns; ++j) {
      acrosses.push_back(fall.width * (static_cast<float>(j) / columns - 0.5f));
    }
    const std::vector<Step> course = Course(terrain, fall, acrosses);
    const Vector3 right = {std::cos(fall.facing), 0.0f, std::sin(fall.facing)};
    const auto at = [&](const Step& step, float across) {
      const auto [x, z] = fall.At(step.out, across);
      return Vector3{x, step.y, z};
    };
    std::vector<Sheets::Row> rows;
    std::vector<Drip> drips;
    float along = 0.0f;
    for (std::size_t k = 0; k < course.size(); ++k) {
      const Step& step = course[k];
      if (k > 0) {
        along += Vector3Distance(at(step, 0.0f), at(course[k - 1], 0.0f));
      }
      const bool leaves = k + 1 < course.size() && course[k + 1].falls;
      if (step.falls || leaves) {
        drips.push_back(
            {.at = at(step, 0.0f),
             .since = step.since,
             .foot = std::clamp(
                 1.0f - (step.y - Terrain::kSeaLevel + kUnder) / kFoot, 0.0f,
                 1.0f)});
      }
      if (step.falls) {
        continue;
      }
      Sheets::Row row{.since = step.since,
                      .fast = FastAt(RushAt(-Fall::kNotch - step.out)),
                      .spring = std::clamp(along / 3.0f, 0.0f, 1.0f)};
      // The columns of the body, and one past each end of them.
      for (int j = -1; j <= kRound / 2 + 1; ++j) {
        const int column = std::clamp(j, 0, kRound / 2);
        const float side = j == column ? SideOf(j) : j < 0 ? -1.0f : 1.0f;
        const float across = side * fall.width / 2.0f;
        const float bowed =
            std::clamp(1.0f + (step.out + Fall::kNotch) / 2.0f, 0.0f, 1.0f);
        const Step bent{.out = step.out + bowed * bow[column], .y = step.y};
        row.drops.push_back({.at = at(bent, across),
                             .normal = {0.0f, 1.0f, 0.0f},
                             .across = across,
                             .side = std::abs(side)});
      }
      rows.push_back(std::move(row));
    }
    if (rows.size() > 1) {
      land.Add(rows);
    }
    land.Add(BodyOf(drips, {std::sin(fall.facing), -std::cos(fall.facing)},
                    fall.width, bow));
    const Vector3 in =
        at(course[course.size() >= 2 ? course.size() - 2 : 0], 0.0f);
    plunges_.push_back({.at = {in.x, Terrain::kSeaLevel, in.z},
                        .across = Vector3Scale(right, fall.width / 2.0f)});
  }
  for (const Brook& brook : brooks) {
    land.Add(PoolOf(terrain, brook));
    if (const std::vector<Sheets::Row> rows = RowsOf(terrain, brook);
        rows.size() > 1) {
      land.Add(rows);
    }
    const Vector2 out = OutOf(terrain.sky()->streams()[brook.stream]);
    plunges_.push_back({.at = brook.pool.at,
                        .across = Vector3Scale({-out.y, 0.0f, out.x},
                                               0.6f * brook.pool.radius)});
  }
  if (const std::optional<Model> model = land.Load(shader_)) {
    land_ = Sheet{.model = *model, .boxes = land.boxes()};
  }
  if (terrain.sky() != nullptr) {
    const std::vector<SkyStream>& streams = terrain.sky()->streams();
    for (std::size_t s = 0; s < streams.size(); ++s) {
      const SkyStream& stream = streams[s];
      Sheets sky;
      const Lip lip = LipOf(*terrain.sky(), stream);
      const auto fed =
          std::ranges::find(brooks, static_cast<int>(s), &Brook::stream);
      const Brook* brook = fed != brooks.end() ? &*fed : nullptr;
      const SkyWater top(*terrain.sky(), stream, lip);
      const std::vector<Drip> drips =
          FallOf(terrain, stream, brook, top.lasts());
      sky.Add(top.Points());
      sky.Add(BodyOf(drips, OutOf(stream), stream.width, lip));
      if (const std::optional<Model> model = sky.Load(shader_)) {
        sky_.push_back({.model = *model,
                        .boxes = sky.boxes(),
                        .island = stream.island,
                        .wet = drips.back().foot > 0.0f});
      }
      const Drip& foot = drips.back();
      if (foot.foot > 0.0f && brook == nullptr) {
        const Vector2 out = OutOf(stream);
        plunges_.push_back({.at = {foot.at.x, Terrain::kSeaLevel, foot.at.z},
                            .across = Vector3Scale({-out.y, 0.0f, out.x},
                                                   0.7f * stream.width)});
      }
    }
  }
  // Two samplers of different types on one unit are an error in WebGL.
  const int slot = DepthLayer::kSlot;
  Set(shader_, "layerDepth", &slot, SHADER_UNIFORM_INT);
  const Liquid& liquid = look.sea;
  SetColor(shader_, "deep", liquid.deep);
  SetColor(shader_, "shallow", liquid.shallow);
  SetColor(shader_, "edge", liquid.edge);
  Set(shader_, "glint", &liquid.glint, SHADER_UNIFORM_FLOAT);
  Set(shader_, "emission", &liquid.emission, SHADER_UNIFORM_FLOAT);
  SetColor(shader_, "crust", liquid.crust);
  Set(shader_, "plate", &liquid.plate, SHADER_UNIFORM_FLOAT);
  SetColor(shader_, "seam", liquid.seam);
  Set(shader_, "seamGlow", &liquid.seam_glow, SHADER_UNIFORM_FLOAT);
}

// UnloadModel leaves the model's shader alone.
Falls::~Falls() {
  if (land_) {
    UnloadModel(land_->model);
  }
  for (const Sheet& sheet : sky_) {
    UnloadModel(sheet.model);
  }
  UnloadShader(shader_);
}

int Falls::triangles() const {
  int triangles = land_ ? land_->model.meshes[0].triangleCount : 0;
  for (const Sheet& sheet : sky_) {
    triangles += sheet.model.meshes[0].triangleCount;
  }
  return triangles;
}

bool Falls::Reached(const Parting& gives, const Raised& raised) {
  return std::ranges::any_of(raised.sheet->boxes, [&](BoundingBox box) {
    box.min.y += raised.lift - raised.settled;
    box.max.y += raised.lift;
    return gives.Reaches(box, false);
  });
}

int Falls::Draw(const Atmosphere& atmosphere, float seconds,
                const Parting* gives, DepthLayer* layer) const {
  if (!land_) {
    return 0;
  }
  const Raised land{.sheet = &*land_};
  return Draw({&land, 1}, atmosphere, seconds, gives, layer);
}

int Falls::DrawSky(const Atmosphere& atmosphere, float seconds,
                   std::span<const float> lifts, const Parting* gives,
                   DepthLayer* layer) const {
  std::vector<Raised> sheets;
  for (const Sheet& sheet : sky_) {
    const float lift = lifts[sheet.island];
    sheets.push_back(
        {.sheet = &sheet, .lift = lift, .settled = sheet.wet ? lift : 0.0f});
  }
  return Draw(sheets, atmosphere, seconds, gives, layer);
}

int Falls::Draw(std::span<const Raised> sheets, const Atmosphere& atmosphere,
                float seconds, const Parting* gives, DepthLayer* layer) const {
  // The values of `drawn` in fall.frag.
  enum class Drawn { kAll, kWhole, kThinned };
  Set(shader_, "sun", atmosphere.sun.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "sunlight", atmosphere.sunlight.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "ambient", atmosphere.ambient.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "fogColor", atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "zenith", atmosphere.zenith.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "fogNear", &atmosphere.fog_near, SHADER_UNIFORM_FLOAT);
  Set(shader_, "fogFar", &atmosphere.fog_far, SHADER_UNIFORM_FLOAT);
  Set(shader_, "seconds", &seconds, SHADER_UNIFORM_FLOAT);
  int draws = 0;
  const auto draw = [&](const Raised& raised, Drawn drawn) {
    const float settling = raised.settled / kLands;
    Set(shader_, "settling", &settling, SHADER_UNIFORM_FLOAT);
    const int part = static_cast<int>(drawn);
    Set(shader_, "drawn", &part, SHADER_UNIFORM_INT);
    DrawModel(raised.sheet->model, {0.0f, raised.lift, 0.0f}, 1.0f, WHITE);
    ++draws;
  };
  rlDrawRenderBatchActive();
  rlDisableBackfaceCulling();

  std::vector<Raised> thinned;
  if (gives != nullptr && layer != nullptr) {
    std::ranges::copy_if(
        sheets, std::back_inserter(thinned),
        [&](const Raised& raised) { return Reached(*gives, raised); });
  }
  if (gives != nullptr && layer != nullptr && !thinned.empty() &&
      layer->Begin()) {
    for (const Raised& raised : thinned) {
      draw(raised, Drawn::kAll);
    }
    layer->End();
    gives->Shade(shader_, false);
  } else {
    thinned.clear();
  }

  // Its alpha goes into the mask of the outlines as it is.
  rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ONE,
                            RL_ZERO, RL_FUNC_ADD, RL_FUNC_ADD);
  rlSetBlendMode(RL_BLEND_CUSTOM_SEPARATE);
  for (const Raised& raised : sheets) {
    const bool thins =
        std::ranges::contains(thinned, raised.sheet, &Raised::sheet);
    draw(raised, thins ? Drawn::kWhole : Drawn::kAll);
  }
  if (!thinned.empty()) {
    rlDisableDepthMask();
    // Takes the square of its alpha off the mask, which keeps the outlines of
    // what shows through and leaves none at the rim.
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA,
                              RL_SRC_ALPHA, RL_ONE, RL_FUNC_ADD,
                              RL_FUNC_REVERSE_SUBTRACT);
    rlSetBlendMode(RL_BLEND_CUSTOM_SEPARATE);
    for (const Raised& raised : thinned) {
      draw(raised, Drawn::kThinned);
    }
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
  }
  rlSetBlendMode(RL_BLEND_ALPHA);
  rlEnableBackfaceCulling();
  return draws;
}

}  // namespace nanommo
