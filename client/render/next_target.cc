#include "client/render/next_target.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

#include <raymath.h>

#include "client/render/picking.h"

namespace nanommo {

bool OnScreen(const Camera3D& camera, float aspect, Vector3 at) {
  const Vector3 ahead =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  const Vector3 right = Vector3Normalize(Vector3CrossProduct(ahead, camera.up));
  const Vector3 up = Vector3CrossProduct(right, ahead);
  const Vector3 to = Vector3Subtract(at, camera.position);
  const float depth = Vector3DotProduct(to, ahead);
  const float half =
      depth * std::tan(camera.fovy * std::numbers::pi_v<float> / 360.0f);
  return depth > 0.0f && std::abs(Vector3DotProduct(to, up)) <= half &&
         std::abs(Vector3DotProduct(to, right)) <= half * aspect;
}

const Figure* NextTarget::Pick(std::span<const Figure> figures,
                               const View& view, double now) {
  // Of a figure, over the feet.
  constexpr float kMiddle = 1.0f;
  if (now - pressed_at_ > kForgets) {
    picked_.clear();
  }
  pressed_at_ = now;
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (you == figures.end()) {
    return nullptr;
  }
  const auto nearest = [&]() -> const Figure* {
    const Figure* found = nullptr;
    float reach = kFar;
    for (const Figure& figure : figures) {
      const float away = Vector3Distance(figure.position, you->position);
      const Vector3 middle = Vector3Add(figure.position, {0.0f, kMiddle, 0.0f});
      if (away <= reach && Attackable(figure, view.hostility) &&
          !std::ranges::contains(picked_, Who{figure.monster, figure.id}) &&
          OnScreen(view.camera, view.aspect, middle)) {
        found = &figure;
        reach = away;
      }
    }
    return found;
  };
  const Figure* next = nearest();
  if (next == nullptr && !picked_.empty()) {
    picked_.clear();
    next = nearest();
  }
  if (next != nullptr) {
    picked_.emplace_back(next->monster, next->id);
  }
  return next;
}

}  // namespace nanommo
