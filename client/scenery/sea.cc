#include "client/scenery/sea.h"

#include <raymath.h>
#include <rlgl.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include "client/render/glsl.h"
#include "client/render/triangles.h"

namespace nanommo {

namespace {

// In metres from the camera to each side of the sea, a little past the fog.
constexpr float kReach = 160.0f;

void Set(Shader shader, const char* name, const void* value, int type) {
  SetShaderValue(shader, GetShaderLocation(shader, name), value, type);
}

void SetColor(Shader shader, const char* name, Color color) {
  const Vector4 normalized = ColorNormalize(color);
  Set(shader, name, &normalized, SHADER_UNIFORM_VEC4);
}

// The weather's hash, which sea.frag has too.
uint32_t Hash(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return x;
}

uint32_t Hash(uint32_t a, uint32_t b) {
  return Hash(a ^ Hash(b + 0x9E3779B9u));
}

// From 0 to 1.
float Unit(uint32_t h) {
  return static_cast<float>(h >> 8) * (1.0f / 16777216.0f);
}

}  // namespace

std::optional<Bubble> BubbleIn(int across, int along, float share,
                               float seconds) {
  constexpr uint32_t kSalt = 67;
  const uint32_t h = Hash(Hash(static_cast<uint32_t>(across) * 73856093u ^
                               static_cast<uint32_t>(along) * 19349663u),
                          kSalt);
  if (Unit(h) >= share) {
    return std::nullopt;
  }
  // Well inside its square, as the shader looks for a pixel's bubble in its
  // own square alone, and the ring of its burst spreads past its size.
  Bubble bubble = {
      .x = (static_cast<float>(across) + 0.3f + 0.4f * Unit(Hash(h, 1))) *
           kBubbleSpacing,
      .z = (static_cast<float>(along) + 0.3f + 0.4f * Unit(Hash(h, 2))) *
           kBubbleSpacing,
      .size = 0.3f + 0.4f * Unit(Hash(h, 3)),
      .round = 3.0f + 5.0f * Unit(Hash(h, 4))};
  const float turns = seconds / bubble.round + Unit(Hash(h, 5));
  bubble.since = (turns - std::floor(turns)) * bubble.round;
  return bubble;
}

Sea::Sea(const Terrain& terrain, const Look& look)
    : shader_(LoadGlslFiles("sea.vert", "sea.frag")), haze_(look.sea.haze) {
  // A square around the camera, cut into the ground's cells, two triangles
  // each, the way the ground's are, which the waves move. So the ground under
  // each triangle is flat, and the gap up to the water is right at each pixel.
  const int cells = static_cast<int>(2.0f * kReach / Terrain::kCell);
  const auto corner = [](int i, int j) {
    return Vector3{i * Terrain::kCell - kReach, 0.0f,
                   j * Terrain::kCell - kReach};
  };
  Triangles grid;
  for (int j = 0; j < cells; ++j) {
    for (int i = 0; i < cells; ++i) {
      grid.Add(corner(i, j), corner(i + 1, j + 1), corner(i + 1, j), WHITE);
      grid.Add(corner(i, j), corner(i, j + 1), corner(i + 1, j + 1), WHITE);
    }
  }
  model_ = LoadModelFromMesh(grid.Upload());
  model_.materials[0].shader = shader_;
  Set(shader_, "reach", &kReach, SHADER_UNIFORM_FLOAT);

  const Liquid& liquid = look.sea;
  SetColor(shader_, "deep", liquid.deep);
  SetColor(shader_, "shallow", liquid.shallow);
  SetColor(shader_, "edge", liquid.edge);
  Set(shader_, "height", &liquid.height, SHADER_UNIFORM_FLOAT);
  Set(shader_, "wavelength", &liquid.wavelength, SHADER_UNIFORM_FLOAT);
  Set(shader_, "pace", &liquid.pace, SHADER_UNIFORM_FLOAT);
  Set(shader_, "glint", &liquid.glint, SHADER_UNIFORM_FLOAT);
  Set(shader_, "emission", &liquid.emission, SHADER_UNIFORM_FLOAT);
  SetColor(shader_, "crust", liquid.crust);
  Set(shader_, "plate", &liquid.plate, SHADER_UNIFORM_FLOAT);
  SetColor(shader_, "seam", liquid.seam);
  Set(shader_, "seamGlow", &liquid.seam_glow, SHADER_UNIFORM_FLOAT);
  Set(shader_, "seamWidth", &liquid.seam_width, SHADER_UNIFORM_FLOAT);
  Set(shader_, "drift", &liquid.drift, SHADER_UNIFORM_FLOAT);
  Set(shader_, "bubbles", &liquid.bubbles, SHADER_UNIFORM_FLOAT);
  Set(shader_, "bubbleSpacing", &kBubbleSpacing, SHADER_UNIFORM_FLOAT);
  Set(shader_, "haze", &liquid.haze, SHADER_UNIFORM_FLOAT);

  // The ground's heights, one float a corner, as a texture the vertex shader
  // can read.
  const int corners = terrain.cells() + 1;
  std::vector<float> heights(corners * corners);
  const Grid<float> ground(heights.data(), corners, corners);
  for (int j = 0; j < corners; ++j) {
    for (int i = 0; i < corners; ++i) {
      ground[j, i] = terrain.Corner(i, j);
    }
  }
  ground_ = LoadTextureFromImage({.data = heights.data(),
                                  .width = corners,
                                  .height = corners,
                                  .mipmaps = 1,
                                  .format = PIXELFORMAT_UNCOMPRESSED_R32});
  // raylib hands the material's textures to the shader as it draws.
  model_.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = ground_;
  shader_.locs[SHADER_LOC_MAP_DIFFUSE] = GetShaderLocation(shader_, "ground");
  const float half_size = terrain.half_size();
  Set(shader_, "halfSize", &half_size, SHADER_UNIFORM_FLOAT);
  Set(shader_, "cell", &Terrain::kCell, SHADER_UNIFORM_FLOAT);
}

// UnloadModel leaves the model's shader and textures alone.
Sea::~Sea() {
  UnloadModel(model_);
  UnloadTexture(ground_);
  UnloadShader(shader_);
}

void Sea::Draw(const Camera3D& camera, const Atmosphere& atmosphere,
               float seconds, unsigned int heat,
               std::span<const Ripple> ripples) const {
  Set(shader_, "sun", atmosphere.sun.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "sunlight", atmosphere.sunlight.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "ambient", atmosphere.ambient.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "fogColor", atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "zenith", atmosphere.zenith.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "fogNear", &atmosphere.fog_near, SHADER_UNIFORM_FLOAT);
  Set(shader_, "fogFar", &atmosphere.fog_far, SHADER_UNIFORM_FLOAT);
  Set(shader_, "eye", &camera.position, SHADER_UNIFORM_VEC3);
  Set(shader_, "seconds", &seconds, SHADER_UNIFORM_FLOAT);
  // Each ring as where it started, when and how strong, the newest last.
  std::vector<Vector4> rings;
  for (const Ripple& ripple :
       ripples.last(std::min<std::size_t>(ripples.size(), Wake::kMost))) {
    rings.push_back({ripple.x, ripple.z, ripple.born, ripple.strength});
  }
  const int count = static_cast<int>(rings.size());
  Set(shader_, "rippleCount", &count, SHADER_UNIFORM_INT);
  if (count > 0) {
    SetShaderValueV(shader_, GetShaderLocation(shader_, "ripples"),
                    rings.data(), SHADER_UNIFORM_VEC4, count);
  }
  // It follows the camera a whole cell at a time, so that each corner of it
  // stays where a corner of the ground is, and the waves, which go by where
  // they are in the world, don't move with it.
  const float x =
      std::round(camera.position.x / Terrain::kCell) * Terrain::kCell;
  const float z =
      std::round(camera.position.z / Terrain::kCell) * Terrain::kCell;
  const Matrix place = MatrixTranslate(x, Terrain::kSeaLevel, z);
  if (heat != 0 && haze_ > 0.0f) {
    // Into the heat framebuffer first, tested against the depth of what's
    // solid and writing none, before the sea's own depth is in it.
    constexpr float kHeat = 1.0f;
    constexpr float kColour = 0.0f;
    rlDrawRenderBatchActive();
    const unsigned int frame = rlGetActiveFramebuffer();
    rlEnableFramebuffer(heat);
    rlDisableDepthMask();
    Set(shader_, "heatPass", &kHeat, SHADER_UNIFORM_FLOAT);
    DrawMesh(model_.meshes[0], model_.materials[0], place);
    Set(shader_, "heatPass", &kColour, SHADER_UNIFORM_FLOAT);
    rlEnableDepthMask();
    rlEnableFramebuffer(frame);
  }
  DrawMesh(model_.meshes[0], model_.materials[0], place);
}

}  // namespace nanommo
