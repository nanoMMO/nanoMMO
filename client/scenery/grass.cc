#include "client/scenery/grass.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <tuple>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/glsl.h"
#include "client/render/shadows.h"
#include "client/render/targets.h"
#include "client/scenery/chunks.h"
#include "client/scenery/ground.h"
#include "common/terrain/noise.h"
#include "common/terrain/tiles.h"

namespace nanommo {

namespace {

// Of a tile at the thickest, by the pixels of the texture that holds them.
constexpr int kBladesWide = 128;
constexpr int kBladesHigh = 64;
constexpr int kBlades = kBladesWide * kBladesHigh;

// grass.vert has the same.
constexpr int kTilesADraw = 48;
constexpr float kThinning = 1.7f;

// In pixels across the noise, which repeats.
constexpr int kNoise = 64;

// The first index and the number of them, for near, middling and far blades.
struct BladeShape {
  int first;
  int count;
  float from;
};
constexpr std::array<BladeShape, 3> kShapes = {{
    {0, 15, 0.0f},
    {15, 9, 8.0f},
    {24, 3, 18.0f},
}};
// Across the blade, up it, and which corner of its triangles a vertex is, from
// 0 to 2, for the wires.
constexpr std::array<float, 45> kCorners = {
    -1.0f, 0.0f, 0.0f, 1.0f,  0.0f,  1.0f, -0.92f, 0.4f,  1.0f,  //
    0.92f, 0.4f, 2.0f, -0.6f, 0.75f, 2.0f, 0.6f,   0.75f, 0.0f,  //
    0.0f,  1.0f, 1.0f,                                           //
    -1.0f, 0.0f, 0.0f, 1.0f,  0.0f,  1.0f, -0.86f, 0.5f,  1.0f,  //
    0.86f, 0.5f, 2.0f, 0.0f,  1.0f,  0.0f,                       //
    -1.3f, 0.0f, 0.0f, 1.3f,  0.0f,  1.0f, 0.0f,   1.0f,  2.0f,
};
constexpr std::array<uint16_t, 27> kIndices = {0, 1,  3, 0, 3,  2,  2,  3,  5,
                                               2, 5,  4, 4, 5,  6,  7,  8,  10,
                                               7, 10, 9, 9, 10, 11, 12, 13, 14};

struct Detail {
  // Of the blades that a tile has at the thickest.
  float share;
  // In meters, to where it starts to thin out and to where it ends.
  float near;
  float reach;
};

Detail DetailOf(GrassDetail detail) {
  return detail == GrassDetail::kLow
             ? Detail{.share = 0.4f, .near = 7.5f, .reach = 40.0f}
             : Detail{.share = 1.0f, .near = 10.0f, .reach = 78.0f};
}

float Unit(uint32_t hash) {
  return static_cast<float>(hash >> 8) * (1.0f / 16777216.0f);
}

float Fraction(double value) {
  return static_cast<float>(value - std::floor(value));
}

// Each blade's place in its tile, the way it leans as a share of a turn, and
// its clump's number plus its own from 0 to 1. The first of them are spread as
// evenly as all of them.
std::vector<float> Pattern() {
  constexpr uint32_t kSeed = 90001;
  constexpr int kClumps = 17;
  struct Clump {
    float x;
    float z;
    float turn;
    int number;
  };
  std::vector<Clump> clumps;
  for (int j = 0; j < kClumps; ++j) {
    for (int i = 0; i < kClumps; ++i) {
      const auto roll = [&](uint32_t die) {
        return Unit(Hash(kSeed + die, i, j));
      };
      clumps.push_back(
          {.x = (static_cast<float>(i) + roll(0)) / kClumps,
           .z = (static_cast<float>(j) + roll(1)) / kClumps,
           .turn = roll(2),
           .number = static_cast<int>(Hash(kSeed + 3, i, j) & 0xff)});
    }
  }
  const auto across = [](float from, float to) {
    const float apart = to - from;
    return apart - std::round(apart);
  };
  std::vector<float> blades;
  blades.reserve(4 * kBlades);
  for (int k = 0; k < kBlades; ++k) {
    const auto roll = [&](uint32_t die) {
      return Unit(Hash(kSeed + 10 + die, k, 0));
    };
    constexpr float kJitter = 0.02f;
    float x = Fraction(0.7548776662466927 * k + kJitter * roll(0));
    float z = Fraction(0.5698402909980532 * k + kJitter * roll(1));
    const Clump* nearest = nullptr;
    float least = std::numeric_limits<float>::infinity();
    for (const Clump& clump : clumps) {
      const float away = std::hypot(across(x, clump.x), across(z, clump.z));
      if (away < least) {
        least = away;
        nearest = &clump;
      }
    }
    const float dx = across(x, nearest->x);
    const float dz = across(z, nearest->z);
    constexpr float kDrawnIn = 0.22f;
    x = Fraction(x + kDrawnIn * dx);
    z = Fraction(z + kDrawnIn * dz);
    // Out from the middle of its clump, or the way the clump leans.
    const float outward = std::atan2(-dz, -dx) / (2.0f * PI);
    const float turn =
        (roll(2) < 0.6f ? outward : nearest->turn) + 0.22f * (roll(3) - 0.5f);
    blades.insert(blades.end(),
                  {x, z, Fraction(turn),
                   static_cast<float>(nearest->number) + 0.999f * roll(4)});
  }
  return blades;
}

// Four channels of noise that wrap round, each evenly spread from 0 to 1.
std::vector<uint8_t> WrappedNoise() {
  std::vector<uint8_t> pixels(4 * kNoise * kNoise);
  constexpr std::array<int, 4> kCells = {6, 9, 4, 8};
  for (int channel = 0; channel < 4; ++channel) {
    std::vector<std::pair<float, int>> values;
    for (int k = 0; k < kNoise * kNoise; ++k) {
      float value = 0.0f;
      float strength = 1.0f;
      int cells = kCells[channel];
      for (int octave = 0; octave < 3; ++octave) {
        const int row = k / kNoise;
        const float x = static_cast<float>(k % kNoise * cells) / kNoise;
        const float z = static_cast<float>(row * cells) / kNoise;
        const int i = static_cast<int>(x);
        const int j = static_cast<int>(z);
        const auto smooth = [](float t) { return t * t * (3.0f - 2.0f * t); };
        const auto corner = [&](int right, int down) {
          return Unit(Hash(7000 + 10 * channel + octave, (i + right) % cells,
                           (j + down) % cells));
        };
        const float u = smooth(x - static_cast<float>(i));
        value += strength * std::lerp(std::lerp(corner(0, 0), corner(1, 0), u),
                                      std::lerp(corner(0, 1), corner(1, 1), u),
                                      smooth(z - static_cast<float>(j)));
        strength *= 0.45f;
        cells *= 2;
      }
      values.emplace_back(value, k);
    }
    std::ranges::sort(values);
    for (std::size_t rank = 0; rank < values.size(); ++rank) {
      pixels[4 * values[rank].second + channel] =
          static_cast<uint8_t>(255 * rank / (values.size() - 1));
    }
  }
  return pixels;
}

float TallestOf(const world::Turf& turf) {
  return std::max(turf.size().smallest() + turf.size().spread(),
                  turf.tall_size().smallest() + turf.tall_size().spread());
}

unsigned int Texture(const void* data, int width, int height, int format,
                     bool smooth) {
  const unsigned int id = rlLoadTexture(data, width, height, format, 1);
  const int filter =
      smooth ? RL_TEXTURE_FILTER_LINEAR : RL_TEXTURE_FILTER_NEAREST;
  rlTextureParameters(id, RL_TEXTURE_MIN_FILTER, filter);
  rlTextureParameters(id, RL_TEXTURE_MAG_FILTER, filter);
  return id;
}

}  // namespace

float GrassLeft(float metres, GrassDetail detail) {
  const Detail own = DetailOf(detail);
  if (metres >= own.reach) {
    return 0.0f;
  }
  return own.share *
         std::pow(std::min(1.0f, own.near / std::max(metres, 0.01f)),
                  kThinning);
}

Grass::Grass(const Terrain& terrain, const GroundPaint& paint,
             const world::Turf& turf, const world::Land& own, int land,
             std::span<const Brook> brooks, const Borderland& borderland)
    : meadow_(terrain, turf, own, land, brooks, borderland),
      seed_(terrain.seed()),
      corner_{terrain.corner().x, terrain.corner().z},
      tallest_(TallestOf(turf)),
      shader_(borderland.empty()
                  ? LoadGlslFiles("grass.vert", "grass.frag")
                  : LoadGlslFiles("grass_joined.vert", "grass_joined.frag")) {
  vertices_ = rlLoadVertexArray();
  rlEnableVertexArray(vertices_);
  corners_buffer_ =
      rlLoadVertexBuffer(kCorners.data(), sizeof(kCorners), false);
  rlSetVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, 3, RL_FLOAT,
                       false, 0, 0);
  rlEnableVertexAttribute(RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION);
  indices_ =
      rlLoadVertexBufferElement(kIndices.data(), sizeof(kIndices), false);
  rlDisableVertexArray();

