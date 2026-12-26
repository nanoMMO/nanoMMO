#include "client/scenery/doors.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <utility>
#include <vector>

#include <raymath.h>
#include <rlgl.h>

#include "client/render/triangles.h"
#include "client/scenery/trees.h"

namespace nanommo {

namespace {

// In meters, half a body and the reach of its head over a door's foot.
constexpr float kBody = 0.3f;
constexpr float kStorey = 2.2f;

// Exponential rates a second.
constexpr float kOpens = 9.0f;
constexpr float kCloses = 4.0f;

// Radians at which a door that closes falls shut.
constexpr float kShut = 0.004f;

bool Beside(const HungDoor& door, const Passer& passer) {
  return std::abs(passer.at.y - door.foot.y) < kStorey;
}

}  // namespace

float Swung(const HungDoor& door, float angle, std::span<const Passer> passers,
            float seconds) {
  const Vector3 middle =
      Vector3Add(door.foot, Vector3Scale(door.across, 0.5f * door.wide));
  const bool wanted = std::ranges::any_of(passers, [&](const Passer& passer) {
    return passer.opens && Beside(door, passer) &&
           std::hypot(passer.at.x - middle.x, passer.at.z - middle.z) <
               Doors::kNear;
  });
  const float goal = wanted ? Doors::kOpen : 0.0f;
  const float rate = wanted ? kOpens : kCloses;
  float next = goal + (angle - goal) * std::exp(-rate * seconds);
  if (!wanted && next < kShut) {
    next = 0.0f;
  }
  for (const Passer& passer : passers) {
    const Vector3 from = Vector3Subtract(passer.at, door.foot);
    const float across = Vector3DotProduct(from, door.across);
    const float inward = Vector3DotProduct(from, door.inward);
    const float away = std::hypot(across, inward);
    if (!Beside(door, passer) || away > door.wide + kBody || away <= kBody) {
      continue;
    }
    const float middle_at = std::atan2(inward, across);
    const float half = std::asin(kBody / away);
    if (middle_at > angle) {
      next = std::min(next, std::max(middle_at - half, 0.0f));
    } else {
      next = std::max(next, std::min(middle_at + half, Doors::kWidest));
    }
  }
  return next;
}

Vector3 Turned(const HungDoor& door, Vector3 at, float angle) {
  const float up = (at.y - door.foot.y) / (door.head.y - door.foot.y);
  const Vector3 hinge = Vector3Lerp(door.foot, door.head, up);
  const Vector3 from = Vector3Subtract(at, hinge);
  const float across = Vector3DotProduct(from, door.across);
  const float inward = Vector3DotProduct(from, door.inward);
  const float cosine = std::cos(angle);
  const float sine = std::sin(angle);
  const float along = across * cosine - inward * sine;
  const float into = across * sine + inward * cosine;
  return {hinge.x + along * door.across.x + into * door.inward.x, at.y,
          hinge.z + along * door.across.z + into * door.inward.z};
}

Doors::Doors(std::vector<HungDoor> doors, const Lamplight& lamplight,
             Shader shader)
    : doors_(std::move(doors)), angles_(doors_.size(), 0.0f) {
  Triangles triangles;
  for (const HungDoor& door : doors_) {
    firsts_.push_back(triangles.size());
    AddFaces(triangles, door.faces, MatrixIdentity(), WHITE);
  }
  triangles_ = triangles.size();
  firsts_.push_back(triangles_);
  if (triangles_ == 0) {
    return;
  }
  lamplight.Paint(triangles, {.where = Lamplight::Where::kDoorway});
  model_ = LoadModelFromMesh(triangles.Upload());
  model_.materials[0].shader = shader;
  FreeCopies(&model_.meshes[0]);
}

Doors::~Doors() {
  if (triangles_ > 0) {
    UnloadModel(model_);
  }
}

void Doors::Update(std::span<const Passer> passers, float seconds) {
  for (std::size_t k = 0; k < doors_.size(); ++k) {
    const float angle = Swung(doors_[k], angles_[k], passers, seconds);
    if (std::abs(angle - angles_[k]) > 1e-4f ||
        (angle == 0.0f) != (angles_[k] == 0.0f)) {
      angles_[k] = angle;
      Turn(static_cast<int>(k));
    }
  }
}

void Doors::Turn(int door) {
  const HungDoor& own = doors_[door];
  std::vector<float> positions;
  std::vector<float> normals;
  std::vector<float> rounded;
  for (const Face& face : own.faces) {
    std::array<Vector3, 3> corners;
    std::ranges::transform(
        std::array{face.a, face.b, face.c}, corners.begin(),
        [&](Vector3 at) { return Turned(own, at, angles_[door]); });
    const Vector3 normal = FaceNormal(corners[0], corners[1], corners[2]);
    std::array<float, 2> packed{};
    PackRounded(normal, face.color, false, packed.data());
    for (const Vector3& corner : corners) {
      positions.insert(positions.end(), {corner.x, corner.y, corner.z});
      normals.insert(normals.end(), {normal.x, normal.y, normal.z});
      rounded.insert(rounded.end(), packed.begin(), packed.end());
    }
  }
  const Mesh& mesh = model_.meshes[0];
  const auto update = [&](int attribute, const std::vector<float>& values) {
    const std::size_t each = values.size() / (3 * own.faces.size());
    UpdateMeshBuffer(
        mesh, attribute, values.data(),
        static_cast<int>(values.size() * sizeof(float)),
        static_cast<int>(3 * each * firsts_[door] * sizeof(float)));
  };
  update(RL_DEFAULT_SHADER_ATTRIB_LOCATION_POSITION, positions);
  update(RL_DEFAULT_SHADER_ATTRIB_LOCATION_NORMAL, normals);
  update(RL_DEFAULT_SHADER_ATTRIB_LOCATION_TEXCOORD2, rounded);
}

void Doors::Draw() const {
  if (triangles_ > 0) {
    DrawMesh(model_.meshes[0], model_.materials[0], MatrixIdentity());
  }
}

}  // namespace nanommo
