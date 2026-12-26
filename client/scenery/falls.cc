#include "client/scenery/falls.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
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
constexpr float kFoot = 1.3f;
// Of a fall from an island into water, how much is spray where it lands.
constexpr float kLands = 0.5f;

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
  constexpr float kFastest = 15.0f;
  return kFastest * kFastest / kPull *
         std::log(std::cosh(kPull * t / kFastest));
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
  constexpr float kFastest = 2.2f * Falls::kLeaving;
  float leaving = Falls::kLeaving;
  for (float t = kTick; down(t) > Terrain::kSeaLevel; t += kTick) {
    leaving = std::max(leaving, (face(down(t), edge) + clear - edge) /
                                    AheadAt(t) * Falls::kLeaving);
  }
  leaving = std::min(leaving, kFastest);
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
    // From the middle, in meters. The same all the way down a fall.
    float across = 0.0f;
    // From the middle at 0 to the edge at 1.
    float side = 0.0f;
    // In meters, how far the water surges out along the normal.
    float surge = 0.0f;
  };
  struct Row {
    std::vector<Drop> drops;
    // Turns of its right-hand side, clockwise from east.
    float turned = 0.0f;
    // From 0 to 1, over the foot of a fall.
    float foot = 0.0f;
    float since = 0.0f;
    float fallen = 0.0f;
    float thinned = 0.0f;
    float spring = 1.0f;
  };

  void Add(const std::vector<Row>& rows) {
    const int first = static_cast<int>(positions_.size() / 3);
    const int across = static_cast<int>(rows.front().drops.size());
    for (std::size_t k = 0; k < rows.size(); ++k) {
      const Row& row = rows[k];
      for (int j = 0; j < across; ++j) {
        const Drop& drop = row.drops[j];
        positions_.insert(positions_.end(), {drop.at.x, drop.at.y, drop.at.z});
        uvs_.insert(uvs_.end(), {row.since, drop.across});
        sides_.insert(sides_.end(), {row.turned, row.foot});
        normals_.insert(normals_.end(),
                        {drop.normal.x, drop.normal.y, drop.normal.z});
        const int nth = (static_cast<int>(k) % 3 + 3 - j % 3) % 3;
        corners_.insert(corners_.end(),
                        {nth == 0 ? 1.0f : 0.0f, nth == 1 ? 1.0f : 0.0f,
                         nth == 2 ? 1.0f : 0.0f, drop.surge});
        for (const float value :
             {row.fallen, drop.side, row.thinned, row.spring}) {
          colors_.push_back(static_cast<unsigned char>(255.0f * value));
        }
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
    mesh.texcoords2 = Copied(sides_);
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

 private:
  std::vector<float> positions_;
  std::vector<float> uvs_;
  std::vector<float> sides_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  // 1 at one corner of each triangle, for the view for nerds, and the surge.
  std::vector<float> corners_;
  std::vector<uint16_t> indices_;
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

// The body of a fall around `drips`. `out` is its way on the ground, and it's
// `width` wide at the lip.
std::vector<Sheets::Row> BodyOf(const std::vector<Drip>& drips, Vector2 out,
                                float width) {
  const Vector3 right{-out.y, 0.0f, out.x};
  const float turned = std::atan2(right.z, right.x) / (2.0f * PI);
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
    const float wide =
        width * (1.0f + 0.5f * drip.thinned + 0.35f * spread) / 2.0f;
    const float deep = 1.0f + 1.6f * spread;
    Sheets::Row row{.turned = turned,
                    .foot = drip.foot,
                    .since = drip.since,
                    .fallen = full,
                    .thinned = drip.thinned};
    for (int j = 0; j <= kRound; ++j) {
      // From the left over the front to the right, and back behind.
      const float turn = 2.0f * PI * static_cast<float>(j) / kRound;
      const float side = -std::cos(turn);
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
                                                -kBowed * side * side)),
               Vector3Add(Vector3Scale(right, side * wide),
                          Vector3Scale(front, ahead * thick * deep))),
           .normal = Vector3Normalize(normal),
           .across = side * width / 2.0f,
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

// A stream on a floating island, up to where its fall begins.
std::vector<Sheets::Row> SheetOf(const SkyStream& stream) {
  // Meters past the banks, which hide its sides.
  constexpr float kPastBanks = 0.5f;
  std::vector<Sheets::Row> rows;
  const auto row = [&](Vector3 middle, Vector2 way, float wide, float bowed) {
    // Partly by the real width, for strokes of one size in the pool as well.
    const float strokes = std::lerp(stream.width, wide, 0.7f);
    Sheets::Row next{.turned = std::atan2(way.x, -way.y) / (2.0f * PI)};
    for (int j = 0; j <= kRound / 2; ++j) {
      // The columns of the front of a fall's body.
      const float side = -std::cos(2.0f * PI * static_cast<float>(j) / kRound);
      const float across = side * wide / 2.0f;
      const float ahead = -bowed * kBowed * side * side;
      next.drops.push_back(
          {.at = {middle.x - across * way.y + ahead * way.x, middle.y,
                  middle.z + across * way.x + ahead * way.y},
           .normal = {0.0f, 1.0f, 0.0f},
           .across = side * strokes / 2.0f});
    }
    return next;
  };
  const float level = stream.level + kFilm;
  const Place& spring = stream.route.front();
  const Vector2 first = Vector2Normalize(
      {stream.route[1].x - spring.x, stream.route[1].z - spring.z});
  float since = 0.0f;
  float gone = 0.0f;
  const float pool = stream.pool + kPastBanks;
  const float brook = stream.width + 2.0f * kPastBanks;
  // The pool, as wide as a circle.
  for (const float along : Steps(-pool, 0.5f * pool, kAlong)) {
    const float round = 2.0f * std::sqrt(pool * pool - along * along);
    rows.push_back(
        row({spring.x + along * first.x, level, spring.z + along * first.y},
            first, along > 0.0f ? std::max(round, brook) : round, 0.0f));
    rows.back().since = since;
    since += kAlong / kRunning;
    gone = std::max(along, 0.0f);
  }
  // Along the route, to where the water bends over the edge.
  const float all =
      FromRoute(stream.route, stream.lip.x, stream.lip.z).second - kBends;
  const auto at = [&](float along) {
    for (std::size_t k = 1; k < stream.route.size(); ++k) {
      const Vector2 from{stream.route[k - 1].x, stream.route[k - 1].z};
      const Vector2 to{stream.route[k].x, stream.route[k].z};
      const float length = Vector2Distance(from, to);
      if (along <= length || k + 1 == stream.route.size()) {
        return Vector2Lerp(from, to, along / length);
      }
      along -= length;
    }
    return Vector2{spring.x, spring.z};
  };
  std::vector<float> steps;
  for (const float along : Steps(gone + kAlong, all, kAlong)) {
    steps.push_back(along);
  }
  for (std::size_t k = 0; k < steps.size(); ++k) {
    const float along = steps[k];
    const bool last = k + 1 == steps.size();
    const Vector2 here = last ? Vector2{stream.lip.x - kBends * OutOf(stream).x,
                                        stream.lip.z - kBends * OutOf(stream).y}
                              : at(along);
    const Vector2 way =
        last ? OutOf(stream)
             : Vector2Normalize(Vector2Subtract(
                   at(along + 0.8f), at(std::max(along - 0.8f, 0.0f))));
    const float narrow = std::clamp((all - along) / 2.0f, 0.0f, 1.0f);
    rows.push_back(row({here.x, level, here.y}, way,
                       std::lerp(stream.width, brook, narrow), 1.0f - narrow));
    rows.back().since = since;
    since += kAlong / RushAt(all - along);
  }
  return rows;
}

// The fall of a floating island, from the bend of its stream at `since`. In
// the open air it parts into strands and spray.
std::vector<Drip> FallOf(const Terrain& terrain, const SkyStream& stream,
                         float since) {
  // How far down it goes of the way to the ground.
  constexpr float kShare = 0.74f;
  const Vector2 out = OutOf(stream);
  const float level = stream.level + kFilm;
  const auto ground = [&](float ahead) {
    return terrain.Height(stream.lip.x + ahead * out.x,
                          stream.lip.z + ahead * out.y);
  };
  const bool wet = !LandingOf(terrain, stream).has_value();
  const float drop =
      wet ? level - Terrain::kSeaLevel + kUnder
          : kShare * (level - std::max(ground(0.0f), Terrain::kSeaLevel));
  std::vector<Drip> drips;
  for (float t = 0.0f;; t += t < 0.8f ? kTick : 3.0f * kTick) {
    const float down = std::min(DownAt(t), drop);
    const float ahead = AheadAt(t) - kBends;
    const float share = down / drop;
    drips.push_back(
        {.at = {stream.lip.x + ahead * out.x, level - down,
                stream.lip.z + ahead * out.y},
         .since = since + t,
         .thinned = share * (wet ? kLands : 1.0f),
         .foot = wet ? std::clamp(1.0f - (drop - down) / kFoot, 0.0f, 1.0f)
                     : 0.0f});
    if (down >= drop) {
      return drips;
    }
  }
}

// Of a brook, by its steps, where the fall comes down.
constexpr std::size_t kLandsAt = 3;

// In meters over the ground, clear of the marks on it.
constexpr float kOverMarks = 0.09f;

// A brook over the ground.
std::vector<Sheets::Row> RowsOf(const Terrain& terrain, const Brook& brook) {
  constexpr int kColumns = 6;
  // Of the way to the edge of the sheet, where the shader lets the water end.
  constexpr float kEdge = 0.85f;
  std::vector<Sheets::Row> rows;
  float since = 0.0f;
  for (std::size_t k = 0; k < brook.steps.size(); ++k) {
    const Brook::Step& step = brook.steps[k];
    const Brook::Step& next =
        brook.steps[std::min(k + 1, brook.steps.size() - 1)];
    const float along = Vector3Distance(step.at, next.at);
    const float slope =
        along > 0.0f ? std::max(step.at.y - next.at.y, 0.0f) / along : 0.0f;
    Sheets::Row row{
        .turned = std::atan2(step.way.x, -step.way.y) / (2.0f * PI),
        .since = since,
        .fallen = 0.55f * std::clamp((slope - 0.15f) / 0.5f, 0.0f, 1.0f)};
    // Round where the fall comes down.
    const float round =
        k < 3 ? std::sqrt(1.0f -
                          std::pow(1.0f - static_cast<float>(k) / 3.0f, 2.0f))
              : 1.0f;
    for (int j = 0; j <= kColumns; ++j) {
      const float side = 2.0f * static_cast<float>(j) / kColumns - 1.0f;
      const float across =
          side * round * (side < 0.0f ? step.left : step.right) / kEdge;
      const float x = step.at.x - across * step.way.y;
      const float z = step.at.z + across * step.way.x;
      row.drops.push_back({.at = {x, terrain.Height(x, z) + kOverMarks, z},
                           .normal = {0.0f, 1.0f, 0.0f},
                           .across = across,
                           .side = std::abs(side)});
    }
    rows.push_back(std::move(row));
    since += along / std::lerp(0.8f, Falls::kLeaving,
                               std::clamp(slope / 0.6f, 0.0f, 1.0f));
  }
  return rows;
}

}  // namespace

std::optional<Place> LandingOf(const Terrain& terrain,
                               const SkyStream& stream) {
  // Meters ahead of the edge, after a fall of 50 m.
  constexpr float kFarthest = 5.0f;
  const Vector2 out = OutOf(stream);
  const Place at{.x = stream.lip.x + kFarthest * out.x,
                 .z = stream.lip.z + kFarthest * out.y};
  if (terrain.Height(at.x, at.z) < Terrain::kSeaLevel) {
    return std::nullopt;
  }
  return at;
}

Falls::Falls(const Terrain& terrain, const Look& look,
             std::span<const Brook> brooks)
    : shader_(LoadGlslFiles("fall.vert", "fall.frag")) {
  Sheets land;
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
      Sheets::Row row{.turned = fall.facing / (2.0f * PI),
                      .since = step.since,
                      .spring = std::clamp(along / 3.0f, 0.0f, 1.0f)};
      for (int j = 0; j <= kRound / 2; ++j) {
        const float side =
            -std::cos(2.0f * PI * static_cast<float>(j) / kRound);
        const float across = side * fall.width / 2.0f;
        const float bowed =
            std::clamp(1.0f + (step.out + Fall::kNotch) / 2.0f, 0.0f, 1.0f);
        const Step bent{.out = step.out - bowed * kBowed * side * side,
                        .y = step.y};
        row.drops.push_back({.at = at(bent, across),
                             .normal = {0.0f, 1.0f, 0.0f},
                             .across = across,
                             .side = leaves ? 0.0f : std::abs(side)});
      }
      rows.push_back(std::move(row));
    }
    if (rows.size() > 1) {
      land.Add(rows);
    }
    land.Add(BodyOf(drips, {std::sin(fall.facing), -std::cos(fall.facing)},
                    fall.width));
    const Vector3 in =
        at(course[course.size() >= 2 ? course.size() - 2 : 0], 0.0f);
    plunges_.push_back({.at = {in.x, Terrain::kSeaLevel, in.z},
                        .across = Vector3Scale(right, fall.width / 2.0f)});
  }
  for (const Brook& brook : brooks) {
    land.Add(RowsOf(terrain, brook));
    const Brook::Step& in = brook.steps[kLandsAt];
    plunges_.push_back(
        {.at = in.at, .across = {-0.8f * in.way.y, 0.0f, 0.8f * in.way.x}});
  }
  land_ = land.Load(shader_);
  if (terrain.sky() != nullptr) {
    for (const SkyStream& stream : terrain.sky()->streams()) {
      Sheets sky;
      const std::vector<Sheets::Row> top = SheetOf(stream);
      const std::vector<Drip> drips = FallOf(terrain, stream, top.back().since);
      sky.Add(top);
      sky.Add(BodyOf(drips, OutOf(stream), stream.width));
      if (const std::optional<Model> model = sky.Load(shader_)) {
        sky_.push_back({.model = *model,
                        .island = stream.island,
                        .wet = drips.back().foot > 0.0f});
      }
      const Drip& foot = drips.back();
      if (foot.foot > 0.0f) {
        const Vector2 out = OutOf(stream);
        plunges_.push_back({.at = {foot.at.x, Terrain::kSeaLevel, foot.at.z},
                            .across = Vector3Scale({-out.y, 0.0f, out.x},
                                                   0.7f * stream.width)});
      }
    }
  }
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
    UnloadModel(*land_);
  }
  for (const SkySheet& sheet : sky_) {
    UnloadModel(sheet.model);
  }
  UnloadShader(shader_);
}