  // The height, two parts of the normal, and the color in one number.
  const int corners = terrain.cells() + 1;
  std::vector<float> ground;
  ground.reserve(static_cast<std::size_t>(4) * corners * corners);
  for (int j = 0; j < corners; ++j) {
    for (int i = 0; i < corners; ++i) {
      const Vector3 normal = GroundNormal(terrain, i, j);
      const Color color = paint.At(i, j);
      ground.insert(
          ground.end(),
          {terrain.Corner(i, j), normal.x, normal.z,
           static_cast<float>(color.r * 65536 + color.g * 256 + color.b)});
    }
  }
  std::vector<uint8_t> spots;
  spots.reserve(4 * meadow_.spots().size());
  for (const Meadow::Spot& spot : meadow_.spots()) {
    for (const float value :
         {spot.cover, spot.tall, spot.vigor, spot.wood / Meadow::kNear}) {
      spots.push_back(static_cast<uint8_t>(
          std::lround(255.0f * std::clamp(value, 0.0f, 1.0f))));
    }
  }
  constexpr int kFloats = RL_PIXELFORMAT_UNCOMPRESSED_R32G32B32A32;
  constexpr int kBytes = RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
  textures_ = {
      Texture(Pattern().data(), kBladesWide, kBladesHigh, kFloats, false),
      Texture(ground.data(), corners, corners, kFloats, false),
      Texture(spots.data(), meadow_.side(), meadow_.side(), kBytes, true),
      Texture(WrappedNoise().data(), kNoise, kNoise, kBytes, true), 0};
  for (unsigned int& tread : treads_) {
    tread = Texture(trodden_.pixels().data(), Tread::kSide, Tread::kSide,
                    kBytes, true);
  }
  textures_.back() = treads_[tread_];
  constexpr std::array<const char*, 5> kNames = {"pattern", "ground", "meadow",
                                                 "noise", "tread"};
  for (int slot = 0; slot < static_cast<int>(kNames.size()); ++slot) {
    Set(kNames[slot], &slot, SHADER_UNIFORM_INT);
  }

