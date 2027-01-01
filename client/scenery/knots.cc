#include "client/scenery/knots.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <numbers>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/figures/held_poses.h"
#include "client/render/glsl.h"
#include "client/render/triangles.h"
#include "client/scenery/carpentry.h"
#include "common/content/world.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// Meters over the ground.
constexpr float kUp = 2.05f;

// Meters from the player, for full and for no anger.
constexpr float kAngry = 2.5f;
constexpr float kCalm = 11.0f;

// Share of its size, over a gate that doesn't open yet.
constexpr float kAsleep = 0.4f;

// Meters kept free round the line from the camera to the player's chest, and
// round the camera.
constexpr float kLine = 0.35f;
constexpr float kLens = 0.5f;
// Meters from the middle to most of the strands, and to most of the whips.
constexpr float kStrandReach = 1.7f;
constexpr float kWhipReach = 2.4f;

// Meters from the middle, where bolts end. See Knot::struck.
constexpr Vector3 kCrystal{3.0f, 2.55f, 3.0f};
constexpr Vector3 kPaving{1.1f, -kUp, 1.1f};

// Meters closer to the camera than the player, for a knot between the two.
constexpr float kBetween = 1.0f;

// Parts of the mesh, as in knot.vert.
constexpr float kStrand = 0.0f;
constexpr float kWhip = 1.0f;
constexpr float kCore = 2.0f;
constexpr float kShard = 3.0f;
constexpr float kBolt = 4.0f;

constexpr int kStrands = 5;
constexpr int kWhips = 5;
constexpr int kShards = 14;
constexpr int kBolts = 3;

struct Vertices {
  std::vector<float> positions;
  std::vector<float> parts;
  std::vector<float> corners;
  std::vector<uint16_t> indices;

  int Add(Vector3 at, float part, float number, int corner) {
    positions.insert(positions.end(), {at.x, at.y, at.z});
    parts.insert(parts.end(), {part, number});
    corners.insert(corners.end(),
                   {corner == 0 ? 1.0f : 0.0f, corner == 1 ? 1.0f : 0.0f,
                    corner == 2 ? 1.0f : 0.0f, 1.0f});
    return static_cast<int>(positions.size() / 3) - 1;
  }

  // `columns` + 1 vertices in each of `rows` + 1 rows.
  void Grid(int rows, int columns, float part, float number, auto at) {
    const int first = static_cast<int>(positions.size() / 3);
    for (int row = 0; row <= rows; ++row) {
      for (int column = 0; column <= columns; ++column) {
        Add(at(static_cast<float>(row) / static_cast<float>(rows),
               static_cast<float>(column) / static_cast<float>(columns)),
            part, number, (row % 3 + 3 - column % 3) % 3);
      }
    }
    for (int row = 0; row < rows; ++row) {
      for (int column = 0; column < columns; ++column) {
        const int a = first + row * (columns + 1) + column;
        const int b = a + columns + 1;
        for (const int k : {a, b, a + 1, a + 1, b, b + 1}) {
          indices.push_back(static_cast<uint16_t>(k));
        }
      }
    }
  }
};

