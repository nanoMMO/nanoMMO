#include "client/scenery/spills.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/glsl.h"
#include "client/scenery/shapes.h"

namespace nanommo {

namespace {

// m/s².
constexpr float kPull = 9.8f;

void Set(Shader shader, const char* name, const void* value, int type) {
  SetShaderValue(shader, GetShaderLocation(shader, name), value, type);
}

void SetColor(Shader shader, const char* name, Color color) {
  const Vector4 normalized = ColorNormalize(color);
  Set(shader, name, &normalized, SHADER_UNIFORM_VEC4);
}

// With raylib's memory, which UnloadModel frees.
template <typename T>
T* Copied(const std::vector<T>& from) {
  T* to = static_cast<T*>(
      MemAlloc(static_cast<unsigned int>(from.size() * sizeof(T))));
  std::ranges::copy(from, to);
  return to;
}

// Vertex, with the attributes of spill.vert.
struct Drop {
  Vector3 at{};
  Vector3 normal{0.0f, 1.0f, 0.0f};
  // Seconds from the source, and meters across.
  Vector2 flow{};
  float fallen = 0.0f;
  float side = 0.0f;
  float calm = 0.0f;
  // Null for falling water.
  const Pool* pool = nullptr;
};

// Grids of drops, row by row along the flow, in one mesh.
class Grids {
 public:
  void Begin(int columns) {
    first_ = static_cast<int>(positions_.size() / 3);
    columns_ = columns;
    added_ = 0;
  }

  void Add(const Drop& drop) {
    const int row = added_ / (columns_ + 1);
    const int j = added_ % (columns_ + 1);
    ++added_;
    const Pool pool = drop.pool != nullptr ? *drop.pool : Pool();
    positions_.insert(positions_.end(), {drop.at.x, drop.at.y, drop.at.z});
    flows_.insert(flows_.end(), {drop.flow.x, drop.flow.y});
    middles_.insert(middles_.end(), {pool.at.x, pool.at.z});
    normals_.insert(normals_.end(),
                    {drop.normal.x, drop.normal.y, drop.normal.z});
    const int nth = (row % 3 + 3 - j % 3) % 3;
    corners_.insert(corners_.end(),
                    {nth == 0 ? 1.0f : 0.0f, nth == 1 ? 1.0f : 0.0f,
                     nth == 2 ? 1.0f : 0.0f, pool.lands});
    colors_.insert(colors_.end(),
                   {static_cast<unsigned char>(255.0f * drop.fallen),
                    static_cast<unsigned char>(255.0f * drop.side),
                    static_cast<unsigned char>(255.0f * drop.calm),
                    static_cast<unsigned char>(drop.pool ? 255 : 0)});
    if (row == 0 || j == 0) {
      return;
    }
    const int d = first_ + added_ - 1;
    const int b = d - columns_ - 1;
    for (const int i : {b - 1, d - 1, b, b, d - 1, d}) {
      indices_.push_back(static_cast<uint16_t>(i));
    }
  }

  Model Load() const {
    Mesh mesh{};
    mesh.vertexCount = static_cast<int>(positions_.size() / 3);
    mesh.triangleCount = static_cast<int>(indices_.size() / 3);
    mesh.vertices = Copied(positions_);
    mesh.texcoords = Copied(flows_);
    mesh.texcoords2 = Copied(middles_);
    mesh.normals = Copied(normals_);
    mesh.colors = Copied(colors_);
    mesh.tangents = Copied(corners_);
    mesh.indices = Copied(indices_);
    UploadMesh(&mesh, false);
    return LoadModelFromMesh(mesh);
  }

