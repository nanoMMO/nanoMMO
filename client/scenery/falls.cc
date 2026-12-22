#include "client/scenery/falls.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/glsl.h"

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

}  // namespace

Falls::Falls(const Terrain& terrain, const Look& look)
    : shader_(LoadGlslFiles("fall.vert", "fall.frag")) {
  std::vector<float> positions;
  std::vector<float> uvs;
  std::vector<float> normals;
  std::vector<unsigned char> colors;
  // 1 at one corner of each triangle, for the view for nerds.
  std::vector<float> corners;
  std::vector<uint16_t> indices;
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
    const int first = static_cast<int>(positions.size() / 3);
    float along = 0.0f;
    for (std::size_t k = 0; k < course.size(); ++k) {
      if (k > 0) {
        along += Vector3Distance(at(course[k], 0.0f), at(course[k - 1], 0.0f));
      }
      const Vector3 ahead =
          Vector3Subtract(at(course[std::min(k + 1, course.size() - 1)], 0.0f),
                          at(course[k > 0 ? k - 1 : 0], 0.0f));
      const Vector3 up = Vector3Normalize(Vector3CrossProduct(right, ahead));
      const float spring = std::clamp(along / 3.0f, 0.0f, 1.0f);
      for (int j = 0; j <= columns; ++j) {
        const Vector3 p = at(course[k], acrosses[j]);
        positions.insert(positions.end(), {p.x, p.y, p.z});
        uvs.insert(uvs.end(), {course[k].since, acrosses[j]});
        normals.insert(normals.end(), {up.x, up.y, up.z});
        const int nth = (static_cast<int>(k) % 3 + 3 - j % 3) % 3;
        corners.insert(corners.end(),
                       {nth == 0 ? 1.0f : 0.0f, nth == 1 ? 1.0f : 0.0f,
                        nth == 2 ? 1.0f : 0.0f, 1.0f});
        const float side = std::abs(acrosses[j]) / (fall.width / 2.0f);
        colors.insert(colors.end(),
                      {static_cast<unsigned char>(255.0f * course[k].fallen),
                       static_cast<unsigned char>(255.0f * side), 0,
                       static_cast<unsigned char>(255.0f * spring)});
      }
    }
    for (std::size_t k = 0; k + 1 < course.size(); ++k) {
      for (int j = 0; j < columns; ++j) {
        const int a = first + static_cast<int>(k) * (columns + 1) + j;
        const int b = a + columns + 1;
        for (const int i : {a, b, a + 1, a + 1, b, b + 1}) {
          indices.push_back(static_cast<uint16_t>(i));
        }
      }
    }
    const Vector3 in =
        at(course[course.size() >= 2 ? course.size() - 2 : 0], 0.0f);
    plunges_.push_back({.at = {in.x, Terrain::kSeaLevel, in.z},
                        .across = Vector3Scale(right, fall.width / 2.0f)});
  }
  if (!indices.empty()) {
    Mesh mesh{};
    mesh.vertexCount = static_cast<int>(positions.size() / 3);
    mesh.triangleCount = static_cast<int>(indices.size() / 3);
    mesh.vertices = Copied(positions);
    mesh.texcoords = Copied(uvs);
    mesh.normals = Copied(normals);
    mesh.colors = Copied(colors);
    mesh.tangents = Copied(corners);
    mesh.indices = Copied(indices);
    UploadMesh(&mesh, false);
    model_ = LoadModelFromMesh(mesh);
    model_.materials[0].shader = shader_;
    built_ = true;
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
  if (built_) {
    UnloadModel(model_);
  }
  UnloadShader(shader_);
}

int Falls::triangles() const {
  return built_ ? model_.meshes[0].triangleCount : 0;
}

void Falls::Draw(const Camera3D& camera, const Atmosphere& atmosphere,
                 float seconds) const {
  if (!built_) {
    return;
  }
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
  rlDisableDepthMask();
  BeginBlendMode(BLEND_ALPHA);
  DrawModel(model_, {0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
  EndBlendMode();
  rlEnableDepthMask();
  rlEnableBackfaceCulling();
}

}  // namespace nanommo