Mesh BuildMesh() {
  Vertices vertices;
  const auto round = [](float along, float share) {
    return Vector3{along, std::cos(kTurn * share), std::sin(kTurn * share)};
  };
  for (int k = 0; k < 2 * kStrands; ++k) {
    vertices.Grid(44, 6, kStrand, 0.5f * static_cast<float>(k), round);
  }
  for (int k = 0; k < kWhips; ++k) {
    vertices.Grid(20, 6, kWhip, static_cast<float>(k), round);
  }
  vertices.Grid(14, 20, kCore, 0.0f, [](float row, float column) {
    const float down = std::numbers::pi_v<float> * row;
    const float turn = kTurn * column;
    return Vector3{std::sin(down) * std::cos(turn), std::cos(down),
                   std::sin(down) * std::sin(turn)};
  });
  for (int k = 0; k < kShards; ++k) {
    for (const float up : {-1.0f, 1.0f}) {
      for (int side = 0; side < 3; ++side) {
        int corner = 0;
        for (const Vector3& at :
             {Vector3{0.0f, up, 0.0f},
              Vector3{std::cos(kTurn * side / 3.0f), 0.0f,
                      std::sin(kTurn * side / 3.0f)},
              Vector3{std::cos(kTurn * (side + 1) / 3.0f), 0.0f,
                      std::sin(kTurn * (side + 1) / 3.0f)}}) {
          vertices.indices.push_back(static_cast<uint16_t>(
              vertices.Add(at, kShard, static_cast<float>(k), corner++)));
        }
      }
    }
  }
  for (int k = 0; k < kBolts; ++k) {
    vertices.Grid(9, 1, kBolt, static_cast<float>(k),
                  [](float along, float side) {
                    return Vector3{along, 2.0f * side - 1.0f, 0.0f};
                  });
  }
  Mesh mesh{};
  mesh.vertexCount = static_cast<int>(vertices.positions.size() / 3);
  mesh.triangleCount = static_cast<int>(vertices.indices.size() / 3);
  mesh.vertices = MeshArray(vertices.positions);
  mesh.texcoords = MeshArray(vertices.parts);
  mesh.tangents = MeshArray(vertices.corners);
  mesh.indices = MeshArray(vertices.indices);
  UploadMesh(&mesh, false);
  return mesh;
}

void Set(Shader shader, const char* name, const void* value, int type) {
  SetShaderValue(shader, GetShaderLocation(shader, name), value, type);
}

// Rises over kSwallow and falls again behind the player.
float GulpOf(const Knot& knot) {
  if (!knot.swallowed) {
    return 0.0f;
  }
  const float share = *knot.swallowed / Knots::kSwallow;
  return share < 1.0f ? Knots::Drawn(*knot.swallowed)
                      : std::max(1.0f - 1.5f * (share - 1.0f), 0.0f);
}

}  // namespace

Knots::Knots()
    : shader_(LoadGlslFiles("knot.vert", "knot.frag")),
      mesh_(BuildMesh()),
      material_(LoadMaterialDefault()) {
  material_.shader = shader_;
}

Knots::~Knots() {
  UnloadMesh(mesh_);
  // Frees the shader as well.
  UnloadMaterial(material_);
}

void Knots::Hang(const Terrain& terrain, int land) {
  for (const Gate& gate : Gates()) {
    if (gate.land != land) {
      continue;
    }
    const Place& place = gate.place;
    const world::Magic& magic = BiomeOf(gate.to).magic();
    knots_.push_back(
        {.to = gate.to,
         .at = {place.x, terrain.Height(place.x, place.z) + kUp, place.z},
         .yaw = gate.facing.value_or(0.0f),
         .struck = gate.pillars ? kCrystal : kPaving,
         .color = ColorOf(magic.strands()),
         .shade = ColorOf(magic.shade()),
         .sparks = ColorOf(magic.sparks()),
         .phase = 3.7f * static_cast<float>(knots_.size())});
  }
}

void Knots::Open(int land, const std::set<std::string>& flags) {
  for (Knot& knot : knots_) {
    const Gate* gate = GateBetween(land, knot.to);
    knot.opens = gate == nullptr || Opens(*gate, flags);
  }
}

void Knots::Update(float seconds, Vector3 player) {
  held_ += seconds;
  const bool next = held_ * kPosesASecond >= 1.0f;
  if (next) {
    held_ = 0.0f;
  }
  for (Knot& knot : knots_) {
    const float away = std::hypot(player.x - knot.at.x, player.z - knot.at.z);
    const float close =
        knot.opens ? std::clamp((kCalm - away) / (kCalm - kAngry), 0.0f, 1.0f)
                   : 0.0f;
    const float to =
        std::max(close * close * (3.0f - 2.0f * close), GulpOf(knot));
    const float eased = 1.0f - std::exp(-3.0f * seconds);
    knot.anger += (to - knot.anger) * eased;
    knot.size += ((knot.opens ? 1.0f : kAsleep) - knot.size) * eased;
    knot.phase += seconds * (0.8f + 0.9f * knot.anger);
    knot.shown = next ? knot.phase : knot.shown;
    if (knot.swallowed) {
      *knot.swallowed += seconds;
      if (*knot.swallowed > 3.0f * kSwallow) {
        knot.swallowed.reset();
      }
    }
  }
}

