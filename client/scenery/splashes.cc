#include "client/scenery/splashes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/triangles.h"

namespace nanommo {

namespace {

constexpr int kMostCorners = 9000;
constexpr std::size_t kMostCrowns = 24;
constexpr std::size_t kMostDrops = 220;

// Radii of the crowns in meters.
constexpr float kEnters = 0.42f;
constexpr float kDives = 0.7f;
constexpr float kComesUp = 0.5f;
constexpr float kKicks = 0.26f;

// Meters from the waist along the body.
constexpr float kHead = 0.6f;
constexpr float kFeet = -1.0f;

// Seconds.
constexpr float kBubbles = 0.4f;

constexpr float kGravity = 9.8f;
// m/s and seconds.
constexpr float kBubbleRise = 0.7f;
constexpr float kEmberRise = 1.1f;
constexpr float kEmberLasts = 1.1f;

constexpr float kLavaGlow = 1.1f;

// `along` is in meters from the waist to the head of a man of 1.8 m.
Vector3 OnBody(const Figure& figure, float along) {
  constexpr float kWaist = 1.1f;
  constexpr float kMan = 1.8f;
  const Stroke stroke = StrokeOf(figure);
  const float out = along * figure.height / kMan * std::sin(stroke.pitch);
  return Vector3Add(figure.position,
                    {out * std::sin(figure.yaw),
                     kWaist + stroke.lift +
                         along * figure.height / kMan * std::cos(stroke.pitch),
                     out * std::cos(figure.yaw)});
}

float Eased(float t) { return t * t * (3.0f - 2.0f * t); }

// Height of a crown over its life, with the peak at a third of it.
float RiseAt(float t) {
  constexpr float kPeak = 0.34f;
  return t < kPeak ? std::sin(0.5f * PI * t / kPeak)
                   : 1.0f - Eased((t - kPeak) / (1.0f - kPeak));
}

}  // namespace

Splashes::Splashes(const Liquid& liquid, bool lava, Shader shader)
    : shader_(shader),
      lava_(lava),
      pale_(lava_ ? liquid.seam : liquid.edge),
      tint_(lava_ ? ColorLerp(liquid.seam, liquid.crust, 0.5f)
                  : ColorLerp(liquid.edge, liquid.shallow, 0.35f)) {
  pale_.a = tint_.a = 255;
  Mesh mesh{};
  mesh.vertexCount = kMostCorners;
  mesh.triangleCount = kMostCorners / 3;
  mesh.vertices =
      static_cast<float*>(MemAlloc(kMostCorners * 3 * sizeof(float)));
  mesh.normals =
      static_cast<float*>(MemAlloc(kMostCorners * 3 * sizeof(float)));
  mesh.colors = static_cast<unsigned char*>(MemAlloc(kMostCorners * 4));
  UploadMesh(&mesh, true);
  model_ = LoadModelFromMesh(mesh);
  model_.materials[0].shader = shader_;
}

// UnloadModel leaves the shader alone.
Splashes::~Splashes() { UnloadModel(model_); }

float Splashes::Roll() {
  uint32_t x = ++rolls_ * 0x9E3779B9u;
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  return static_cast<float>(x >> 8) * (1.0f / 16777216.0f);
}

void Splashes::Follow(const std::vector<Figure>& figures) {
  for (auto& [who, swimmer] : swimmers_) {
    swimmer.seen = false;
  }
  for (const Figure& figure : figures) {
    if (figure.tower || figure.dissolve > 0.0f || figure.depth <= 0.0f) {
      continue;
    }
    Swimmer& was =
        swimmers_
            .try_emplace(Who(figure), Swimmer{.swim = figure.swim,
                                              .strokes = figure.strokes})
            .first->second;
    was.seen = true;
    if (figure.swim == Swim::kUnder && was.swim != Swim::kUnder) {
      Throw(OnBody(figure, kFeet), kDives);
    } else if (figure.swim == Swim::kSurface && was.swim == Swim::kUnder) {
      Throw(OnBody(figure, kHead), kComesUp);
    } else if (figure.swim == Swim::kSurface && was.swim == Swim::kNone) {
      Throw(figure.position, kEnters);
    }
    const Stroke stroke = StrokeOf(figure);
    // The crawl has a strong kick with each arm.
    const float kicks = stroke.crawl > 0.5f ? 2.0f : 1.0f;
    const bool kicked =
        std::floor(kicks * figure.strokes) > std::floor(kicks * was.strokes);
    if (kicked && figure.swim == Swim::kSurface && stroke.share > 0.6f) {
      Throw(OnBody(figure, kFeet), kKicks * (1.0f + 0.35f * stroke.crawl),
            figure.yaw + PI, 0.7f * PI);
    }
    if (figure.swim == Swim::kUnder && !lava_ &&
        (kicked || clock_ - was.bubbled > kBubbles)) {
      was.bubbled = clock_;
      Bubble(OnBody(figure, kHead));
    }
    was.swim = figure.swim;
    was.strokes = figure.strokes;
  }
  std::erase_if(swimmers_,
                [](const auto& entry) { return !entry.second.seen; });
}

void Splashes::Throw(Vector3 at, float size, float yaw, float arc) {
  if (crowns_.size() >= kMostCrowns) {
    return;
  }
  crowns_.push_back(
      {.at = at, .size = size, .yaw = yaw, .arc = arc, .seed = ++rolls_});
  fresh_ = true;
}

void Splashes::Spatter(const Crown& crown) {
  const int drops = static_cast<int>(std::lround(4.0f + 8.0f * crown.size));
  for (int i = 0; i < drops && drops_.size() < kMostDrops; ++i) {
    const float way = crown.yaw + crown.arc * (Roll() - 0.5f);
    const float out = crown.size * (0.8f + 1.1f * Roll());
    const float up = (1.9f + 2.2f * Roll()) * std::sqrt(crown.size + 0.25f);
    const Vector3 speed{out * std::sin(way), lava_ ? 0.5f * up : up,
                        out * std::cos(way)};
    drops_.push_back(
        {.kind = lava_ ? Drop::Kind::kEmber : Drop::Kind::kWater,
         .at = Vector3Add(crown.at, {0.35f * speed.x, 0.0f, 0.35f * speed.z}),
         .speed = speed,
         .size = 0.022f + 0.03f * crown.size * (0.5f + Roll()),
         .phase = 6.28f * Roll()});
  }
}

void Splashes::Bubble(Vector3 at) {
  for (int i = 0; i < 2 && drops_.size() < kMostDrops; ++i) {
    drops_.push_back(
        {.kind = Drop::Kind::kBubble,
         .at = Vector3Add(
             at, {0.24f * (Roll() - 0.5f), 0.1f * i, 0.24f * (Roll() - 0.5f)}),
         .speed = {0.0f, kBubbleRise * (0.8f + 0.5f * Roll()), 0.0f},
         .size = 0.022f + 0.035f * Roll(),
         .phase = 6.28f * Roll()});
  }
}

void Splashes::Update(float seconds, const Surface& surface) {
  clock_ += seconds;
  held_ += seconds;
  if (crowns_.empty() && drops_.empty()) {
    held_ = 0.0f;
    shown_ = 0;
    return;
  }
  if (!fresh_ && rate_ > 0.0f && held_ < 1.0f / rate_) {
    return;
  }
  const float step = held_;
  held_ = 0.0f;
  fresh_ = false;
  for (Crown& crown : crowns_) {
    crown.at.y = surface(crown.at.x, crown.at.z);
    if (crown.age <= 0.0f) {
      Spatter(crown);
    }
    crown.age += step;
  }
  std::erase_if(crowns_,
                [](const Crown& crown) { return crown.age >= kLasts; });
  for (Drop& drop : drops_) {
    drop.age += step;
    if (drop.kind == Drop::Kind::kWater) {
      drop.speed.y -= kGravity * step;
    } else if (drop.kind == Drop::Kind::kEmber) {
      drop.speed = Vector3Lerp(drop.speed, {0.0f, kEmberRise, 0.0f},
                               std::min(2.5f * step, 1.0f));
    }
    drop.at = Vector3Add(drop.at, Vector3Scale(drop.speed, step));
  }
  std::erase_if(drops_, [&surface](const Drop& drop) {
    if (drop.kind == Drop::Kind::kEmber) {
      return drop.age >= kEmberLasts;
    }
    const float over = drop.at.y - surface(drop.at.x, drop.at.z);
    return drop.kind == Drop::Kind::kBubble
               ? over >= 0.0f
               : drop.speed.y < 0.0f && over <= 0.0f;
  });
  positions_.clear();
  normals_.clear();
  colors_.clear();
  for (const Crown& crown : crowns_) {
    Add(crown);
  }
  for (const Drop& drop : drops_) {
    Add(drop);
  }
  Upload();
}

void Splashes::Add(const Crown& crown) {
  const auto dice = [&crown](int petal, int die) {
    uint32_t x =
        (crown.seed * 37u + static_cast<uint32_t>(petal)) * 0x9E3779B9u +
        static_cast<uint32_t>(die) * 0x85EBCA6Bu;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 13;
    return static_cast<float>(x & 0xffff) / 65535.0f;
  };
  const float t = std::clamp(crown.age / kLasts, 0.0f, 1.0f);
  const int petals =
      std::max(3, static_cast<int>(std::lround(crown.arc * 1.6f)));
  const float wide = crown.arc / static_cast<float>(petals);
  const float foot = crown.size * (0.5f + 0.4f * t);
  for (int i = 0; i < petals; ++i) {
    const float way = crown.yaw +
                      wide * (static_cast<float>(i) + 0.5f -
                              0.5f * static_cast<float>(petals)) +
                      0.25f * wide * (dice(i, 1) - 0.5f);
    const float tall = crown.size * (0.75f + 0.75f * dice(i, 2)) * RiseAt(t);
    const float half = 0.5f * wide * (0.75f + 0.35f * dice(i, 3));
    const auto at = [&](float out, float aside, float up) {
      return Vector3{crown.at.x + out * std::sin(way + aside), crown.at.y + up,
                     crown.at.z + out * std::cos(way + aside)};
    };
    // Under the waves at the foot.
    const Vector3 left = at(foot, -half, -0.15f);
    const Vector3 right = at(foot, half, -0.15f);
    const Vector3 high_left = at(1.12f * foot, -0.62f * half, 0.55f * tall);
    const Vector3 high_right = at(1.12f * foot, 0.62f * half, 0.55f * tall);
    const Vector3 tip =
        at(1.5f * foot, 0.3f * half * (dice(i, 4) - 0.5f), tall);
    const Vector3 normal =
        Vector3Normalize({std::sin(way), 0.9f, std::cos(way)});
    const Color color = i % 3 == 1 ? tint_ : pale_;
    Add(left, right, high_right, normal, color);
    Add(left, high_right, high_left, normal, color);
    Add(high_left, high_right, tip, normal, color);
  }
}

void Splashes::Add(const Drop& drop) {
  const bool falls = drop.kind == Drop::Kind::kWater;
  Vector3 at = drop.at;
  float size = drop.size;
  if (drop.kind == Drop::Kind::kBubble) {
    at.x += 0.05f * std::sin(5.0f * drop.age + drop.phase);
    at.z += 0.05f * std::cos(4.1f * drop.age + drop.phase);
  } else if (drop.kind == Drop::Kind::kEmber) {
    at.x += 0.08f * std::sin(4.0f * drop.age + drop.phase);
    size *= 1.2f * (1.0f - drop.age / kEmberLasts);
  }
  const Vector3 along = falls && Vector3Length(drop.speed) > 0.1f
                            ? Vector3Normalize(drop.speed)
                            : Vector3{0.0f, 1.0f, 0.0f};
  const Vector3 side = Vector3Normalize(Vector3CrossProduct(
      along, std::abs(along.y) > 0.9f ? Vector3{1.0f, 0.0f, 0.0f}
                                      : Vector3{0.0f, 1.0f, 0.0f}));
  const Vector3 across = Vector3CrossProduct(along, side);
  const Vector3 front = Vector3Add(at, Vector3Scale(along, size));
  const Vector3 back =
      Vector3Subtract(at, Vector3Scale(along, (falls ? 2.4f : 1.0f) * size));
  const std::array<Vector3, 4> round = {
      Vector3Add(at, Vector3Scale(side, size)),
      Vector3Add(at, Vector3Scale(across, size)),
      Vector3Subtract(at, Vector3Scale(side, size)),
      Vector3Subtract(at, Vector3Scale(across, size))};
  for (std::size_t i = 0; i < round.size(); ++i) {
    const Vector3& a = round[i];
    const Vector3& b = round[(i + 1) % round.size()];
    for (const Vector3& end : {front, back}) {
      const Vector3 out = Vector3Normalize(Vector3Subtract(
          Vector3Scale(Vector3Add(Vector3Add(a, b), end), 1.0f / 3.0f), at));
      Add(a, b, end, out, pale_);
    }
  }
}

// Both sides show.
void Splashes::Add(Vector3 a, Vector3 b, Vector3 c, Vector3 normal,
                   Color color) {
  if (positions_.size() + 18 > 3 * static_cast<std::size_t>(kMostCorners)) {
    return;
  }
  for (const Vector3& corner : {a, b, c, a, c, b}) {
    positions_.insert(positions_.end(), {corner.x, corner.y, corner.z});
    normals_.insert(normals_.end(), {normal.x, normal.y, normal.z});
    colors_.insert(colors_.end(), {color.r, color.g, color.b, color.a});
  }
}

void Splashes::Upload() {
  shown_ = static_cast<int>(positions_.size() / 3);
  if (shown_ == 0) {
    return;
  }
  const Mesh& mesh = model_.meshes[0];
  UpdateMeshBuffer(mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION,
                   positions_.data(),
                   static_cast<int>(positions_.size() * sizeof(float)), 0);
  UpdateMeshBuffer(mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL,
                   normals_.data(),
                   static_cast<int>(normals_.size() * sizeof(float)), 0);
  UpdateMeshBuffer(mesh, RL_DEFAULT_SHADER_ATTRIB_LOCATION_COLOR,
                   colors_.data(), static_cast<int>(colors_.size()), 0);
}

void Splashes::Draw() const {
  const int emission = GetShaderLocation(shader_, "emission");
  const auto glow = [&](float value) {
    SetShaderValue(shader_, emission, &value, SHADER_UNIFORM_FLOAT);
  };
  if (lava_) {
    glow(kLavaGlow);
  }
  Mesh shown = model_.meshes[0];
  shown.vertexCount = shown_;
  shown.triangleCount = shown_ / 3;
  DrawMesh(shown, model_.materials[0], MatrixIdentity());
  if (lava_) {
    glow(0.0f);
  }
}

}  // namespace nanommo