  // Two kinds of sampler on one slot would keep it from drawing.
  constexpr int kShadows = ShadowMap::kSlot;
  Set("shadowMap", &kShadows, SHADER_UNIFORM_INT);

  const float half_size = terrain.half_size();
  Set("halfSize", &half_size, SHADER_UNIFORM_FLOAT);
  Set("northwest", &corner_, SHADER_UNIFORM_VEC2);
  if (!borderland.empty()) {
    Join(turf, borderland);
    return;
  }
  const Turfs one = Between(turf, turf);
  Set("sizes", one.sizes.data(), SHADER_UNIFORM_VEC4);
  Set("blade", one.blades.data(), SHADER_UNIFORM_VEC3);
  Set("tips", one.tips.data(), SHADER_UNIFORM_VEC3, 3);
  Set("heads", one.heads.data(), SHADER_UNIFORM_VEC3, 3);
  Set("head", one.head.data(), SHADER_UNIFORM_VEC3);
}

Grass::Turfs Grass::Between(const world::Turf& north,
                            const world::Turf& south) {
  Turfs both;
  std::size_t nth = 0;
  for (const world::Turf* turf : {&north, &south}) {
    both.sizes[nth] = {turf->size().smallest(), turf->size().spread(),
                       turf->tall_size().smallest(),
                       turf->tall_size().spread()};
    both.blades[nth] = {turf->width(), turf->lean(), turf->shine()};
    both.head[nth] = {turf->heads().share(), turf->heads().size(),
                      turf->heads().glow()};
    const auto colors = [nth](const auto& given, std::array<Vector3, 6>& of) {
      for (int k = 0; k < 3 && !given.empty(); ++k) {
        const Vector4 color = ColorNormalize(GetColor(given[k % given.size()]));
        of[3 * nth + k] = {color.x, color.y, color.z};
      }
    };
    colors(turf->tips(), both.tips);
    colors(turf->heads().colors(), both.heads);
    ++nth;
  }
  return both;
}