const Knot* Knots::Swallow(Vector3 from, float near) {
  Knot* closest = nullptr;
  for (Knot& knot : knots_) {
    const float away = std::hypot(from.x - knot.at.x, from.z - knot.at.z);
    if (away < near && std::abs(from.y - knot.at.y) < 2.0f * kUp) {
      near = away;
      closest = &knot;
    }
  }
  if (closest != nullptr) {
    closest->swallowed = 0.0f;
    closest->from = {from.x, from.y + 0.9f, from.z};
  }
  return closest;
}

float Knots::Drawn(float seconds) {
  const float share = std::clamp(seconds / kSwallow, 0.0f, 1.0f);
  return share * share * (3.0f - 2.0f * share);
}

Vector3 Knots::Path(Vector3 knot, Vector3 from, float drawn) {
  // A figure's position is at its feet.
  const Vector3 into{knot.x, knot.y - 0.9f, knot.z};
  return Vector3Lerp(from, into, drawn);
}

float Knots::Fits(const Knot& knot, const Camera3D& camera, float yields) {
  const Vector3 from = Vector3Subtract(knot.at, camera.position);
  const float near = Clamp(
      (Vector3Length(from) - kLens) / (kWhipReach * knot.size), 0.0f, 1.0f);
  const Vector3 way = Vector3Subtract(camera.target, camera.position);
  const float far = std::max(Vector3Length(way), 0.01f);
  const float along = Vector3DotProduct(from, way) / far;
  const float off =
      Vector3Length(Vector3Subtract(from, Vector3Scale(way, along / far)));
  const float beside =
      Clamp((off - kLine) / (kStrandReach * knot.size), 0.0f, 1.0f);
  // Grows back past the player and behind the camera.
  const float between = yields * Clamp(along, 0.0f, 1.0f) *
                        Clamp((far - along) / 1.5f, 0.0f, 1.0f);
  return std::min(near, Lerp(1.0f, beside, between));
}

int Knots::Draw(const Camera3D& camera, const Atmosphere& atmosphere,
                bool follows,
                const std::function<bool(const BoundingBox&)>& in_view) const {
  return Draw(knots_, camera, atmosphere, follows, in_view);
}

