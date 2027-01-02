#include "client/scenery/castle/castle.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iterator>
#include <optional>
#include <utility>
#include <vector>

#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

#include "client/render/triangles.h"
#include "client/scenery/castle/model.h"
#include "common/content/castle.h"
#include "common/terrain/noise.h"

namespace nanommo {

namespace {

constexpr Vector3 kTorch{1.42f, 0.92f, 0.55f};

// Four sizes of noise that wrap round, each spread from 0 to 1.
Texture2D Noise() {
  constexpr int kSide = 128;
  constexpr int kCells[] = {42, 22, 11, 6};
  std::vector<unsigned char> pixels(4 * kSide * kSide);
  for (int channel = 0; channel < 4; ++channel) {
    for (int k = 0; k < kSide * kSide; ++k) {
      float value = 0.0f;
      float most = 0.0f;
      float strength = 1.0f;
      int cells = kCells[channel];
      for (int octave = 0; octave < 3 && cells <= kSide; ++octave) {
        const int row = k / kSide;
        const float x = static_cast<float>(k % kSide * cells) / kSide;
        const float y = static_cast<float>(row * cells) / kSide;
        const int i = static_cast<int>(x);
        const int j = static_cast<int>(y);
        const auto smooth = [](float t) { return t * t * (3.0f - 2.0f * t); };
        const auto corner = [&](int right, int down) {
          return Dice(4100u + 10u * static_cast<uint32_t>(channel) +
                          static_cast<uint32_t>(octave),
                      (i + right) % cells, (j + down) % cells);
        };
        const float u = smooth(x - static_cast<float>(i));
        value += strength * std::lerp(std::lerp(corner(0, 0), corner(1, 0), u),
                                      std::lerp(corner(0, 1), corner(1, 1), u),
                                      smooth(y - static_cast<float>(j)));
        most += strength;
        strength *= 0.55f;
        cells *= 2;
      }
      const float spread =
          std::clamp(1.7f * (value / most - 0.5f) + 0.5f, 0.0f, 1.0f);
      pixels[4 * k + channel] = static_cast<unsigned char>(255.0f * spread);
    }
  }
  Texture2D texture =
      LoadTextureFromImage({.data = pixels.data(),
                            .width = kSide,
                            .height = kSide,
                            .mipmaps = 1,
                            .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8});
  GenTextureMipmaps(&texture);
  SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
  SetTextureWrap(texture, TEXTURE_WRAP_REPEAT);
  return texture;
}

void Free(Mesh& mesh) {
  if (mesh.vertexCount > 0) {
    UnloadMesh(mesh);
  }
}

BoundingBox Joined(const BoundingBox& a, const BoundingBox& b) {
  return {Vector3Min(a.min, b.min), Vector3Max(a.max, b.max)};
}

CastleModel ModelAt(const castle::Castle& castle, Place middle,
                    const Look& look) {
  CastleModel model = ModelOf(castle, Storeys({PlanOf(castle).walk}), look);
  Move(model, middle);
  return model;
}

}  // namespace

Castle::Castle(ProgramPool& programs, const castle::Castle& castle,
               Place middle, const Look& look)
    : Castle(programs, ModelAt(castle, middle, look), castle.look(),
             castle.crag().height()) {}

Castle::Castle(ProgramPool& programs, CastleModel model,
               const castle::Look& look, float courts)
    : program_(programs, "castle.vert", "castle.frag"),
      noise_(Noise()),
      material_(LoadMaterialDefault()),
      floor_(GetColor(look.flags())) {
  material_.shader = program_.shader();
  material_.maps[MATERIAL_MAP_METALNESS].texture = noise_;
  program_.Set("courts", courts);
  const Vector4 moss = ColorNormalize(GetColor(look.moss()));
  program_.Set("mossTint", Vector3{moss.x, moss.y, moss.z});
  program_.Set("torchTint", kTorch);

  // All parts together take over 200 MB, and a part is on the GPU from here on.
  for (CastleModel::Part& part : model.parts) {
    Keep(part);
    part.works = {};
  }
  lamps_ = std::move(model.lamps);
  lanterns_ = std::move(model.lanterns);
  spouts_ = std::move(model.spouts);
  rooms_ = std::move(model.rooms);
}

Castle::~Castle() {
  for (CastlePart& part : parts_) {
    Free(part.main);
    Free(part.fine);
    Free(part.shut);
  }
  UnloadTexture(noise_);
  // The texture and the shader aren't the material's to unload.
  MemFree(material_.maps);
}

void Castle::Keep(const CastleModel::Part& made) {
  const Works& works = made.works;
  std::ranges::copy(works.fires, std::back_inserter(fires_));
  CastlePart part{.near = made.near, .inside = made.inside, .flat = made.flat};
  if (works.main.triangles() > 0) {
    part.main = works.main.Upload();
    part.box = GetMeshBoundingBox(part.main);
  }
  if (works.fine.triangles() > 0) {
    part.fine = works.fine.Upload();
    const BoundingBox box = GetMeshBoundingBox(part.fine);
    part.box = works.main.triangles() > 0 ? Joined(part.box, box) : box;
  }
  if (works.shut.triangles() > 0) {
    part.shut = works.shut.Upload();
  }
  for (Mesh* mesh : {&part.main, &part.fine, &part.shut}) {
    FreeCopies(mesh);
  }
  parts_.push_back(part);
}

void Castle::Draw(
    Vector3 eye, float fine, bool shadows,
    const std::function<bool(const BoundingBox&)>& shown,
    const std::function<void(const Mesh&, const Material&)>& draw) const {
  const auto far = [eye](const BoundingBox& box) {
    return Vector3Distance(eye, Vector3Clamp(eye, box.min, box.max));
  };
  // The rooms first, which hide the rest from someone inside.
  for (const bool inside : {true, false}) {
    for (const CastlePart& part : parts_) {
      const float away = far(part.box);
      if (part.inside != inside || (shadows && part.flat) || !shown(part.box)) {
        continue;
      }
      if (part.near > 0.0f && away > part.near) {
        if (part.shut.vertexCount > 0) {
          draw(part.shut, material_);
        }
        continue;
      }
      if (part.main.vertexCount > 0) {
        draw(part.main, material_);
      }
      if (part.fine.vertexCount > 0 && away < fine) {
        draw(part.fine, material_);
      }
    }
  }
}

std::optional<Vector2> Castle::StoreyAt(Vector3 at) const {
  std::optional<Vector2> storey;
  for (const BoundingBox& room : rooms_) {
    const bool in = at.x > room.min.x && at.x < room.max.x &&
                    at.y > room.min.y && at.y < room.max.y &&
                    at.z > room.min.z && at.z < room.max.z;
    // A tower goes up through the storeys of the wing it stands in.
    if (in && (!storey || room.max.y - room.min.y < storey->y - storey->x)) {
      storey = Vector2{room.min.y, room.max.y};
    }
  }
  return storey;
}

float Castle::Torchlit(Vector3 at) const {
  // Light that has bounced about a room goes further than that of a torch.
  constexpr float kFurther = 2.0f;
  float light = 0.0f;
  for (const Lamp& lamp : lamps_) {
    const float fall = std::max(
        1.0f - Vector3Distance(lamp.at, at) / (kFurther * lamp.reach), 0.0f);
    light += lamp.power * fall * fall;
  }
  return std::min(light, 1.0f);
}

std::optional<Vector2> Castle::ThrownShade(Vector3 at) const {
  // Of a figure close to one torch, which shortens between several.
  constexpr float kLongest = 1.1f;
  const std::optional<Vector2> storey = StoreyAt(at);
  if (!storey) {
    return std::nullopt;
  }
  Vector2 thrown{};
  float all = 0.0f;
  for (const Lamp& lamp : lamps_) {
    const float far = Vector3Distance(lamp.at, at);
    if (far >= lamp.reach || lamp.at.y < storey->x || lamp.at.y > storey->y) {
      continue;
    }
    const float fall = 1.0f - far / lamp.reach;
    const float light = lamp.power * lamp.power * fall * fall * fall * fall;
    const Vector2 away{at.x - lamp.at.x, at.z - lamp.at.z};
    // Not at all for one right over the head.
    thrown = Vector2Add(
        thrown,
        Vector2Scale(away, light / std::max(Vector2Length(away), 1.0f)));
    all += light;
  }
  return all > 0.0f ? Vector2Scale(thrown, kLongest / all) : thrown;
}

void Castle::Lights(Vector3 at, float indoors, Vector2 storey, float lamplight,
                    float clock, std::vector<PointLight>& lights) const {
  constexpr float kShine = 1.25f;
  // In meters, for a light to come and go gently on a stair.
  constexpr float kEdge = 1.0f;
  constexpr float kLevel = 3.0f;
  const auto within = [&](float y) {
    return std::clamp((y - storey.x) / kEdge + 1.0f, 0.0f, 1.0f) *
           std::clamp((storey.y - y) / kEdge + 1.0f, 0.0f, 1.0f);
  };
  for (PointLight& light : lights) {
    const float share = std::lerp(1.0f, within(light.at.y), indoors);
    for (float& channel : light.color) {
      channel *= share;
    }
  }
  const auto add = [&](const Lamp& lamp, float share) {
    if (share <= 0.0f || Vector3Distance(lamp.at, at) > lamp.reach + 12.0f) {
      return;
    }
    const float shine =
        kShine * share * lamp.power *
        (1.0f + 0.03f * std::sin(3.0f * clock + 3.0f * lamp.at.x + lamp.at.z));
    lights.push_back(
        {.at = lamp.at,
         .color = {shine * kTorch.x, shine * kTorch.y, shine * kTorch.z},
         .reach = lamp.reach,
         .painted = true});
  };
  for (const Lamp& lamp : lamps_) {
    const float over = std::max(std::abs(lamp.at.y - at.y) - kLevel, 0.0f);
    add(lamp,
        indoors * within(lamp.at.y) * std::max(1.0f - over / lamp.reach, 0.0f));
  }
  for (const Lamp& lamp : lanterns_) {
    add(lamp, (1.0f - indoors) * lamplight);
  }
}

}  // namespace nanommo
