#include "client/touch.h"

#include <imgui.h>
#include <raylib.h>
#include <raymath.h>

#include <algorithm>
#include <cmath>
#include <span>
#include <utility>
#include <vector>

#include "client/theme.h"

namespace nanommo {

namespace {

// Shares of the stick's reach.
constexpr float kDeadZone = 0.12f;
constexpr float kRun = 0.75f;

Owner OwnerAt(Vector2 point, const Zones& zones) {
  if (std::ranges::any_of(
          zones.windows, [&](const Box& box) { return box.Contains(point); })) {
    return Owner::kWindow;
  }
  if (zones.stick.Contains(point)) {
    return Owner::kStick;
  }
  return Owner::kWorld;
}

ImVec2 Im(Vector2 point) { return {point.x, point.y}; }

bool Tapped(const Finger& finger) {
  return finger.owner == Owner::kWorld && finger.held <= kTapSeconds &&
         finger.strayed < kStill;
}

}  // namespace

bool Box::Contains(Vector2 point) const {
  return point.x >= min.x && point.x < max.x && point.y >= min.y &&
         point.y < max.y;
}

void Fingers::Update(std::span<const TouchPoint> points, const Zones& zones,
                     float seconds) {
  std::vector<Finger> down;
  for (const TouchPoint& point : points) {
    const auto known = std::ranges::find(down_, point.id, &Finger::id);
    if (known == down_.end()) {
      down.push_back({.id = point.id,
                      .owner = OwnerAt(point.at, zones),
                      .landed = point.at,
                      .at = point.at,
                      .was = point.at});
      continue;
    }
    Finger finger = *known;
    finger.was = finger.at;
    finger.at = point.at;
    finger.held += seconds;
    finger.strayed =
        std::max(finger.strayed, Vector2Distance(finger.landed, point.at));
    down.push_back(finger);
  }
  // Those that lifted, of which a quick one, nearly where it landed, taps.
  tap_.reset();
  for (const Finger& finger : down_) {
    if (std::ranges::find(down, finger.id, &Finger::id) == down.end() &&
        Tapped(finger)) {
      tap_ = finger.landed;
    }
  }
  down_ = std::move(down);

  // The world's fingers turn the camera, one by dragging, and zoom it, two by
  // pinching.
  std::vector<const Finger*> world;
  for (const Finger& finger : down_) {
    if (finger.owner == Owner::kWorld) {
      world.push_back(&finger);
    }
  }
  drag_ = {0.0f, 0.0f};
  pinch_ = 1.0f;
  if (world.size() == 1 && world[0]->strayed >= kStill) {
    drag_ = Vector2Subtract(world[0]->at, world[0]->was);
  }
  if (world.size() == 2) {
    const float was = Vector2Distance(world[0]->was, world[1]->was);
    const float now = Vector2Distance(world[0]->at, world[1]->at);
    if (was > 0.0f && now > 0.0f) {
      pinch_ = now / was;
    }
  }
}

const Finger* Fingers::Owned(Owner owner) const {
  const auto found = std::ranges::find(down_, owner, &Finger::owner);
  return found != down_.end() ? &*found : nullptr;
}

Vector2 StickKnob(Vector2 base, Vector2 thumb) {
  return Vector2Add(
      base, Vector2ClampValue(Vector2Subtract(thumb, base), 0.0f, kStickReach));
}

Vector3 StickMovement(Vector2 base, Vector2 thumb) {
  const Vector2 pushed = Vector2Subtract(thumb, base);
  if (Vector2Length(pushed) < kDeadZone * kStickReach) {
    return {0.0f, 0.0f, 0.0f};
  }
  // Down the screen is towards the camera.
  const Vector2 way = Vector2Normalize(pushed);
  return {way.x, 0.0f, way.y};
}

bool StickRunning(Vector2 base, Vector2 thumb) {
  return Vector2Distance(base, thumb) > kRun * kStickReach;
}

Box StickZone(Vector2 display) {
  return {.min = {0.0f, display.y * 0.25f},
          .max = {display.x * 0.4f, display.y}};
}

void DrawStick(const Fingers& fingers) {
  const Finger* thumb = fingers.Owned(Owner::kStick);
  if (thumb == nullptr) {
    return;
  }
  // Under the windows, as the compass is.
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const ImVec2 base = Im(thumb->landed);
  draw->AddCircleFilled(base, kStickReach, Faded(colors::kNight, 0.35f));
  draw->AddCircle(base, kStickReach, Faded(colors::kBrass, 0.8f), 0, 2.0f);
  draw->AddCircle(base, kDeadZone * kStickReach, Faded(colors::kBrass, 0.5f), 0,
                  1.5f);
  const ImVec2 knob = Im(StickKnob(thumb->landed, thumb->at));
  const float radius = kStickReach * 0.45f;
  const bool running = StickRunning(thumb->landed, thumb->at);
  draw->AddCircleFilled(
      knob, radius, Faded(running ? colors::kCrimson : colors::kWine, 0.9f));
  draw->AddCircle(knob, radius, colors::kGold, 0, 2.0f);
}

}  // namespace nanommo