int Knots::Draw(std::span<const Knot> knots, const Camera3D& camera,
                const Atmosphere& atmosphere, bool follows,
                const std::function<bool(const BoundingBox&)>& in_view) const {
  int draws = 0;
  for (const Knot& knot : knots) {
    const float reach = kReach * knot.size;
    const Vector3 room{reach, reach, reach};
    if (!in_view({Vector3Subtract(knot.at, room), Vector3Add(knot.at, room)})) {
      continue;
    }
    const float gulp = GulpOf(knot);
    const float left = Fits(knot, camera, follows ? 1.0f - gulp : 0.0f);
    if (left <= 0.0f) {
      continue;
    }
    if (draws++ == 0) {
      rlDrawRenderBatchActive();
      rlDisableBackfaceCulling();
      Set(shader_, "eye", &camera.position, SHADER_UNIFORM_VEC3);
      Set(shader_, "fogColor", atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
      Set(shader_, "fogNear", &atmosphere.fog_near, SHADER_UNIFORM_FLOAT);
      Set(shader_, "fogFar", &atmosphere.fog_far, SHADER_UNIFORM_FLOAT);
    }
    const float size = left * knot.size;
    const Matrix turn =
        MatrixMultiply(MatrixScale(size, size, size), MatrixRotateY(knot.yaw));
    const Matrix back =
        MatrixMultiply(MatrixRotateY(-knot.yaw),
                       MatrixScale(1.0f / size, 1.0f / size, 1.0f / size));
    const auto within = [&](Vector3 point) {
      return Vector3Transform(Vector3Subtract(point, knot.at), back);
    };
    const Vector3 eye = within(camera.position);
    const Vector3 toward = Vector3Normalize(within(knot.from));
    // The bolts still end at the crystals.
    const Vector3 struck = Vector3Scale(knot.struck, 1.0f / left);
    Set(shader_, "eyeAt", &eye, SHADER_UNIFORM_VEC3);
    Set(shader_, "toward", &toward, SHADER_UNIFORM_VEC3);
    Set(shader_, "struck", &struck, SHADER_UNIFORM_VEC3);
    for (const auto& [name, color] :
         {std::pair{"tint", knot.color}, std::pair{"shade", knot.shade},
          std::pair{"spark", knot.sparks}}) {
      const Vector4 tone = ColorNormalize(color);
      Set(shader_, name, &tone, SHADER_UNIFORM_VEC3);
    }
    Set(shader_, "phase", &knot.shown, SHADER_UNIFORM_FLOAT);
    Set(shader_, "anger", &knot.anger, SHADER_UNIFORM_FLOAT);
    Set(shader_, "hot", &knot.hot, SHADER_UNIFORM_FLOAT);
    Set(shader_, "gulp", &gulp, SHADER_UNIFORM_FLOAT);
    DrawMesh(
        mesh_, material_,
        MatrixMultiply(turn, MatrixTranslate(knot.at.x, knot.at.y, knot.at.z)));
  }
  if (draws > 0) {
    rlEnableBackfaceCulling();
  }
  return draws;
}

std::vector<PointLight> Knots::Lights(float lamplight) const {
  std::vector<PointLight> lights;
  lights.reserve(knots_.size());
  for (const Knot& knot : knots_) {
    lights.push_back(LightOf(knot, lamplight));
  }
  return lights;
}

PointLight Knots::LightOf(const Knot& knot, float lamplight) {
  constexpr float kShine = 0.7f;
  constexpr float kNight = 0.3f;
  constexpr float kFar = 9.0f;
  // Of white in the light, which lets stone, skin and cloth keep their colors.
  constexpr float kWhite = 0.3f;
  const Vector4 color = ColorNormalize(knot.color);
  const auto lit = [](float channel) {
    return std::lerp(channel * channel, 1.0f, kWhite);
  };
  const float shine = (kShine + kNight * lamplight) *
                      (0.8f + 0.5f * knot.anger) *
                      (1.0f + 0.16f * std::sin(5.3f * knot.phase) *
                                  std::sin(2.1f * knot.phase + 1.0f));
  return {.at = knot.at,
          .color = {shine * lit(color.x), shine * lit(color.y),
                    shine * lit(color.z)},
          .reach = kFar * std::min(knot.size + 0.2f, 1.0f)};
}

const Knot* PickKnot(const std::vector<Knot>& knots, const Ray& ray,
                     Vector3 you) {
  const Knot* picked = nullptr;
  float nearest = std::numeric_limits<float>::max();
  const float before =
      std::hypot(you.x - ray.position.x, you.z - ray.position.z) - kBetween;
  for (const Knot& knot : knots) {
    if (std::hypot(knot.at.x - you.x, knot.at.z - you.z) > Knots::kPicked ||
        std::hypot(knot.at.x - ray.position.x, knot.at.z - ray.position.z) <
            before) {
      continue;
    }
    const RayCollision hit =
        GetRayCollisionSphere(ray, knot.at, Knots::kRadius);
    if (hit.hit && hit.distance > 0.0f && hit.distance < nearest) {
      nearest = hit.distance;
      picked = &knot;
    }
  }
  return picked;
}

}  // namespace nanommo
