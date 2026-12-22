#include "client/figures/combat_text.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raymath.h>
#include "absl/strings/substitute.h"

#include "client/figures/nameplates.h"
#include "client/i18n/translations.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr Color kHit = {255, 255, 255, 255};
constexpr Color kHurt = {235, 70, 60, 255};
constexpr Color kHeal = {90, 220, 90, 255};
constexpr Color kLevel = {255, 205, 60, 255};

constexpr float kTheirs = 0.7f;
constexpr float kLevelScale = 1.5f;

// In meters over the figure's nameplate.
constexpr float kStart = 0.4f;
constexpr float kRise = 1.2f;

// As a share of a monster's height.
constexpr float kBesideFrom = 0.45f;

// In points from the middle of a monster, yours to the right of it.
constexpr std::array<float, 2> kYourPlaces = {62.0f, 150.0f};
constexpr std::array<float, 3> kTheirPlaces = {-48.0f, -128.0f, -88.0f};

ImU32 InkOf(const Color& color, bool yours) {
  if (ColorIsEqual(color, kHurt)) {
    return looks::kRed;
  }
  if (ColorIsEqual(color, kHeal)) {
    return looks::kGreen;
  }
  return yours || ColorIsEqual(color, kLevel) ? looks::kOchre : looks::kBone;
}

// Your own are large, and all of them go at once, not little by little.
void DrawCut(ImDrawList* draw, const Popup& popup, Vector2 at, float share) {
  const bool yours = popup.scale >= 1.0f;
  const float tall =
      std::round(Ui(yours ? 44.0f : 27.0f) * std::max(popup.scale, 1.0f));
  const float shown = std::clamp((1.0f - share) * 8.0f, 0.0f, 1.0f);
  ImFont* font = GetFonts().number;
  const ImVec2 extent = looks::Extent(font, tall, popup.text);
  looks::WriteCut(draw, font, tall, {at.x - extent.x / 2.0f, at.y - extent.y},
                  Faded(InkOf(popup.color, yours), shown),
                  Faded(looks::kInk, shown), Ui(yours ? 5.0f : 3.2f),
                  popup.text);
}

}  // namespace

void CombatText::Add(const protocol::Event& event, uint32_t you) {
  Popup popup{.unit = event.player(),
              .scale = event.player() == you ? 1.0f : kTheirs};
  switch (event.kind()) {
    case protocol::EVENT_HIT:
      popup.text = std::to_string(event.amount());
      popup.unit = event.monster();
      popup.monster = true;
      popup.color = kHit;
      popup.turn = event.player() == you ? yours_++ : theirs_++;
      break;
    case protocol::EVENT_HURT:
      popup.text = "-" + std::to_string(event.amount());
      popup.color = kHurt;
      break;
    case protocol::EVENT_HEAL:
      popup.text = "+" + std::to_string(event.amount());
      popup.color = kHeal;
      break;
    case protocol::EVENT_LEVEL:
      popup.text = absl::Substitute(Tr("Level $0"), event.amount());
      popup.color = kLevel;
      popup.scale *= kLevelScale;
      break;
    default:
      return;
  }
  popups_.push_back(std::move(popup));
}

void CombatText::Update(float seconds) {
  for (Popup& popup : popups_) {
    popup.age += seconds;
  }
  std::erase_if(popups_, [](const Popup& popup) { return popup.age >= kLife; });
}

void DrawCombatText(const CombatText& text, const std::vector<Figure>& figures,
                    const Camera3D& camera) {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  const Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  for (const Popup& popup : text.popups()) {
    const auto figure =
        std::ranges::find_if(figures, [&popup](const Figure& figure) {
          return figure.id == popup.unit && figure.monster == popup.monster &&
                 !figure.npc;
        });
    if (figure == figures.end()) {
      continue;
    }
    const float share = popup.age / CombatText::kLife;
    // They rise beside a monster, clear of its frame at the top.
    const bool beside = figure->monster;
    const float start = Above(*figure) * (beside ? kBesideFrom : 1.0f) + kStart;
    const Vector3 over{figure->position.x,
                       figure->position.y + start + kRise * share,
                       figure->position.z};
    if (Vector3DotProduct(Vector3Subtract(over, camera.position), forward) <=
        0.0f) {
      continue;
    }
    Vector2 at = GetWorldToScreen(over, camera);
    if (beside) {
      at.x += Ui(popup.scale >= 1.0f
                     ? kYourPlaces[popup.turn % kYourPlaces.size()]
                     : kTheirPlaces[popup.turn % kTheirPlaces.size()]);
    }
    DrawCut(draw, popup, at, share);
  }
}

}  // namespace nanommo