int Falls::triangles() const {
  int triangles = land_ ? land_->meshes[0].triangleCount : 0;
  for (const SkySheet& sheet : sky_) {
    triangles += sheet.model.meshes[0].triangleCount;
  }
  return triangles;
}

void Falls::Draw(const Camera3D& camera, const Atmosphere& atmosphere,
                 float seconds) const {
  if (land_) {
    Draw(*land_, 0.0f, 0.0f, camera, atmosphere, seconds);
  }
}

int Falls::DrawSky(const Camera3D& camera, const Atmosphere& atmosphere,
                   float seconds, std::span<const float> lifts) const {
  for (const SkySheet& sheet : sky_) {
    const float lift = lifts[sheet.island];
    Draw(sheet.model, lift, sheet.wet ? lift : 0.0f, camera, atmosphere,
         seconds);
  }
  return static_cast<int>(sky_.size());
}

void Falls::Draw(const Model& sheet, float lift, float settled,
                 const Camera3D& camera, const Atmosphere& atmosphere,
                 float seconds) const {
  const float settling = settled / kLands;
  Set(shader_, "settling", &settling, SHADER_UNIFORM_FLOAT);
  Set(shader_, "sun", atmosphere.sun.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "sunlight", atmosphere.sunlight.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "ambient", atmosphere.ambient.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "fogColor", atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "zenith", atmosphere.zenith.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "fogNear", &atmosphere.fog_near, SHADER_UNIFORM_FLOAT);
  Set(shader_, "fogFar", &atmosphere.fog_far, SHADER_UNIFORM_FLOAT);
  Set(shader_, "eye", &camera.position, SHADER_UNIFORM_VEC3);
  Set(shader_, "seconds", &seconds, SHADER_UNIFORM_FLOAT);
  rlDrawRenderBatchActive();
  rlDisableBackfaceCulling();
  BeginBlendMode(BLEND_ALPHA);
  DrawModel(sheet, {0.0f, lift, 0.0f}, 1.0f, WHITE);
  EndBlendMode();
  rlEnableBackfaceCulling();
}

}  // namespace nanommo
