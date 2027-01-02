#include "client/scenery/sky.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

namespace nanommo {
namespace {

// In meters, inside the 1000 that raylib draws.
constexpr float kDome = 800.0f;
// In meters above the sea.
constexpr float kLowest = 80.0f;
constexpr float kHighest = 130.0f;
constexpr int kShapes = 8;
constexpr uint32_t kFirstShape = 5;
// Height as a share of the length.
constexpr float kTall = 0.4f;
constexpr int kShadeDisks = 5;
// The picture of the clouds' shade, in pixels and in meters.
constexpr int kShadePixels = 128;
constexpr float kShadeAcross = 400.0f;

class Random {
 public:
  explicit Random(uint32_t seed) : state_(seed) {}

  float Between(float low, float high) {
    state_ += 0x9E3779B9u;
    uint32_t z = state_;
    z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
    z = (z ^ (z >> 13)) * 0xC2B2AE35u;
    z ^= z >> 16;
    return low + (high - low) * static_cast<float>(z >> 8) / 16777216.0f;
  }

 private:
  uint32_t state_;
};

// How far across the ground the light goes for a meter down.
Vector2 Slant(const Atmosphere& atmosphere) {
  constexpr float kLowest = 0.2f;
  const std::array<float, 3>& sun = atmosphere.sun;
  const Vector3 toward = Vector3Normalize({sun[0], sun[1], sun[2]});
  return Vector2Scale({toward.x, toward.z}, 1.0f / std::max(toward.y, kLowest));
}

// The share of the clouds that are out as single clouds, and not in the
// ceiling.
float Out(const Atmosphere& atmosphere) {
  return atmosphere.cloudiness * (1.0f - atmosphere.overcast);
}

}  // namespace

Sky::Sky()
    : dome_program_("sky.vert", "sky.frag"),
      cloud_program_("clouds.vert", "clouds.frag"),
      shade_program_("whole.vert", "shade.frag"),
      shade_(kShadePixels, kShadeAcross, 1,
             RL_PIXELFORMAT_UNCOMPRESSED_R8G8B8A8),
      dome_(LoadModelFromMesh(GenMeshSphere(1.0f, 24, 32))) {
  dome_.materials[0].shader = dome_program_.shader();
  for (int i = 0; i < kShapes; ++i) {
    const std::vector<CloudLobe> lobes =
        CumulusLobes(kFirstShape + 31u * static_cast<uint32_t>(i), kTall);
    Shape shape{.model = LoadModelFromMesh(CumulusMesh(lobes)),
                .shade = CumulusShade(lobes, kShadeDisks)};
    shape.model.materials[0].shader = cloud_program_.shader();
    shapes_.push_back(std::move(shape));
  }
}

Sky::~Sky() {
  UnloadModel(dome_);
  for (const Shape& shape : shapes_) {
    UnloadModel(shape.model);
  }
}

void Sky::Reshade() {
  for (Program* program : {&dome_program_, &cloud_program_, &shade_program_}) {
    program->Reload();
  }
  dome_.materials[0].shader = dome_program_.shader();
  for (Shape& shape : shapes_) {
    shape.model.materials[0].shader = cloud_program_.shader();
  }
}

void Sky::Gather(uint32_t seed, std::vector<SkyIsland> islands) {
  // In meters over the top of an island, for the trees on it.
  constexpr float kRoom = 22.0f;
  islands_ = std::move(islands);
  float lowest = kLowest;
  shaded_ = 0.0f;
  for (const SkyIsland& island : islands_) {
    lowest = std::max(lowest, island.height + kRoom);
    const float under = island.height - island.deep;
    shaded_ = shaded_ > 0.0f ? std::min(shaded_, under) : under;
  }
  Random random(seed * 7919u + 17u);
  clouds_.clear();
  for (int i = 0; i < kClouds; ++i) {
    Cloud cloud;
    cloud.at = {random.Between(-kSpread / 2, kSpread / 2),
                random.Between(-kSpread / 2, kSpread / 2)};
    cloud.height =
        random.Between(lowest, std::max(kHighest, lowest + kHighest - kLowest));
    cloud.rank = random.Between(0.0f, 1.0f);
    cloud.length = random.Between(55.0f, 120.0f);
    cloud.turn = random.Between(0.0f, 2.0f * PI);
    cloud.shape = static_cast<std::size_t>(random.Between(0.0f, 1.0f) *
                                           static_cast<float>(shapes_.size()));
    clouds_.push_back(cloud);
  }
}

Vector2 Sky::Blown(const Cloud& cloud, const Camera3D& camera,
                   float seconds) const {
  const Vector2 at = Vector2Add(cloud.at, Vector2Scale(kWind, seconds));
  const auto wrap = [](float d) {
    return d - kSpread * std::floor((d + kSpread / 2) / kSpread);
  };
  return {camera.position.x + wrap(at.x - camera.position.x),
          camera.position.z + wrap(at.y - camera.position.z)};
}

void Sky::Draw(const Camera3D& camera, const Atmosphere& atmosphere,
               float seconds) const {
  dome_program_.Set("horizon", atmosphere.sky);
  dome_program_.Set("zenith", atmosphere.zenith);
  dome_program_.Set("sun", atmosphere.sun);
  dome_program_.Set("disc", atmosphere.disc);
  dome_program_.Set("disc_low", atmosphere.disc_low);
  dome_program_.Set("size", atmosphere.disc_size);
  dome_program_.Set("swell", atmosphere.swell);
  dome_program_.Set("sky_glow", atmosphere.sky_glow);
  dome_program_.Set("rays", static_cast<float>(atmosphere.rays));
  dome_program_.Set("ray_glow", atmosphere.ray_glow);
  dome_program_.Set("moon", atmosphere.moon);
  dome_program_.Set("phase", atmosphere.moon_phase);
  dome_program_.Set("patches", atmosphere.patches);
  dome_program_.Set("stars", atmosphere.stars);
  dome_program_.Set("seconds", seconds);
  dome_program_.Set("overcast", atmosphere.overcast);
  dome_program_.Set("veil", atmosphere.veil);
  dome_program_.Set("clouds", atmosphere.clouds);
  dome_program_.Set("under", atmosphere.under);
  dome_program_.Set("auroraLow", atmosphere.aurora_low);
  dome_program_.Set("auroraHigh", atmosphere.aurora_high);
  dome_program_.Set("aurora", atmosphere.aurora);
  dome_program_.Set("rainbow", atmosphere.rainbow);
  dome_program_.Set("flash", atmosphere.flash);
  dome_program_.Set("strike", atmosphere.strike);
  rlDisableBackfaceCulling();
  rlDisableDepthMask();
  DrawModelEx(dome_, camera.position, {0.0f, 1.0f, 0.0f}, 0.0f,
              {kDome, kDome, kDome}, WHITE);
  rlEnableDepthMask();
  rlEnableBackfaceCulling();

  cloud_program_.Set("eye", camera.position);
  cloud_program_.Set("sun", atmosphere.sun);
  cloud_program_.Set("clouds", atmosphere.clouds);
  cloud_program_.Set("under", atmosphere.under);
  cloud_program_.Set("horizon", atmosphere.sky);
  // Gone before the square's edge, where they jump to the other side.
  cloud_program_.Set("fadeNear", 0.28f * kSpread);
  cloud_program_.Set("fadeFar", 0.48f * kSpread);
  for (const Cloud& cloud : clouds_) {
    if (cloud.rank >= Out(atmosphere)) {
      continue;
    }
    const Vector2 at = Blown(cloud, camera, seconds);
    DrawModelEx(shapes_[cloud.shape].model, {at.x, cloud.height, at.y},
                {0.0f, 1.0f, 0.0f}, RAD2DEG * cloud.turn,
                {cloud.length, cloud.length, cloud.length}, WHITE);
  }
}

std::array<Vector4, Sky::kShadows> Sky::Shadows(const Camera3D& camera,
                                                const Atmosphere& atmosphere,
                                                float seconds) const {
  std::vector<Vector4> disks;
  for (const Cloud& cloud : clouds_) {
    if (cloud.rank >= Out(atmosphere)) {
      continue;
    }
    const Vector2 at = Blown(cloud, camera, seconds);
    for (const CloudLobe& disk : shapes_[cloud.shape].shade) {
      const Vector3 off = Vector3Scale(
          Vector3RotateByAxisAngle(disk.at, {0.0f, 1.0f, 0.0f}, cloud.turn),
          cloud.length);
      disks.push_back({at.x + off.x, at.y + off.z, cloud.height + off.y,
                       cloud.length * disk.radius});
    }
  }
  const auto away = [&](const Vector4& disk) {
    return Vector2Distance({disk.x, disk.y},
                           {camera.target.x, camera.target.z});
  };
  std::ranges::sort(disks, {}, away);
  std::array<Vector4, kShadows> shadows{};
  std::copy_n(disks.begin(), std::min<size_t>(disks.size(), kShadows),
              shadows.begin());
  return shadows;
}

bool Sky::Shades(const Atmosphere& atmosphere) const {
  return shade_.ready() && (!islands_.empty() ||
                            std::ranges::any_of(clouds_, [&](const Cloud& c) {
                              return c.rank < Out(atmosphere);
                            }));
}

void Sky::CastShade(const Camera3D& camera, const Atmosphere& atmosphere,
                    float seconds) const {
  if (!Shades(atmosphere)) {
    return;
  }
  const Vector2 slant = Slant(atmosphere);
  const Vector3& at = camera.target;
  // From above, the land is in view much further away.
  constexpr float kWidest = 900.0f;
  shade_.set_across(
      std::clamp(2.0f * atmosphere.fog_far, kShadeAcross, kWidest));
  shade_.Begin({at.x - slant.x * at.y, at.z - slant.y * at.y});
  const std::array<Vector4, kShadows> shadows =
      Shadows(camera, atmosphere, seconds);
  shade_program_.SetAll("clouds", shadows);
  shade_program_.Set("place", shade_.place());
  shade_program_.Set("slant", slant);
  shade_program_.Set("shade", kShade);
  // About where an island is as wide as it gets.
  constexpr float kWaist = 0.15f;
  constexpr float kIslandShade = 0.72f;
  std::array<Vector4, kIslands> places{};
  std::array<Vector4, kIslands> ways{};
  // The closest, if several lands have more.
  std::vector<SkyIsland> closest = islands_;
  if (closest.size() > kIslands) {
    std::ranges::partial_sort(closest, closest.begin() + kIslands, {},
                              [&at](const SkyIsland& island) {
                                return std::hypot(island.x - at.x,
                                                  island.z - at.z);
                              });
  }
  const int count = static_cast<int>(std::min(closest.size(), kIslands));
  for (int k = 0; k < count; ++k) {
    const SkyIsland& island = closest[k];
    const float turn = 2.0f * PI * island.facing;
    places[k] = {island.x, island.z, island.height - kWaist * island.deep,
                 0.5f * island.across};
    ways[k] = {std::sin(turn), -std::cos(turn), island.wide,
               static_cast<float>(island.seed)};
  }
  shade_program_.Set("islandCount", count);
  shade_program_.SetAll("islands", places);
  shade_program_.SetAll("islandWays", ways);
  shade_program_.Set("islandShade", kIslandShade);
  shade_.Fill(shade_program_.shader());
  shade_.End();
  shade_.Bind(0, kShadeSlot);
}

void Sky::Shade(const Uniforms& shader, const Atmosphere& atmosphere) const {
  shader.Set("cloudPlace", shade_.place());
  shader.Set("slant", Slant(atmosphere));
  shader.Set("cloudMap", kShadeSlot);
  shader.Set("cloudShade", Shades(atmosphere) ? kShade : 0.0f);
  shader.Set("islandsFrom", shaded_);
}

}  // namespace nanommo
