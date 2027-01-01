#include "client/scenery/sea.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/glimpse.h"
#include "client/render/glsl.h"
#include "client/render/shadows.h"
#include "client/render/triangles.h"
#include "client/scenery/chunks.h"
#include "client/scenery/far_land.h"

namespace nanommo {

namespace {

// In meters to each side of the camera, a little past the fog.
constexpr float kReach = 160.0f;
// From above, where the fog ends further away.
constexpr float kWideReach = 8960.0f;

// One of a material's units that the water's own doesn't use, since the shadow
// map, the clouds and the lights have those past them.
constexpr int kReflectionSlot = 5;
// In meters, how far the waves can move a reflection over the water.
constexpr float kStray = 2.0f;

void Set(Shader shader, const char* name, const void* value, int type) {
  SetShaderValue(shader, GetShaderLocation(shader, name), value, type);
}

void SetColor(Shader shader, const char* name, Color color) {
  const Vector4 normalized = ColorNormalize(color);
  Set(shader, name, &normalized, SHADER_UNIFORM_VEC4);
}

// sea.frag has the same hash.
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

float Unit(uint32_t h) {
  return static_cast<float>(h >> 8) * (1.0f / 16777216.0f);
}

float Smooth(float share) {
  share = std::clamp(share, 0.0f, 1.0f);
  return share * share * (3.0f - 2.0f * share);
}

// The territory without the borders that waves go through.
Territory Stilled(Territory territory, const SeaMix& sea) {
  if (sea.north) {
    territory.north = -Territory::kFar;
  }
  if (sea.south) {
    territory.south = Territory::kFar;
  }
  return territory;
}

// From 0 on a border to 1 from kStills meters on.
float SwellBy(const Territory& border, Vector2 at) {
  const float away = std::min({at.x - border.west, border.east - at.x,
                               at.y - border.north, border.south - at.y});
  return Smooth(away / kStills);
}

// From -1 to 1, the sum of the three waves.
float WaveOf(const Liquid& liquid, Vector2 at, float seconds) {
  struct Way {
    Vector2 way;
    float length;
  };
  constexpr std::array<Way, 3> kWaves = {
      {{{1.0f, 0.35f}, 1.0f}, {{-0.45f, 1.0f}, 0.71f}, {{0.6f, -0.8f}, 0.53f}}};
  float wave = 0.0f;
  for (const Way& one : kWaves) {
    const float k = 2.0f * PI / (liquid.wavelength * one.length);
    wave += std::sin(Vector2DotProduct(Vector2Normalize(one.way), at) * k +
                     seconds * liquid.pace * std::sqrt(9.8f * k)) /
            3.0f;
  }
  return wave;
}

// The bottom at a corner of the ground's cells, or past them. See sea.vert.
float BottomAt(const Terrain& terrain, int i, int j) {
  constexpr float kSinks = 4.0f;
  constexpr float kOpen = -12.0f;
  const int cells = terrain.cells();
  const float bottom =
      terrain.Corner(std::clamp(i, 0, cells), std::clamp(j, 0, cells));
  if (terrain.shape().join.empty()) {
    return bottom;
  }
  const float past =
      static_cast<float>(std::max({-i, i - cells, -j, j - cells})) *
      Terrain::kCell;
  return std::lerp(bottom, kOpen, Smooth(past / kSinks));
}

// At a corner of the ground's cells, where the sea has its corners too.
float SwellAt(const Terrain& terrain, const SeaMix& sea, int i, int j,
              float seconds, const Territory& stilled) {
  const Place corner = terrain.CornerAt(i, j);
  const Vector2 at{corner.x, corner.z};
  const float under = Terrain::kSeaLevel - BottomAt(terrain, i, j);
  const float deep = std::lerp(0.25f, 1.0f, Smooth(under / 2.5f));
  const float free = SwellBy(stilled, at);
  const auto swell = [&](const Liquid& liquid) {
    return liquid.height * deep * free * WaveOf(liquid, at, seconds);
  };
  const auto [north, own, south] = sea.Shares(corner.z);
  float height = own * swell(sea.own);
  if (sea.north && north > 0.0f) {
    height += north * swell(sea.north->liquid);
  }
  if (sea.south && south > 0.0f) {
    height += south * swell(sea.south->liquid);
  }
  return height;
}

// Flat squares from kReach to kWideReach, larger further out.
Mesh RimMesh() {
  struct Band {
    float from;
    float to;
    float cell;
  };
  constexpr std::array<Band, 3> kBands = {{{kReach, 320.0f, 8.0f},
                                           {320.0f, 1120.0f, 40.0f},
                                           {1120.0f, kWideReach, 560.0f}}};
  Triangles grid;
  for (const Band& band : kBands) {
    const int half = static_cast<int>(band.to / band.cell);
    const int hole = static_cast<int>(band.from / band.cell);
    const auto inside = [hole](int i) { return i >= -hole && i < hole; };
    const auto corner = [&band](int i, int j) {
      return Vector3{i * band.cell, 0.0f, j * band.cell};
    };
    for (int j = -half; j < half; ++j) {
      for (int i = -half; i < half; ++i) {
        if (inside(i) && inside(j)) {
          continue;
        }
        grid.Add(corner(i, j), corner(i + 1, j + 1), corner(i + 1, j), WHITE);
        grid.Add(corner(i, j), corner(i, j + 1), corner(i + 1, j + 1), WHITE);
      }
    }
  }
  return grid.Upload();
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
  // The shader looks for a pixel's bubble in its own square alone.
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

std::vector<BoundingBox> Waters(const Terrain& terrain) {
  std::vector<BoundingBox> waters;
  const auto add = [&waters](Place northwest, Place southeast) {
    waters.push_back({.min = {northwest.x, Terrain::kSeaLevel, northwest.z},
                      .max = {southeast.x, Terrain::kSeaLevel, southeast.z}});
  };
  for (int top = 0; top < terrain.cells(); top += kChunkCells) {
    for (int left = 0; left < terrain.cells(); left += kChunkCells) {
      const int right = std::min(left + kChunkCells, terrain.cells());
      const int bottom = std::min(top + kChunkCells, terrain.cells());
      int west = right;
      int east = left;
      int north = bottom;
      int south = top;
      for (int j = top; j <= bottom; ++j) {
        for (int i = left; i <= right; ++i) {
          if (terrain.Corner(i, j) < Terrain::kSeaLevel) {
            west = std::min(west, std::max(i - 1, left));
            east = std::max(east, std::min(i + 1, right));
            north = std::min(north, std::max(j - 1, top));
            south = std::max(south, std::min(j + 1, bottom));
          }
        }
      }
      if (west < east && north < south) {
        add(terrain.CornerAt(west, north), terrain.CornerAt(east, south));
      }
    }
  }
  const float half = terrain.half_size();
  const float out = half + kReach;
  const auto around = [&](LocalPlace northwest, LocalPlace southeast) {
    add(terrain.InWorld(northwest), terrain.InWorld(southeast));
  };
  around({-out, -out}, {out, -half});
  around({-out, half}, {out, out});
  around({-out, -half}, {-half, half});
  around({half, -half}, {out, half});
  return waters;
}

bool Mirrors(const Liquid& liquid) {
  return liquid.glint > 0.0f && liquid.plate <= 0.0f;
}

std::array<float, 3> SeaMix::Shares(float z) const {
  const float to_north = north ? 1.0f - SouthShare(north->z, z) : 0.0f;
  const float to_south = south ? SouthShare(south->z, z) : 0.0f;
  return {to_north, 1.0f - to_north - to_south, to_south};
}

Liquid SeaMix::At(float z) const {
  const auto [to_north, stays, to_south] = Shares(z);
  Liquid mix = own;
  const auto add = [&mix](const Liquid& next, float share) {
    mix.deep = ColorLerp(mix.deep, next.deep, share);
    mix.shallow = ColorLerp(mix.shallow, next.shallow, share);
    mix.edge = ColorLerp(mix.edge, next.edge, share);
    mix.height = std::lerp(mix.height, next.height, share);
    mix.wavelength = std::lerp(mix.wavelength, next.wavelength, share);
    mix.pace = std::lerp(mix.pace, next.pace, share);
    mix.glint = std::lerp(mix.glint, next.glint, share);
  };
  if (north && to_north > 0.0f) {
    add(north->liquid, to_north);
  }
  if (south && to_south > 0.0f) {
    add(south->liquid, to_south);
  }
  return mix;
}

SeaMix SeaMixOf(const Look& look, const Borderland& borderland) {
  SeaMix sea{.own = look.sea};
  for (const Borderland::Neighbor& neighbor : borderland.neighbors()) {
    const Liquid next = LookOf(neighbor.land).sea;
    if (Mirrors(look.sea) && Mirrors(next)) {
      (neighbor.south ? sea.south : sea.north) =
          SeaMix::Next{.liquid = next, .z = neighbor.seam};
    } else if (!Mirrors(look.sea) && Mirrors(next)) {
      sea.cooling = {.water = next.deep,
                     .glint = next.glint,
                     .z = neighbor.seam,
                     .north = !neighbor.south};
    }
  }
  return sea;
}

Vector3 WaterAt(const Terrain& terrain, const SeaMix& sea, float x, float z,
                float seconds, const Territory& territory) {
  const Territory stilled = Stilled(territory, sea);
  const Place corner = terrain.corner();
  const float across = (x - corner.x) / Terrain::kCell;
  const float along = (z - corner.z) / Terrain::kCell;
  const int i = static_cast<int>(std::floor(across));
  const int j = static_cast<int>(std::floor(along));
  const float u = across - static_cast<float>(i);
  const float v = along - static_cast<float>(j);
  const auto swell = [&](int right, int down) {
    return SwellAt(terrain, sea, i + right, j + down, seconds, stilled);
  };
  const float near = swell(0, 0);
  const float far = swell(1, 1);
  // Over the one of the cell's two triangles that it's in.
  const bool right = u > v;
  const float side = right ? swell(1, 0) : swell(0, 1);
  const float by_x = right ? side - near : far - side;
  const float by_z = right ? far - side : side - near;
  return {by_x / Terrain::kCell, near + by_x * u + by_z * v,
          by_z / Terrain::kCell};
}

Sea::Sea(const Terrain& terrain, const SeaMix& sea)
    : sea_(sea),
      shader_(sea.mixed() ? LoadGlslFiles("sea_joined.vert", "sea_joined.frag")
                          : LoadGlslFiles("sea.vert", "sea.frag")),
      haze_(sea.own.haze),
      seam_glow_(sea.own.seam_glow),
      mirrors_(Mirrors(sea.own)),
      glimpse_(std::make_unique<Glimpse>()),
      all_waters_(Waters(terrain)) {
  // On the ground's cells, which gives each pixel the right depth of water.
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
  FreeCopies(&model_.meshes[0]);
  constexpr int kShadows = ShadowMap::kSlot;
  Set(shader_, "shadowMap", &kShadows, SHADER_UNIFORM_INT);
  if (terrain.sky() != nullptr) {
    AddRim();
  }

  const Liquid& liquid = sea.own;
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
  Set(shader_, "seamWidth", &liquid.seam_width, SHADER_UNIFORM_FLOAT);
  Set(shader_, "drift", &liquid.drift, SHADER_UNIFORM_FLOAT);
  Set(shader_, "bubbles", &liquid.bubbles, SHADER_UNIFORM_FLOAT);
  Set(shader_, "bubbleSpacing", &kBubbleSpacing, SHADER_UNIFORM_FLOAT);
  Set(shader_, "haze", &liquid.haze, SHADER_UNIFORM_FLOAT);
  if (sea.mixed()) {
    ShadeMix();
  }
  if (sea.cooling) {
    const float west = terrain.corner().x;
    const Vector4 cooling{sea.cooling->z, sea.cooling->north ? 1.0f : -1.0f,
                          west, west + (2.0f * terrain.half_size())};
    Set(shader_, "cooling", &cooling, SHADER_UNIFORM_VEC4);
    Vector4 cooled = ColorNormalize(sea.cooling->water);
    cooled.w = sea.cooling->glint;
    Set(shader_, "cooled", &cooled, SHADER_UNIFORM_VEC4);
  }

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
  model_.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = ground_;
  shader_.locs[SHADER_LOC_MAP_DIFFUSE] = GetShaderLocation(shader_, "ground");
  const Vector2 northwest{terrain.corner().x, terrain.corner().z};
  Set(shader_, "northwest", &northwest, SHADER_UNIFORM_VEC2);
  Set(shader_, "cell", &Terrain::kCell, SHADER_UNIFORM_FLOAT);
  Set(shader_, "stills", &kStills, SHADER_UNIFORM_FLOAT);
  const int joined = terrain.shape().join.empty() ? 0 : 1;
  Set(shader_, "joined", &joined, SHADER_UNIFORM_INT);
  set_territory({}, false);
}

// UnloadModel leaves the model's shader and textures alone.
Sea::~Sea() {
  UnloadModel(model_);
  if (rim_) {
    UnloadModel(*rim_);
  }
  UnloadTexture(ground_);
  UnloadShader(shader_);
}

void Sea::AddRim() {
  rim_ = LoadModelFromMesh(RimMesh());
  rim_->materials[0].shader = shader_;
  FreeCopies(&rim_->meshes[0]);
}

void Sea::ShadeMix() const {
  const std::array<const Liquid*, 3> liquids = {
      sea_.north ? &sea_.north->liquid : &sea_.own, &sea_.own,
      sea_.south ? &sea_.south->liquid : &sea_.own};
  std::array<Vector4, 3> deeps{};
  std::array<Vector4, 3> shallows{};
  std::array<Vector4, 3> edges{};
  std::array<Vector4, 3> swells{};
  float pace = 0.0f;
  for (std::size_t k = 0; k < liquids.size(); ++k) {
    const Liquid& liquid = *liquids[k];
    deeps[k] = ColorNormalize(liquid.deep);
    shallows[k] = ColorNormalize(liquid.shallow);
    edges[k] = ColorNormalize(liquid.edge);
    swells[k] = {liquid.height, liquid.wavelength, liquid.pace, liquid.glint};
    pace = std::max(pace, liquid.pace);
  }
  const auto set = [this](const char* name,
                          const std::array<Vector4, 3>& values) {
    SetShaderValueV(shader_, GetShaderLocation(shader_, name), values.data(),
                    SHADER_UNIFORM_VEC4, static_cast<int>(values.size()));
  };
  set("deeps", deeps);
  set("shallows", shallows);
  set("edges", edges);
  set("swells", swells);
  // Of the foam and the caustics. A pace that changes with the place would
  // pull them longer and longer.
  Set(shader_, "pace", &pace, SHADER_UNIFORM_FLOAT);
  const Vector2 seams{sea_.north ? sea_.north->z : -Territory::kFar,
                      sea_.south ? sea_.south->z : Territory::kFar};
  Set(shader_, "seams", &seams, SHADER_UNIFORM_VEC2);
  Set(shader_, "band", &kBlendBand, SHADER_UNIFORM_FLOAT);
}

void Sea::set_plunges(std::span<const Plunge> plunges) {
  std::vector<Vector4> places;
  for (const Plunge& plunge : plunges) {
    if (plunge.at.y <= Terrain::kSeaLevel && places.size() < kMostPlunges) {
      places.push_back(
          {plunge.at.x, plunge.at.z, plunge.across.x, plunge.across.z});
    }
  }
  const int count = static_cast<int>(places.size());
  Set(shader_, "plungeCount", &count, SHADER_UNIFORM_INT);
  if (count > 0) {
    SetShaderValueV(shader_, GetShaderLocation(shader_, "plunges"),
                    places.data(), SHADER_UNIFORM_VEC4, count);
  }
}

void Sea::set_territory(const Territory& territory, bool wide) {
  if (wide && !rim_) {
    AddRim();
  }
  const Vector4 borders{territory.west, territory.north, territory.east,
                        territory.south};
  Set(shader_, "territory", &borders, SHADER_UNIFORM_VEC4);
  const Territory still = Stilled(territory, sea_);
  const Vector4 stilled{still.west, still.north, still.east, still.south};
  Set(shader_, "stilled", &stilled, SHADER_UNIFORM_VEC4);
  waters_.clear();
  for (BoundingBox water : all_waters_) {
    water.min.x = std::max(water.min.x, territory.west);
    water.min.z = std::max(water.min.z, territory.north);
    water.max.x = std::min(water.max.x, territory.east);
    water.max.z = std::min(water.max.z, territory.south);
    if (water.min.x < water.max.x && water.min.z < water.max.z) {
      waters_.push_back(water);
    }
  }
}

void Sea::Draw(const Camera3D& camera, const Atmosphere& atmosphere,
               float seconds, unsigned int heat,
               std::span<const Ripple> ripples, unsigned int reflection,
               bool underwater) const {
  const float below = underwater ? 1.0f : 0.0f;
  Set(shader_, "underwater", &below, SHADER_UNIFORM_FLOAT);
  Set(shader_, "sun", atmosphere.sun.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "sunlight", atmosphere.sunlight.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "ambient", atmosphere.ambient.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "fogColor", atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "zenith", atmosphere.zenith.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "seamGlow", &seam_glow_, SHADER_UNIFORM_FLOAT);
  Set(shader_, "fogNear", &atmosphere.fog_near, SHADER_UNIFORM_FLOAT);
  Set(shader_, "fogFar", &atmosphere.fog_far, SHADER_UNIFORM_FLOAT);
  Set(shader_, "eye", &camera.position, SHADER_UNIFORM_VEC3);
  Set(shader_, "seconds", &seconds, SHADER_UNIFORM_FLOAT);
  const bool wide = rim_ && atmosphere.fog_far > kReach;
  const float above = rim_ ? AloftAt(camera.position.y) : 0.0f;
  Set(shader_, "above", &above, SHADER_UNIFORM_FLOAT);
  Set(shader_, "reach", wide ? &kWideReach : &kReach, SHADER_UNIFORM_FLOAT);
  std::vector<Vector4> rings;
  for (const Ripple& ripple :
       ripples.last(std::min<std::size_t>(ripples.size(), Wake::kMost))) {
    // sea.frag takes them apart.
    rings.push_back(
        {ripple.x, ripple.z, ripple.born,
         ripple.strength + 2.0f * static_cast<float>(ripple.course)});
  }
  const int count = static_cast<int>(rings.size());
  Set(shader_, "rippleCount", &count, SHADER_UNIFORM_INT);
  if (count > 0) {
    SetShaderValueV(shader_, GetShaderLocation(shader_, "ripples"),
                    rings.data(), SHADER_UNIFORM_VEC4, count);
  }
  // Another unit's texture could be of a kind the GPU refuses here.
  const int slot = reflection != 0 ? kReflectionSlot : 0;
  const float reflecting = reflection != 0 ? Reflecting(camera) : 0.0f;
  Set(shader_, "reflection", &slot, SHADER_UNIFORM_INT);
  Set(shader_, "reflecting", &reflecting, SHADER_UNIFORM_FLOAT);
  // A whole cell at a time, which keeps its corners over the ground's.
  const float x =
      std::round(camera.position.x / Terrain::kCell) * Terrain::kCell;
  const float z =
      std::round(camera.position.z / Terrain::kCell) * Terrain::kCell;
  const Matrix place = MatrixTranslate(x, Terrain::kSeaLevel, z);
  if (heat != 0 && haze_ > 0.0f) {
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
  if (reflection != 0) {
    rlActiveTextureSlot(kReflectionSlot);
    rlEnableTexture(reflection);
    rlActiveTextureSlot(0);
  }
  if (underwater) {
    // Its alpha is a mark for finish.glsl.
    rlDisableColorBlend();
    rlDisableBackfaceCulling();
  }
  glimpse_->Begin(camera);
  DrawMesh(model_.meshes[0], model_.materials[0], place);
  if (wide) {
    Material material = rim_->materials[0];
    material.maps = model_.materials[0].maps;
    DrawMesh(rim_->meshes[0], material, place);
  }
  glimpse_->End();
  if (underwater) {
    rlEnableBackfaceCulling();
    rlEnableColorBlend();
  }
  if (reflection != 0) {
    // WebGL refuses to draw into a texture that's still bound.
    rlActiveTextureSlot(kReflectionSlot);
    rlDisableTexture();
    rlActiveTextureSlot(0);
  }
}

float Sea::Reflecting(const Camera3D& camera) const {
  // Shares of the frame, of which the second is 79 by 79 pixels at 1080p.
  constexpr float kHardly = 0.001f;
  constexpr float kPlainly = 0.003f;
  const float share = glimpse_->Share(camera).value_or(kPlainly);
  return std::clamp((share - kHardly) / (kPlainly - kHardly), 0.0f, 1.0f);
}

bool Sea::InView(Vector3 eye, const Matrix& view_projection,
                 float farthest) const {
  return std::ranges::any_of(waters_, [&](const BoundingBox& water) {
    return InSight(water, eye, view_projection, farthest);
  });
}

bool Sea::Shows(const BoundingBox& box, Vector3 eye) const {
  const float up = eye.y - Terrain::kSeaLevel;
  if (up <= 0.0f || box.max.y <= Terrain::kSeaLevel) {
    return false;
  }
  // The way to a point's reflection meets the water at this share of it.
  const auto share = [up](float y) {
    return up / (up + std::max(y - Terrain::kSeaLevel, 0.0f));
  };
  Vector2 from = {eye.x + share(box.min.y) * (box.min.x - eye.x),
                  eye.z + share(box.min.y) * (box.min.z - eye.z)};
  Vector2 to = from;
  for (const float y : {box.min.y, box.max.y}) {
    for (const float x : {box.min.x, box.max.x}) {
      for (const float z : {box.min.z, box.max.z}) {
        const Vector2 at = {eye.x + share(y) * (x - eye.x),
                            eye.z + share(y) * (z - eye.z)};
        from = Vector2Min(from, at);
        to = Vector2Max(to, at);
      }
    }
  }
  return std::ranges::any_of(waters_, [&](const BoundingBox& water) {
    return from.x <= water.max.x + kStray && to.x >= water.min.x - kStray &&
           from.y <= water.max.z + kStray && to.y >= water.min.z - kStray;
  });
}

}  // namespace nanommo