void Grass::Join(const world::Turf& turf, const Borderland& borderland) {
  turfs_ = {Between(turf, turf)};
  between_.assign(meadow_.tiles(), 0);
  for (const Borderland::Neighbor& next : borderland.neighbors()) {
    const int first = static_cast<int>(turfs_.size());
    for (std::size_t k = 0; k + 1 < next.grounds.size(); ++k) {
      const Borderland::Ground& north = next.grounds[k];
      const Borderland::Ground& south = next.grounds[k + 1];
      tallest_ =
          std::max({tallest_, TallestOf(north.turf), TallestOf(south.turf)});
      Turfs both = Between(north.turf, south.turf);
      both.band = {next.seam, 1.0f / kBlendBand, north.at, south.at};
      turfs_.push_back(both);
    }
    for (int j = 0; j < meadow_.tiles(); ++j) {
      const float share =
          SouthShare(next.seam, corner_.y + (static_cast<float>(j) + 0.5f) *
                                                Meadow::kTile);
      if (share > 0.0f && share < 1.0f) {
        between_[j] =
            first + static_cast<int>(Borderland::MixAt(next, share).north);
      }
    }
  }
}

Grass::~Grass() {
  for (std::size_t slot = 0; slot + 1 < textures_.size(); ++slot) {
    rlUnloadTexture(textures_[slot]);
  }
  for (const unsigned int tread : treads_) {
    rlUnloadTexture(tread);
  }
  rlUnloadVertexArray(vertices_);
  rlUnloadVertexBuffer(corners_buffer_);
  rlUnloadVertexBuffer(indices_);
  UnloadShader(shader_);
}

void Grass::Set(const char* name, const void* value, int type, int count) {
  const auto [place, added] = places_.try_emplace(name, -1);
  if (added) {
    place->second = GetShaderLocation(shader_, name);
  }
  SetShaderValueV(shader_, place->second, value, type, count);
}

void Grass::Update(float seconds, const Breeze& breeze, Vector2 middle,
                   std::span<const Foot> feet) {
  breeze_ = breeze;
  middle_ = middle;
  trodden_.Update(seconds, middle, feet);
  if (trodden_.changed()) {
    tread_ = (tread_ + 1) % treads_.size();
    rlUpdateTexture(treads_[tread_], 0, 0, Tread::kSide, Tread::kSide,
                    RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8,
                    trodden_.pixels().data());
    textures_.back() = treads_[tread_];
  }
}

void Grass::Gather(const Camera3D& camera, const Matrix& view_projection,
                   const Atmosphere& atmosphere, GrassDetail detail) {
  for (auto& [key, batch] : batches_) {
    batch.places.clear();
    batch.lifts.clear();
  }
  const float reach = std::min(DetailOf(detail).reach, atmosphere.fog_far);
  const Vector3 focus = FocusOf(camera);
  const int tiles = meadow_.tiles();
  const auto tile_at = [](float past) {
    return static_cast<int>(std::floor(past / Meadow::kTile));
  };
  const float across = camera.position.x - corner_.x;
  const float down = camera.position.z - corner_.y;
  const int left = std::max(tile_at(across - reach), 0);
  const int right = std::min(tile_at(across + reach), tiles - 1);
  const int top = std::max(tile_at(down - reach), 0);
  const int bottom = std::min(tile_at(down + reach), tiles - 1);
  for (int j = top; j <= bottom; ++j) {
    for (int i = left; i <= right; ++i) {
      const Meadow::Tile& tile = meadow_.TileAt(i, j);
      if (tile.cover <= 0.01f) {
        continue;
      }
      const float x = corner_.x + static_cast<float>(i) * Meadow::kTile;
      const float z = corner_.y + static_cast<float>(j) * Meadow::kTile;
      const BoundingBox box{
          .min = {x - tallest_, tile.lowest, z - tallest_},
          .max = {x + Meadow::kTile + tallest_, tile.highest + tallest_,
                  z + Meadow::kTile + tallest_}};
      if (!InSight(box, camera.position, view_projection, reach)) {
        continue;
      }
      const auto to = [&](Vector3 from) {
        return Vector3Distance(from, Vector3Clamp(from, box.min, box.max));
      };
      const float away = std::min(to(camera.position), to(focus));
      // Rounded up to a few numbers of blades, for few draws.
      constexpr float kSteps = 3.0f;
      const float left_over = GrassLeft(away, detail);
      const float stepped = std::exp2(
          std::ceil(std::log2(std::max(left_over, 0.001f)) * kSteps) / kSteps);
      const int blades =
          std::min(static_cast<int>(std::ceil(stepped * kBlades)), kBlades);
      int shape = 0;
      while (shape + 1 < static_cast<int>(kShapes.size()) &&
             away >= kShapes[shape + 1].from) {
        ++shape;
      }
      const uint32_t hash = Hash(seed_ + 6007, i, j);
      Batch& batch =
          batches_[{between_.empty() ? 0 : between_[j], shape, -blades}];
      batch.places.push_back({x, z, static_cast<float>(hash & 3), Unit(hash)});
      constexpr float kHalf = Meadow::kTile / 2.0f;
      batch.lifts.push_back(lift_ ? lift_(x + kHalf, z + kHalf) : 0.0f);
    }
  }
}

