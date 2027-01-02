#include "client/platform/touch.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include <raymath.h>

#include "client/ui/looks/fight.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// Fractions of kStickReach.
constexpr float kDeadZone = 0.12f;
constexpr float kRun = 0.75f;

// Points. Touch targets need at least 44.
constexpr float kEdge = 16.0f;
constexpr float kAttackRadius = 36.0f;
constexpr float kSkillRadius = 26.0f;
constexpr float kInnerArc = kAttackRadius + kSkillRadius + 8.0f;
constexpr float kOuterArc = kInnerArc + 2.0f * kSkillRadius + 6.0f;
constexpr float kDrinkArc = kOuterArc + 2.0f * kSkillRadius + 6.0f;
// Degrees around the attack button, counterclockwise from up.
// The first of the inner arc is the dash button and its last the jump button.
// The last of the outer one is the page.
constexpr std::array<float, 3> kInner = {92.2f, 45.0f, -2.2f};
constexpr std::array<float, 5> kOuter = {99.0f, 72.0f, 45.0f, 18.0f, -9.0f};

// Font Awesome.
constexpr uint32_t kArrowUp = 0xf062;
constexpr uint32_t kArrowDown = 0xf063;
constexpr uint32_t kWind = 0xf72e;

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

bool Tapped(const Finger& finger, float still) {
  return finger.owner == Owner::kWorld && finger.held <= kTapSeconds &&
         finger.strayed < still;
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
  const float still = kStill * zones.pixels_per_point;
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
    if (finger.owner == Owner::kWindow && finger.strayed < still &&
        finger.held >= kLongPress && known->held < kLongPress) {
      long_press = finger.at;
    }
    down.push_back(finger);
  }
  long_press_ = long_press;
  tap_.reset();
  lifted_.reset();
  for (const Finger& finger : down_) {
    if (std::ranges::find(down, finger.id, &Finger::id) != down.end()) {
      continue;
    }
    lifted_ = finger.at;
    if (Tapped(finger, still)) {
      tap_ = finger.landed;
    }
  }
  down_ = std::move(down);
  if (const Finger* thumb = Owned(Owner::kStick)) {
    last_stick_ = thumb->landed;
  }

  std::vector<const Finger*> world;
  for (const Finger& finger : down_) {
    if (finger.owner == Owner::kWorld) {
      world.push_back(&finger);
    }
  }
  drag_ = {0.0f, 0.0f};
  pinch_ = 1.0f;
  if (world.size() == 1 && world[0]->strayed >= still) {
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

Vector2 StickKnob(Vector2 base, Vector2 thumb, float pixels_per_point) {
  return Vector2Add(base, Vector2ClampValue(Vector2Subtract(thumb, base), 0.0f,
                                            kStickReach * pixels_per_point));
}

Vector3 StickMovement(Vector2 base, Vector2 thumb, float pixels_per_point) {
  const Vector2 pushed = Vector2Subtract(thumb, base);
  if (Vector2Length(pushed) < kDeadZone * kStickReach * pixels_per_point) {
    return {0.0f, 0.0f, 0.0f};
  }
  // Screen y maps to world z in camera space.
  const Vector2 way = Vector2Normalize(pushed);
  return {way.x, 0.0f, way.y};
}

bool StickRunning(Vector2 base, Vector2 thumb, float pixels_per_point) {
  return Vector2Distance(base, thumb) > kRun * kStickReach * pixels_per_point;
}

std::vector<Circle> TouchControls::Buttons() const {
  std::vector<Circle> buttons = {attack, page, jump, dash, drink};
  buttons.insert(buttons.end(), skills.begin(), skills.end());
  return buttons;
}

TouchControls TouchControlsIn(Box screen, float pixels_per_point) {
  const auto on_screen = [pixels_per_point](float points) {
    return points * pixels_per_point;
  };
  TouchControls controls{.pixels_per_point = pixels_per_point};
  const float attack = on_screen(kAttackRadius);
  const float skill = on_screen(kSkillRadius);
  const Vector2 corner{screen.max.x - on_screen(kEdge) - attack,
                       screen.max.y - on_screen(kEdge) - attack};
  controls.attack = {.centre = corner, .radius = attack};
  for (const float degrees : kInner) {
    controls.skills.push_back(
        {.centre = OnArc(corner, on_screen(kInnerArc), degrees),
         .radius = skill});
  }
  controls.jump = controls.skills.back();
  controls.skills.pop_back();
  controls.dash = controls.skills.front();
  controls.skills.erase(controls.skills.begin());
  for (const float degrees : kOuter) {
    controls.skills.push_back(
        {.centre = OnArc(corner, on_screen(kOuterArc), degrees),
         .radius = skill});
  }
  controls.page = controls.skills.back();
  controls.skills.pop_back();
  controls.drink = {.centre = OnArc(corner, on_screen(kDrinkArc), 45.0f),
                    .radius = skill};
  const float width = screen.max.x - screen.min.x;
  const float height = screen.max.y - screen.min.y;
  controls.stick = {.min = {screen.min.x, screen.min.y + height * 0.25f},
                    .max = {screen.min.x + width * 0.4f, screen.max.y}};
  const float rest = on_screen(kEdge + kStickReach + 28.0f);
  controls.stick_rest = {.centre = {screen.min.x + rest, screen.max.y - rest},
                         .radius = on_screen(kStickReach)};
  return controls;
}

void DrawStick(const Fingers& fingers, const TouchControls& controls) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const Finger* thumb = fingers.Owned(Owner::kStick);
  const float reach = kStickReach * controls.pixels_per_point;
  looks::StickFace face{
      .rest = Im(thumb != nullptr ? thumb->landed
                                  : fingers.last_stick().value_or(
                                        controls.stick_rest.centre)),
      .reach = reach};
  if (thumb != nullptr) {
    face.knob =
        Im(StickKnob(thumb->landed, thumb->at, controls.pixels_per_point));
    face.running =
        StickRunning(thumb->landed, thumb->at, controls.pixels_per_point);
  }
  looks::DrawStick(draw, face);
}

void DrawMoveDiscs(const Fingers& fingers, const TouchControls& controls,
                   float cooling) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  looks::DrawGlyphDisc(draw, Im(controls.jump.centre), controls.jump.radius,
                       kArrowUp, fingers.Held(kJumpButton));
  looks::DrawSkillDisc(draw, Im(controls.dash.centre), controls.dash.radius,
                       {.figure = {.icon = kWind}, .cooling = cooling},
                       fingers.Held(kDashButton));
}

void DrawSwimDiscs(const Fingers& fingers, const TouchControls& controls) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  looks::DrawGlyphDisc(draw, Im(controls.jump.centre), controls.jump.radius,
                       kArrowUp, fingers.Held(kRiseButton));
  looks::DrawGlyphDisc(draw, Im(controls.dash.centre), controls.dash.radius,
                       kArrowDown, fingers.Held(kDiveButton));
}

}  // namespace nanommo
