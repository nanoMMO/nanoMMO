#include "client/platform/touch.h"

#include <imgui.h>
#include <raylib.h>
#include <raymath.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "client/platform/device.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// Shares of the stick's reach.
constexpr float kDeadZone = 0.12f;
constexpr float kRun = 0.75f;

// The touch controls, in points. A disc 52 across is past the 44 a finger
// needs, and the arcs leave room between their discs.
constexpr float kEdge = 16.0f;
constexpr float kAttackRadius = 36.0f;
constexpr float kSkillRadius = 26.0f;
constexpr float kInnerArc = kAttackRadius + kSkillRadius + 8.0f;
constexpr float kOuterArc = kInnerArc + 2.0f * kSkillRadius + 6.0f;
// Where each disc is on its arc, in degrees from straight up towards the
// left, round the attack button. The arcs go a little past up and left, as
// far as they can without leaving the screen.
constexpr std::array<float, 3> kInner = {92.2f, 45.0f, -2.2f};
constexpr std::array<float, 5> kOuter = {99.0f, 72.0f, 45.0f, 18.0f, -9.0f};

// A length in points, in what the screen is measured in, which on Android is
// its pixels.
float OnScreen(float points) { return points * PixelsPerPoint(); }

void Own(Finger& finger, const Zones& zones) {
  if (std::ranges::any_of(zones.windows, [&](const Box& box) {
        return box.Contains(finger.landed);
      })) {
    finger.owner = Owner::kWindow;
    return;
  }
  for (std::size_t i = 0; i < zones.buttons.size(); ++i) {
    if (zones.buttons[i].Contains(finger.landed)) {
      finger.owner = Owner::kButton;
      finger.button = static_cast<int>(i);
      return;
    }
  }
  finger.owner =
      zones.stick.Contains(finger.landed) ? Owner::kStick : Owner::kWorld;
}

Vector2 OnArc(Vector2 centre, float radius, float degrees) {
  const float angle = degrees * DEG2RAD;
  return {centre.x - radius * std::sin(angle),
          centre.y - radius * std::cos(angle)};
}

ImVec2 Im(Vector2 point) { return {point.x, point.y}; }

bool Tapped(const Finger& finger) {
  return finger.owner == Owner::kWorld && finger.held <= kTapSeconds &&
         finger.strayed < OnScreen(kStill);
}

}  // namespace

bool Box::Contains(Vector2 point) const {
  return point.x >= min.x && point.x < max.x && point.y >= min.y &&
         point.y < max.y;
}

bool Circle::Contains(Vector2 point) const {
  return Vector2Distance(centre, point) < radius;
}