void Grass::Flush(int shape, int blades, const Batch& batch) {
  Set("perTile", &blades, SHADER_UNIFORM_INT);
  const int stalkless = shape > 0 ? 1 : 0;
  Set("stalkless", &stalkless, SHADER_UNIFORM_INT);
  for (std::size_t first = 0; first < batch.places.size();
       first += kTilesADraw) {
    const int count = static_cast<int>(
        std::min<std::size_t>(batch.places.size() - first, kTilesADraw));
    Set("tiles", &batch.places[first], SHADER_UNIFORM_VEC4, count);
    Set("lifts", &batch.lifts[first], SHADER_UNIFORM_FLOAT, count);
    rlEnableShader(shader_.id);
    rlDrawVertexArrayElementsInstanced(
        kShapes[shape].first, kShapes[shape].count, nullptr, count * blades);
    ++draws_;
    triangles_ += count * blades * kShapes[shape].count / 3;
  }
}

void Grass::Draw(const Camera3D& camera, const Matrix& view_projection,
                 const Atmosphere& atmosphere, GrassDetail detail) {
  draws_ = 0;
  triangles_ = 0;
  Gather(camera, view_projection, atmosphere, detail);

  const Detail own = DetailOf(detail);
  const Vector4 thins{own.share * kBlades, own.near, own.reach,
                      1.0f / std::sqrt(own.share)};
  Set("thins", &thins, SHADER_UNIFORM_VEC4);
  Set("eye", &camera.position, SHADER_UNIFORM_VEC3);
  const Vector3 focus = FocusOf(camera);
  Set("focus", &focus, SHADER_UNIFORM_VEC3);
  const Vector3 ahead = Vector3Subtract(camera.target, camera.position);
  const Vector3 right = Vector3Normalize(Vector3CrossProduct(ahead, camera.up));
  Set("right", &right, SHADER_UNIFORM_VEC3);
  const float pixel = 2.0f * std::tan(0.5f * camera.fovy * DEG2RAD) /
                      static_cast<float>(std::max(TargetHeight(), 1));
  Set("pixel", &pixel, SHADER_UNIFORM_FLOAT);
  const float clock = breeze_.clock();
  Set("clock", &clock, SHADER_UNIFORM_FLOAT);
  const Vector3 wind = breeze_.wind();
  Set("wind", &wind, SHADER_UNIFORM_VEC3);
  const Vector2 drift = breeze_.drift();
  Set("drift", &drift, SHADER_UNIFORM_VEC2);
  Set("middle", &middle_, SHADER_UNIFORM_VEC2);
  SetShaderValueMatrix(shader_, GetShaderLocation(shader_, "mvp"),
                       view_projection);

  rlDrawRenderBatchActive();
  for (int slot = 0; slot < static_cast<int>(textures_.size()); ++slot) {
    rlActiveTextureSlot(slot);
    rlEnableTexture(textures_[slot]);
  }
  rlDisableBackfaceCulling();
  rlEnableVertexArray(vertices_);
  int set = -1;
  for (const auto& [key, batch] : batches_) {
    const auto [between, shape, blades] = key;
    if (!turfs_.empty() && between != set && !batch.places.empty()) {
      const Turfs& both = turfs_[between];
      Set("bothSizes", both.sizes.data(), SHADER_UNIFORM_VEC4, 2);
      Set("bothBlades", both.blades.data(), SHADER_UNIFORM_VEC3, 2);
      Set("bothTips", both.tips.data(), SHADER_UNIFORM_VEC3, 6);
      Set("bothHeads", both.heads.data(), SHADER_UNIFORM_VEC3, 6);
      Set("bothHead", both.head.data(), SHADER_UNIFORM_VEC3, 2);
      Set("band", &both.band, SHADER_UNIFORM_VEC4);
      set = between;
    }
    Flush(shape, -blades, batch);
  }
  rlDisableVertexArray();
  rlEnableBackfaceCulling();
  for (int slot = static_cast<int>(textures_.size()) - 1; slot >= 0; --slot) {
    rlActiveTextureSlot(slot);
    rlDisableTexture();
  }
  rlDisableShader();
}

}  // namespace nanommo
