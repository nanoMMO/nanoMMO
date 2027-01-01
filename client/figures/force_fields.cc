#include "client/figures/force_fields.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/figures/arts.h"
#include "client/render/glsl.h"
#include "common/terrain/hexagon.h"

namespace nanommo {

namespace {

constexpr float kSqrt3 = std::numbers::sqrt3_v<float>;

// Share of the health that `lit` moves by in a second.
constexpr float kFollows = 1.5f;

// A place on the foot of the hexagon, by how many sides it is along it.
Place Along(const std::array<Place, 6>& corners, float sides) {
  const float whole = std::floor(sides);
  const float share = sides - whole;
  const int k = static_cast<int>(whole) + 6;
  const Place& a = corners[k % 6];
  const Place& b = corners[(k + 1) % 6];
  return {.x = std::lerp(a.x, b.x, share), .z = std::lerp(a.z, b.z, share)};
}

// UploadMesh takes raylib's memory, and UnloadMesh frees it.
template <typename T, typename U>
U* Copied(const std::vector<T>& from) {
  U* to = static_cast<U*>(
      MemAlloc(static_cast<unsigned int>(from.size() * sizeof(T))));
  std::ranges::copy(
      std::as_bytes(std::span(from)),
      std::as_writable_bytes(std::span(to, from.size() * sizeof(T) / sizeof(U)))
          .begin());
  return to;
}

Mesh Uploaded(const ForceFields::Wall& wall) {
  Mesh mesh{};
  mesh.vertexCount = static_cast<int>(wall.at.size());
  mesh.triangleCount = static_cast<int>(wall.indices.size() / 3);
  mesh.vertices = Copied<Vector3, float>(wall.at);
  mesh.normals = Copied<Vector3, float>(wall.normals);
  mesh.texcoords = Copied<Vector2, float>(wall.within);
  mesh.tangents = Copied<Vector4, float>(wall.tiles);
  mesh.indices = Copied<uint16_t, uint16_t>(wall.indices);
  UploadMesh(&mesh, false);
  return mesh;
}

}  // namespace

// Pointed at the top, which puts the fold of a tile on a corner of the hexagon
// on its middle line.
//
//        1            half a tile, on one side of the line 0 1, which is
//       /|            2 triangles and 4 corners
//      2 |
//      | |
//      3 |
//       \|
//        0
ForceFields::Wall ForceFields::Lay(float side, float height) {
  const std::array<Place, 6> corners = Hexagon::Corners(side);
  const float wide = side * Hexagon::kCorner / static_cast<float>(kTiles);
  const float tall = wide / kSqrt3;
  const int rows = std::max(static_cast<int>(height / (1.5f * tall)), 1);
  Wall wall;
  for (int row = 0; row < rows; ++row) {
    const float up = tall * (1.0f + 1.5f * static_cast<float>(row));
    const float off = row % 2 == 0 ? 0.5f : 0.0f;
    for (int k = 0; k < 6 * kTiles; ++k) {
      const float along =
          (static_cast<float>(k) + off) / static_cast<float>(kTiles);
      const Place middle = Along(corners, along);
      const Vector4 tile{middle.x, up, middle.z,
                         Random(7, 0, static_cast<uint32_t>(row * 100 + k), 0)};
      for (const float hand : {-1.0f, 1.0f}) {
        const Place beside =
            Along(corners, along + 0.5f * hand / static_cast<float>(kTiles));
        const auto first = static_cast<uint16_t>(wall.at.size());
        const Vector3 out = Vector3Normalize(
            {hand * (beside.z - middle.z), 0.0f, hand * (middle.x - beside.x)});
        const auto add = [&](const Place& at, float over, Vector2 within) {
          wall.at.push_back({at.x, up + over * tall, at.z});
          wall.normals.push_back(out);
          wall.within.push_back(within);
          wall.tiles.push_back(tile);
        };
        const float point = 2.0f / kSqrt3;
        add(middle, -1.0f, {0.0f, -point});
        add(middle, 1.0f, {0.0f, point});
        add(beside, 0.5f, {hand, 0.5f * point});
        add(beside, -0.5f, {hand, -0.5f * point});
        for (const int corner : {0, 1, 2, 0, 2, 3}) {
          wall.indices.push_back(static_cast<uint16_t>(first + corner));
        }
      }
    }
  }
  return wall;
}

ForceFields::ForceFields()
    : shader_(LoadGlslFiles("force_field.vert", "force_field.frag")),
      material_(LoadMaterialDefault()) {
  material_.shader = shader_;
}

ForceFields::~ForceFields() {
  for (const auto& [size, mesh] : meshes_) {
    UnloadMesh(mesh);
  }
  // Frees the shader as well.
  UnloadMaterial(material_);
}

void ForceFields::Update(const std::vector<Figure>& figures, float seconds) {
  // Keeps the sine of it exact enough on a phone.
  constexpr float kDay = 600.0f;
  clock_ = std::fmod(clock_ + seconds, kDay);
  for (auto& [id, field] : fields_) {
    field.seen = false;
  }
  for (const Figure& figure : figures) {
    if (!figure.barrier) {
      continue;
    }
    const auto [found, fresh] = fields_.try_emplace(figure.id);
    Field& field = found->second;
    field.middle = figure.position;
    field.side = figure.girth;
    field.height = figure.height;
    field.color = figure.color;
    field.seen = true;
    field.since += seconds;
    for (Ring& ring : field.rings) {
      ring.age += seconds;
    }
    const bool stands = figure.to != protocol::MOTION_DEAD && figure.health > 0;
    if (stands != field.stands) {
      field.stands = stands;
      // One that comes into view is as it was before.
      field.since = fresh ? field.since : 0.0f;
    }
    if (stands) {
      field.share = static_cast<float>(figure.health) /
                    static_cast<float>(std::max(figure.max_health, 1));
    }
    const float step = kFollows * seconds;
    field.lit =
        fresh ? field.share
              : field.lit + std::clamp(field.share - field.lit, -step, step);
  }
  std::erase_if(fields_, [](const auto& entry) { return !entry.second.seen; });
}

void ForceFields::Strike(uint32_t id, Vector3 from) {
  const auto found = fields_.find(id);
  if (found == fields_.end() || !found->second.stands) {
    return;
  }
  Field& field = found->second;
  const Vector3 way = Vector3Subtract(from, field.middle);
  const float out = Hexagon::Out(way.x, way.z);
  if (out <= 0.0f) {
    return;
  }
  const float share = field.side / out;
  field.rings[field.next_ring] = {
      .at = {way.x * share, std::clamp(way.y, 0.0f, field.height),
             way.z * share},
      .age = 0.0f};
  field.next_ring =
      (field.next_ring + 1) % static_cast<int>(field.rings.size());
}

const Mesh& ForceFields::MeshOf(const Field& field) const {
  const auto [found, fresh] =
      meshes_.try_emplace(std::pair(field.side, field.height));
  if (fresh) {
    found->second = Uploaded(Lay(field.side, field.height));
  }
  return found->second;
}

std::pair<int, int> ForceFields::Draw(
    const Camera3D& camera, const Atmosphere& atmosphere,
    const std::function<bool(const BoundingBox&)>& in_view) const {
  int draws = 0;
  int triangles = 0;
  for (const auto& [id, field] : fields_) {
    const float far = field.side * Hexagon::kCorner;
    const Vector3 room{far, 0.0f, far};
    if (!field.Shown() ||
        !in_view({Vector3Subtract(field.middle, room),
                  Vector3Add(field.middle, {far, field.height, far})})) {
      continue;
    }
    if (draws++ == 0) {
      rlDrawRenderBatchActive();
      rlDisableBackfaceCulling();
      rlDisableDepthMask();
      rlSetBlendMode(BLEND_ALPHA);
      uniforms_.Set("eye", camera.position);
      uniforms_.Set("fogColor", atmosphere.sky);
      uniforms_.Set("fogNear", atmosphere.fog_near);
      uniforms_.Set("fogFar", atmosphere.fog_far);
      uniforms_.Set("clock", clock_);
    }
    const Vector4 color = ColorNormalize(field.color);
    const float risen =
        field.stands ? std::min(field.since / kRises, 1.0f) : 1.0f;
    const float burst = field.stands ? 0.0f : field.since;
    std::array<Vector4, 4> rings;
    for (std::size_t k = 0; k < rings.size(); ++k) {
      const Ring& ring = field.rings[k];
      rings[k] = {ring.at.x, ring.at.y, ring.at.z, ring.age / kRings};
    }
    uniforms_.Set("tint", Vector3{color.x, color.y, color.z});
    uniforms_.Set("height", field.height);
    uniforms_.Set("lit", field.lit);
    uniforms_.Set("risen", risen);
    uniforms_.Set("burst", burst);
    uniforms_.SetAll("rings", rings);
    const Mesh& mesh = MeshOf(field);
    DrawMesh(mesh, material_,
             MatrixTranslate(field.middle.x, field.middle.y, field.middle.z));
    triangles += mesh.triangleCount;
  }
  if (draws > 0) {
    rlEnableDepthMask();
    rlEnableBackfaceCulling();
  }
  return {draws, triangles};
}

void ForceFields::Lights(std::vector<PointLight>& lights) const {
  // Meters over the foot, and past the sides.
  constexpr float kUp = 2.5f;
  constexpr float kPast = 9.0f;
  for (const auto& [id, field] : fields_) {
    if (!field.Shown()) {
      continue;
    }
    const float bright = field.stands
                             ? 0.55f * std::min(field.since / kRises, 1.0f)
                             : 1.4f * (1.0f - field.since / kBursts);
    const Vector4 color = ColorNormalize(field.color);
    lights.push_back(
        {.at = Vector3Add(field.middle, {0.0f, kUp, 0.0f}),
         .color = {bright * color.x, bright * color.y, bright * color.z},
         .reach = field.side + kPast});
  }
}

}  // namespace nanommo
