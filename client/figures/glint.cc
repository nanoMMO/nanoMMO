#include "client/figures/glint.h"

#include <cmath>
#include <vector>

#include <raymath.h>

#include "client/render/triangles.h"

namespace nanommo {

namespace {

// Marks a surface that shines by day and night in world.frag.
constexpr unsigned char kStarAlpha = 249;
/// Meters toward the camera, which keeps it out of the surface.
constexpr float kOff = 0.05f;

Mesh Star() {
  constexpr float kWaist = 0.13f;
  constexpr Color kWhite{255, 250, 235, kStarAlpha};
  std::vector<Face> faces;
  for (int i = 0; i < 4; ++i) {
    const auto spoke = [&](float eighths, float out) {
      const float turn = 2.0f * PI * (static_cast<float>(i) + eighths) / 4.0f;
      return Vector3{out * std::sin(turn), out * std::cos(turn), 0.0f};
    };
    AddFacing(faces, {0.0f, 0.0f, 0.0f}, spoke(-0.5f, kWaist),
              spoke(0.0f, i % 2 == 0 ? 1.0f : 0.62f), {0.0f, 0.0f, -1.0f},
              kWhite);
    AddFacing(faces, {0.0f, 0.0f, 0.0f}, spoke(0.0f, i % 2 == 0 ? 1.0f : 0.62f),
              spoke(0.5f, kWaist), {0.0f, 0.0f, -1.0f}, kWhite);
  }
  return UploadFaces(faces);
}

}  // namespace

Glint::Glint() : star_(Star()) {}

Glint::~Glint() { UnloadMesh(star_); }

void Glint::Draw(HeldPass& pass, Vector3 at, const Camera3D& camera,
                 float share, float size) const {
  const Vector3 to = Vector3Normalize(Vector3Subtract(camera.position, at));
  const Vector3 right =
      Vector3Normalize(Vector3CrossProduct({0.0f, 1.0f, 0.0f}, to));
  const Vector3 up = Vector3CrossProduct(to, right);
  const float wide = size * std::sin(PI * share);
  const Vector3 over = Vector3Add(at, Vector3Scale(to, kOff));
  pass.Place({right.x * wide, up.x * wide, to.x * wide, over.x, right.y * wide,
              up.y * wide, to.y * wide, over.y, right.z * wide, up.z * wide,
              to.z * wide, over.z, 0.0f, 0.0f, 0.0f, 1.0f});
  pass.Draw(star_);
}

}  // namespace nanommo