 private:
  std::vector<float> positions_;
  std::vector<float> flows_;
  std::vector<float> middles_;
  std::vector<float> normals_;
  std::vector<unsigned char> colors_;
  // 1 at one corner of each triangle, for the wireframe view, and the radius
  // at which water lands in the pool.
  std::vector<float> corners_;
  std::vector<uint16_t> indices_;
  int first_ = 0;
  int columns_ = 1;
  int added_ = 0;
};

// Rings spread outward from where the water lands. The angle is folded over,
// since the noise of the streaks has no period.
void AddPool(Grids& grids, const Pool& pool) {
  constexpr int kSides = 24;
  // Seconds per meter, and meters across per radian.
  constexpr float kSlow = 2.6f;
  constexpr float kArc = 0.45f;
  const float lands = std::min(pool.lands, 0.9f * pool.radius);
  std::vector<float> rings = {0.02f, 0.5f * pool.radius, pool.radius};
  if (lands > 0.0f) {
    rings = {0.02f, 0.8f * lands, lands, std::min(lands + 0.3f, pool.radius),
             pool.radius};
  }
  grids.Begin(kSides);
  for (const float far : rings) {
    for (int j = 0; j <= kSides; ++j) {
      const float turn = 2.0f * PI * (static_cast<float>(j) / kSides - 0.5f);
      const float churned =
          lands > 0.0f
              ? std::clamp(1.0f - std::abs(far - lands) / 0.4f, 0.0f, 1.0f)
              : 0.0f;
      grids.Add({.at = {pool.at.x + far * std::cos(turn), pool.at.y,
                        pool.at.z + far * std::sin(turn)},
                 .flow = {std::abs(far - lands) * kSlow, std::abs(turn) * kArc},
                 .fallen = 0.8f * churned,
                 .calm = 1.0f - churned,
                 .pool = &pool});
    }
  }
}

// Ribbons of random widths around the lip, narrower toward the lower end.
void AddSpill(Grids& grids, const Spill& spill) {
  constexpr int kColumns = 4;
  constexpr int kRows = 6;
  const int ribbons =
      std::max(5, static_cast<int>(std::lround(spill.radius * 7.0f)));
  const float share = 2.0f * PI / static_cast<float>(ribbons);
  const float falls = std::sqrt(2.0f * spill.drop / kPull);
  const auto seed = static_cast<uint32_t>(1000.0f * spill.radius);
  for (int ribbon = 0; ribbon < ribbons; ++ribbon) {
    const auto dice = [&](int salt) { return Roll(seed, ribbon, salt); };
    const float middle =
        share * (static_cast<float>(ribbon) + 0.3f * (dice(0) - 0.5f));
    const float half = share * std::lerp(0.14f, 0.5f, dice(1));
    const float narrows = std::lerp(0.2f, 0.55f, dice(2));
    grids.Begin(kColumns);
    // Starts inside the lip, where the water runs level.
    for (int row = -1; row <= kRows; ++row) {
      const float down_to = static_cast<float>(std::max(row, 0)) / kRows;
      const float t = falls * down_to;
      const float far = spill.radius + kSpillSpeed * t -
                        (row < 0 ? 0.12f * spill.radius : -0.01f);
      const float down = 0.5f * kPull * t * t;
      for (int j = 0; j <= kColumns; ++j) {
        const float across = 2.0f * static_cast<float>(j) / kColumns - 1.0f;
        const float turn = middle + across * half * (1.0f - narrows * down_to);
        const Vector3 out = {std::cos(turn), 0.0f, std::sin(turn)};
        grids.Add(
            {.at = {spill.at.x + far * out.x, spill.at.y + 0.01f - down,
                    spill.at.z + far * out.z},
             // Less steep than the sheet, since light passes through.
             .normal =
                 Vector3Normalize({0.3f * out.x * kPull * t, 1.0f + kSpillSpeed,
                                   0.3f * out.z * kPull * t}),
             // Out of step with the ribbons next to it.
             .flow = {t + 0.12f + 1.7f * static_cast<float>(ribbon),
                      across * half * spill.radius},
             .fallen = std::clamp(down + 0.25f, 0.0f, 1.0f),
             // Torn at the end too.
             .side = std::max(std::abs(across), row == kRows ? 0.85f : 0.0f)});
      }
    }
  }
}

}  // namespace

Spills::Spills(const FountainWater& water, const Liquid& liquid)
    : shader_(LoadGlslFiles("spill.vert", "spill.frag")) {
  Grids grids;
  for (const Pool& pool : water.pools) {
    AddPool(grids, pool);
  }
  for (const Spill& spill : water.spills) {
    AddSpill(grids, spill);
  }
  model_ = grids.Load();
  model_.materials[0].shader = shader_;
  SetColor(shader_, "deep", liquid.deep);
  SetColor(shader_, "shallow", liquid.shallow);
  SetColor(shader_, "edge", liquid.edge);
  Set(shader_, "glint", &liquid.glint, SHADER_UNIFORM_FLOAT);
  Set(shader_, "emission", &liquid.emission, SHADER_UNIFORM_FLOAT);
}

// UnloadModel leaves the model's shader alone.
Spills::~Spills() {
  UnloadModel(model_);
  UnloadShader(shader_);
}

void Spills::Draw(const Camera3D& camera, const Atmosphere& atmosphere,
                  float seconds, bool opaque) const {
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
  if (!opaque) {
    rlDisableDepthMask();
  }
  rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA, RL_ZERO,
                            RL_ONE_MINUS_SRC_ALPHA, RL_FUNC_ADD, RL_FUNC_ADD);
  rlSetBlendMode(RL_BLEND_CUSTOM_SEPARATE);
  DrawModel(model_, {0.0f, 0.0f, 0.0f}, 1.0f, WHITE);
  rlSetBlendMode(RL_BLEND_ALPHA);
  rlEnableDepthMask();
  rlEnableBackfaceCulling();
}

}  // namespace nanommo
