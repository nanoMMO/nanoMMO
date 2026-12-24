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
#include "common/terrain/sky_islands.h"

namespace nanommo {

namespace {

// In meters across and along the hill's top, and in seconds along the fall.
constexpr float kAcross = 0.5f;
constexpr float kAlong = 0.5f;
constexpr float kTick = 0.04f;
// In meters over the bed, clear of the cliff, up the hill and under the sea.
constexpr float kOver = 0.12f;
constexpr float kClear = 0.35f;
constexpr float kSource = 12.0f;
constexpr float kUnder = 0.1f;
// In meters the ground can dip on the hill's top before it's the cliff.
constexpr float kDrop = 0.3f;
// In m/s², and in m/s across the hill's top.
constexpr float kPull = 9.8f;
constexpr float kRunning = 1.2f;
// The most the sheet leans out, in meters for each meter down.
constexpr float kLean = 0.6f;

void Set(Shader shader, const char* name, const void* value, int type) {
  SetShaderValue(shader, GetShaderLocation(shader, name), value, type);
}

void SetColor(Shader shader, const char* name, Color color) {
  const Vector4 normalized = ColorNormalize(color);
  Set(shader, name, &normalized, SHADER_UNIFORM_VEC4);
}

// fallen goes from 0 to 1 a meter down, and the time is in seconds.
struct Step {
  float out;
  float y;
  float fallen;
  float since;
};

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
    course.push_back({out, y, 0.0f, since});
    since += kAlong / kRunning;
  }
  const std::size_t off = course.size();
  const float lip = course.empty() ? fall.height : course.back().y;
  const float edge = course.empty() ? 0.0f : course.back().out;
  float out = edge;
  for (float t = kTick;; t += kTick) {
    const float y =
        std::max(lip - 0.5f * kPull * t * t, Terrain::kSeaLevel - kUnder);
    out = std::max({out, edge + Falls::kLeaving * t, face(y, edge) + kClear});
    course.push_back({out, y, std::clamp(lip - y, 0.0f, 1.0f), since + t});
    if (y <= Terrain::kSeaLevel - kUnder) {
      break;
    }
  }
  for (std::size_t k = course.size() - 1; k > off; --k) {
    course[k - 1].out =
        std::max(course[k - 1].out,
                 course[k].out - kLean * (course[k - 1].y - course[k].y));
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

// Mesh of sheets, each a grid of rows along the water and columns across it.
class Sheets {
 public:
  // Point of a row, in the order of the columns.
  struct Drop {
    Vector3 at{};
    // From the middle, in meters.
    float across = 0.0f;
    // From the middle at 0 to the edge at 1.
    float side = 0.0f;
  };
  struct Row {
    std::vector<Drop> drops;
    float since = 0.0f;
    float fallen = 0.0f;
    float thinned = 0.0f;
    float spring = 1.0f;
  };

  void Add(const std::vector<Row>& rows) {
    const int first = static_cast<int>(positions_.size() / 3);
    const int across = static_cast<int>(rows.front().drops.size());
    for (std::size_t k = 0; k < rows.size(); ++k) {
      const std::vector<Drop>& before = rows[k > 0 ? k - 1 : 0].drops;
      const std::vector<Drop>& after =
          rows[std::min(k + 1, rows.size() - 1)].drops;
      for (int j = 0; j < across; ++j) {
        const Drop& drop = rows[k].drops[j];
        const Vector3 right =
            Vector3Subtract(rows[k].drops.back().at, rows[k].drops.front().at);
        const Vector3 up = Vector3Normalize(Vector3CrossProduct(
            right, Vector3Subtract(after[j].at, before[j].at)));
        positions_.insert(positions_.end(), {drop.at.x, drop.at.y, drop.at.z});
        uvs_.insert(uvs_.end(), {rows[k].since, drop.across});
        normals_.insert(normals_.end(), {up.x, up.y, up.z});
        const int nth = (static_cast<int>(k) % 3 + 3 - j % 3) % 3;
        corners_.insert(corners_.end(),
                        {nth == 0 ? 1.0f : 0.0f, nth == 1 ? 1.0f : 0.0f,
                         nth == 2 ? 1.0f : 0.0f, 1.0f});
        for (const float value :
             {rows[k].fallen, drop.side, rows[k].thinned, rows[k].spring}) {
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
    mesh.normals = Copied(normals_);
    mesh.colors = Copied(colors_);
    mesh.tangents = Copied(corners_);
    mesh.indices = Copied(indices_);
    UploadMesh(&mesh, false);
    Model model = LoadModelFromMesh(mesh);
    model.materials[0].shader = shader;
    return model;
  }

 private:
  std::vector<float> positions_;
  std::vector<float> uvs_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  // 1 at one corner of each triangle, for the view for nerds.
  std::vector<float> corners_;
  std::vector<uint16_t> indices_;
};

// A stream on a floating island, and its fall, which thins out in the air.
std::vector<Sheets::Row> SheetOf(const Terrain& terrain,
                                 const SkyStream& stream) {
  constexpr int kColumns = 10;
  constexpr float kFastest = 15.0f;
  // Meters over the still water, and past the banks, which hide its sides.
  constexpr float kFilm = 0.03f;
  constexpr float kPastBanks = 0.5f;
  // How far down a fall goes of the way to the ground.
  constexpr float kShare = 0.74f;
  std::vector<Sheets::Row> rows;
  const auto row = [&](Vector3 middle, Vector2 way, float wide, float sided) {
    // Partly by the real width, for strokes of one size in the pool as well.
    const float strokes =
        std::lerp(stream.width, wide, sided > 0.0f ? 0.0f : 0.7f);
    Sheets::Row next;
    for (int j = 0; j <= kColumns; ++j) {
      const float side = 2.0f * static_cast<float>(j) / kColumns - 1.0f;
      const float across = side * wide / 2.0f;
      next.drops.push_back({.at = {middle.x - across * way.y, middle.y,
                                   middle.z + across * way.x},
                            .across = side * strokes / 2.0f,
                            .side = sided * std::abs(side)});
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
    rows.back().spring = 1.0f;
    since += kAlong / kRunning;
    gone = std::max(along, 0.0f);
  }
  // Along the route, to where it meets the edge.
  const Vector2 out{std::sin(2.0f * PI * stream.facing),
                    -std::cos(2.0f * PI * stream.facing)};
  const float all = FromRoute(stream.route, stream.lip.x, stream.lip.z).second;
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
  for (const float along : Steps(gone + kAlong, all, kAlong)) {
    const Vector2 here = at(along);
    const Vector2 way = Vector2Normalize(
        Vector2Subtract(at(along + 0.8f), at(std::max(along - 0.8f, 0.0f))));
    const float narrow = std::clamp((all - along) / 2.0f, 0.0f, 1.0f);
    rows.push_back(row({here.x, level, here.y}, way,
                       std::lerp(stream.width, brook, narrow), 0.0f));
    rows.back().since = since;
    since += kAlong / kRunning;
  }
  const float ground =
      std::max(terrain.Height(stream.lip.x, stream.lip.z), Terrain::kSeaLevel);
  const float drop = kShare * (level - ground);
  for (float t = 0.0f;; t += t < 0.5f ? kTick : 3.0f * kTick) {
    // Free fall with drag, up to the fastest.
    const float down =
        kFastest * kFastest / kPull * std::log(std::cosh(kPull * t / kFastest));
    const float share = std::min(down / drop, 1.0f);
    const float ahead = Falls::kLeaving * t / (1.0f + 0.35f * t);
    rows.push_back(row({stream.lip.x + ahead * out.x, level - down,
                        stream.lip.z + ahead * out.y},
                       out, stream.width * (1.0f + 0.8f * share), 1.0f));
    rows.back().since = since + t;
    rows.back().fallen = std::min(down, 1.0f);
    rows.back().thinned = share;
    if (share >= 1.0f) {
      return rows;
    }
  }
}

}  // namespace

Falls::Falls(const Terrain& terrain, const Look& look)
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
    float along = 0.0f;
    for (std::size_t k = 0; k < course.size(); ++k) {
      if (k > 0) {
        along += Vector3Distance(at(course[k], 0.0f), at(course[k - 1], 0.0f));
      }
      Sheets::Row row{.drops = {},
                      .since = course[k].since,
                      .fallen = course[k].fallen,
                      .spring = std::clamp(along / 3.0f, 0.0f, 1.0f)};
      for (const float across : acrosses) {
        row.drops.push_back({.at = at(course[k], across),
                             .across = across,
                             .side = std::abs(across) / (fall.width / 2.0f)});
      }
      rows.push_back(std::move(row));
    }
    land.Add(rows);
    const Vector3 in =
        at(course[course.size() >= 2 ? course.size() - 2 : 0], 0.0f);
    plunges_.push_back({.at = {in.x, Terrain::kSeaLevel, in.z},
                        .across = Vector3Scale(right, fall.width / 2.0f)});
  }
  land_ = land.Load(shader_);
  if (terrain.sky() != nullptr) {
    for (const SkyStream& stream : terrain.sky()->streams()) {
      Sheets sky;
      sky.Add(SheetOf(terrain, stream));
      if (const std::optional<Model> model = sky.Load(shader_)) {
        sky_.push_back({.model = *model, .island = stream.island});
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
  constexpr float kStreaks = 1.4f;
  if (land_) {
    Draw(*land_, 0.0f, kStreaks, Part::kAll, camera, atmosphere, seconds);
  }
}

int Falls::DrawSky(const Camera3D& camera, const Atmosphere& atmosphere,
                   float seconds, std::span<const float> lifts) const {
  constexpr float kStreaks = 2.3f;
  for (const Part part : {Part::kSolid, Part::kThin}) {
    for (const SkySheet& sheet : sky_) {
      Draw(sheet.model, lifts[sheet.island], kStreaks, part, camera, atmosphere,
           seconds);
    }
  }
  return 2 * static_cast<int>(sky_.size());
}

void Falls::Draw(const Model& sheet, float lift, float streaks, Part part,
                 const Camera3D& camera, const Atmosphere& atmosphere,
                 float seconds) const {
  Set(shader_, "streaks", &streaks, SHADER_UNIFORM_FLOAT);
  const float airy = part == Part::kAll ? 0.0f : 1.0f;
  const float solid = part == Part::kSolid ? 1.0f : 0.0f;
  Set(shader_, "airy", &airy, SHADER_UNIFORM_FLOAT);
  Set(shader_, "solid", &solid, SHADER_UNIFORM_FLOAT);
  Set(shader_, "sun", atmosphere.sun.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "sunlight", atmosphere.sunlight.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "ambient", atmosphere.ambient.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "fogColor", atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "fogNear", &atmosphere.fog_near, SHADER_UNIFORM_FLOAT);
  Set(shader_, "fogFar", &atmosphere.fog_far, SHADER_UNIFORM_FLOAT);
  Set(shader_, "eye", &camera.position, SHADER_UNIFORM_VEC3);
  Set(shader_, "seconds", &seconds, SHADER_UNIFORM_FLOAT);
  rlDrawRenderBatchActive();
  rlDisableBackfaceCulling();
  if (part != Part::kSolid) {
    rlDisableDepthMask();
  }
  BeginBlendMode(BLEND_ALPHA);
  DrawModel(sheet, {0.0f, lift, 0.0f}, 1.0f, WHITE);
  EndBlendMode();
  rlEnableDepthMask();
  rlEnableBackfaceCulling();
}

}  // namespace nanommo