void Fingers::Update(std::span<const TouchPoint> points, const Zones& zones,
                     float seconds) {
  std::vector<Finger> down;
  std::optional<Vector2> long_press;
  for (const TouchPoint& point : points) {
    const auto known = std::ranges::find(down_, point.id, &Finger::id);
    if (known == down_.end()) {
      Finger finger{
          .id = point.id, .landed = point.at, .at = point.at, .was = point.at};
      Own(finger, zones);
      down.push_back(finger);
      continue;
    }
    Finger finger = *known;
    finger.landing = false;
    finger.was = finger.at;
    finger.at = point.at;
    finger.held += seconds;
    finger.strayed =
        std::max(finger.strayed, Vector2Distance(finger.landed, point.at));
    // Once, as it passes half a second, held still on a window.
    if (finger.owner == Owner::kWindow && finger.strayed < OnScreen(kStill) &&
        finger.held >= kLongPress && known->held < kLongPress) {
      long_press = finger.at;
    }
    down.push_back(finger);
  }
  long_press_ = long_press;
  // Those that lifted, of which a quick one, nearly where it landed, taps.
  tap_.reset();
  lifted_.reset();
  for (const Finger& finger : down_) {
    if (std::ranges::find(down, finger.id, &Finger::id) != down.end()) {
      continue;
    }
    lifted_ = finger.at;
    if (Tapped(finger)) {
      tap_ = finger.landed;
    }
  }
  down_ = std::move(down);
  if (const Finger* thumb = Owned(Owner::kStick)) {
    last_stick_ = thumb->landed;
  }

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
  if (world.size() == 1 && world[0]->strayed >= OnScreen(kStill)) {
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

bool Fingers::Pressed(int button) const {
  return std::ranges::any_of(down_, [button](const Finger& finger) {
    return finger.button == button && finger.landing;
  });
}

bool Fingers::Held(int button) const {
  return std::ranges::any_of(down_, [button](const Finger& finger) {
    return finger.button == button;
  });
}

Vector2 StickKnob(Vector2 base, Vector2 thumb) {
  return Vector2Add(base, Vector2ClampValue(Vector2Subtract(thumb, base), 0.0f,
                                            OnScreen(kStickReach)));
}

Vector3 StickMovement(Vector2 base, Vector2 thumb) {
  const Vector2 pushed = Vector2Subtract(thumb, base);
  if (Vector2Length(pushed) < kDeadZone * OnScreen(kStickReach)) {
    return {0.0f, 0.0f, 0.0f};
  }
  // Down the screen is towards the camera.
  const Vector2 way = Vector2Normalize(pushed);
  return {way.x, 0.0f, way.y};
}

bool StickRunning(Vector2 base, Vector2 thumb) {
  return Vector2Distance(base, thumb) > kRun * OnScreen(kStickReach);
}

std::vector<Circle> TouchControls::Buttons() const {
  std::vector<Circle> buttons = {attack, page};
  buttons.insert(buttons.end(), skills.begin(), skills.end());
  return buttons;
}

TouchControls TouchControlsIn(Box screen) {
  TouchControls controls;
  const float attack = OnScreen(kAttackRadius);
  const float skill = OnScreen(kSkillRadius);
  const Vector2 corner{screen.max.x - OnScreen(kEdge) - attack,
                       screen.max.y - OnScreen(kEdge) - attack};
  controls.attack = {.centre = corner, .radius = attack};
  // The inner arc first, nearest the thumb, from the bottom up, then the
  // outer, whose last place is the page's.
  for (const float degrees : kInner) {
    controls.skills.push_back(
        {.centre = OnArc(corner, OnScreen(kInnerArc), degrees),
         .radius = skill});
  }
  for (const float degrees : kOuter) {
    controls.skills.push_back(
        {.centre = OnArc(corner, OnScreen(kOuterArc), degrees),
         .radius = skill});
  }
  controls.page = controls.skills.back();
  controls.skills.pop_back();
  const float width = screen.max.x - screen.min.x;
  const float height = screen.max.y - screen.min.y;
  controls.stick = {.min = {screen.min.x, screen.min.y + height * 0.25f},
                    .max = {screen.min.x + width * 0.4f, screen.max.y}};
  const float rest = OnScreen(kEdge + kStickReach + 28.0f);
  controls.stick_rest = {.centre = {screen.min.x + rest, screen.max.y - rest},
                         .radius = OnScreen(kStickReach)};
  return controls;
}

void DrawStick(const Fingers& fingers, const TouchControls& controls) {
  // Under the windows, as the compass is.
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const Finger* thumb = fingers.Owned(Owner::kStick);
  const float reach = OnScreen(kStickReach);
  const float line = OnScreen(2.0f);
  if (thumb == nullptr) {
    const ImVec2 rest =
        Im(fingers.last_stick().value_or(controls.stick_rest.centre));
    draw->AddCircle(rest, reach, Faded(colors::kBrass, 0.35f), 0, line);
    return;
  }
  const ImVec2 base = Im(thumb->landed);
  draw->AddCircleFilled(base, reach, Faded(colors::kNight, 0.35f));
  draw->AddCircle(base, reach, Faded(colors::kBrass, 0.8f), 0, line);
  draw->AddCircle(base, kDeadZone * reach, Faded(colors::kBrass, 0.5f), 0,
                  OnScreen(1.5f));
  const ImVec2 knob = Im(StickKnob(thumb->landed, thumb->at));
  const float radius = reach * 0.45f;
  const bool running = StickRunning(thumb->landed, thumb->at);
  draw->AddCircleFilled(
      knob, radius, Faded(running ? colors::kCrimson : colors::kWine, 0.9f));
  draw->AddCircle(knob, radius, colors::kGold, 0, line);
}

}  // namespace nanommo
