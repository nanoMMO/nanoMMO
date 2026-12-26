#include "client/ui/layout.h"

#include <algorithm>

#include <imgui.h>
#include <raylib.h>
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/translations.h"
#include "client/platform/touch.h"
#include "client/ui/gilded.h"
#include "client/ui/looks/fight.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// Points at scale 1, like all sizes below.
constexpr float kMargin = 44.0f;
constexpr float kMarginOnTouch = 18.0f;
constexpr float kGap = 10.0f;
// Window padding in theme.cc.
constexpr float kPad = 24.0f;
// Above the bottom of the screen, beside and above the hotbar.
constexpr float kFoot = 44.0f;
constexpr float kOver = 192.0f;

// Size in chat_window.cc, including the unread count.
constexpr Vector2 kChat{440.0f, 240.0f};
constexpr Vector2 kChatOnTouch{400.0f, 190.0f};
constexpr Vector2 kChatButton{64.0f, 56.0f};
constexpr float kChatBeside = 300.0f;
// From menu.cc.
constexpr float kRoundButton = 46.0f;
constexpr float kRoundGap = 10.0f;
constexpr float kRim = 4.0f;
// From events_window.cc.
constexpr Vector2 kEvents{360.0f, 200.0f};
constexpr float kEventsOver = 120.0f;
// From compass.cc and player_frame.cc.
constexpr Vector2 kCompass{460.0f, 26.0f};
constexpr float kCompassTop = 10.0f;
constexpr float kCompassOnTouch = 14.0f;
constexpr float kTargetTop = 68.0f;
constexpr float kTargetAlone = 26.0f;
// From battle_board.cc, 162 per faction.
constexpr Vector2 kBoard{486.0f, 76.0f};
constexpr float kBoardTop = 22.0f;
// Up to the lower edge of a boss's health, whose numbers have no background to
// miss on a phone.
constexpr float kBossOnTouch = 46.0f;
// From map.cc.
constexpr float kMinimapRadius = 110.0f;
constexpr float kMinimapOnTouch = 56.0f;
// From hotbar.cc. The feet of the slots are level with those of the panels.
constexpr float kHotbarFoot = 14.0f;
constexpr float kHotbarHalf = 358.0f;
// Height kept free for announcements.cc, and its limit as a fraction of the
// screen height. The touch layout has shorter and narrower limits.
constexpr float kSaid = 336.0f;
constexpr float kSaidMost = 0.42f;
constexpr float kSaidOnTouch = 158.0f;
constexpr float kSaidMostOnTouch = 0.34f;
constexpr float kSaidWideOnTouch = 0.3f;

Box At(Vector2 min, Vector2 size) {
  return {.min = min, .max = {min.x + size.x, min.y + size.y}};
}

Vector2 ButtonRow() {
  return {2.0f * kRoundButton + kRoundGap + 2.0f * kRim,
          kRoundButton + 2.0f * kRim};
}

void PlaceOnDesk(Vector2 display, float scale, bool board, bool mapped,
                 Layout& layout) {
  const auto ui = [scale](float points) { return points * scale; };
  const float middle = display.x / 2.0f;
  const float margin = ui(kMargin);
  const float beside = middle - ui(kHotbarHalf + kGap) - margin;
  const bool raised = beside < ui(kChatBeside);
  const float foot = display.y - ui(raised ? kOver : kFoot);
  // Above the hotbar the party list is in the way on the left.
  const float chat =
      raised ? margin + ui(looks::kMemberWide + kPad + kGap) : margin;
  const float most = raised ? middle - chat : beside;
  layout.party = {margin,
                  std::min(ui(kSaid), display.y * kSaidMost) + ui(kGap)};
  layout.player_frame = {{margin, layout.party.y}, {margin, layout.party.y}};
  layout.minimap_radius = kMinimapRadius;
  const float map = ui(2.0f * kMinimapRadius);
  // At twice the text size there's little height left below the boss.
  const float under = ui(kTargetTop + 2.0f * (looks::kTargetRow + kGap));
  const float pad = ui(kPad);
  // Of the minimap and the events.
  const float right = display.x - margin + pad;
  layout.minimap = At({right - map, margin * 0.75f}, {map, map});
  layout.chat = {{chat - pad, std::max(foot - ui(kChat.y), under)},
                 {chat + std::min(ui(kChat.x), most), foot + pad * 0.6f}};
  layout.chat_button = {{chat - ui(kRim), foot - ui(kChatButton.y)},
                        {chat + ui(kChatButton.x), foot}};
  const float events = raised ? ui(kEvents.x) : std::min(ui(kEvents.x), beside);
  layout.events = {{display.x - margin - events,
                    foot - ui(raised ? kEventsOver : kEvents.y)},
                   {right, foot + pad * 0.6f}};
  const auto centred = [&](Vector2 size, float top) {
    const float half = std::min(ui(size.x), display.x * 0.38f) / 2.0f;
    return Box{{middle - half, ui(top)}, {middle + half, ui(top + size.y)}};
  };
  // The minimap shows the marks of the compass.
  layout.compass_shown = !mapped;
  layout.compass = centred(kCompass, kCompassTop);
  layout.target_frame = centred({looks::kTargetSize.x, looks::kTargetSize.y},
                                mapped ? kTargetAlone : kTargetTop);
  layout.boss_bar =
      centred({looks::kTargetSize.x, looks::kTargetRow},
              (mapped ? kTargetAlone : kTargetTop) + looks::kTargetRow);
  const float room = layout.target_frame.min.x - margin - ui(kGap);
  layout.board =
      At({margin, ui(kBoardTop)}, {std::min(ui(kBoard.x), room), ui(kBoard.y)});
  if (board) {
    layout.announcements.y = layout.board.max.y;
  }
  layout.hotbar = {middle, display.y - ui(kHotbarFoot)};
}

}  // namespace

Layout LayOut(Vector2 display, SafeArea safe, bool touch, float scale,
              bool board, bool mapped, float pixels_per_point) {
  const auto ui = [scale](float points) { return points * scale; };
  const auto sized = [scale](Vector2 points) {
    return Vector2{points.x * scale, points.y * scale};
  };
  Layout layout;
  layout.touch = touch;
  layout.portrait = touch && display.y > display.x;
  const Box screen{.min = {safe.left, safe.top},
                   .max = {display.x - safe.right, display.y - safe.bottom}};
  layout.controls = TouchControlsIn(screen, pixels_per_point);
  layout.announcements = screen.min;
  if (!touch) {
    PlaceOnDesk(display, scale, board, mapped, layout);
    return layout;
  }

  const float gap = ui(kGap);
  const float margin = ui(kMarginOnTouch);
  layout.minimap_radius = kMinimapOnTouch;
  const float map = ui(2.0f * kMinimapOnTouch);
  layout.minimap =
      At({screen.max.x - margin - map, screen.min.y + margin}, {map, map});
  float right = mapped ? layout.minimap.min.x - gap : screen.max.x - margin;
  layout.buttons = At({right - ui(ButtonRow().x), screen.min.y + margin},
                      sized(ButtonRow()));
  right = layout.buttons.min.x - gap;
  layout.chat_button =
      At({right - ui(kChatButton.x + kRim), layout.buttons.min.y},
         sized(kChatButton));
  right = layout.chat_button.min.x - gap;
  const float left =
      screen.min.x + (screen.max.x - screen.min.x) * kSaidWideOnTouch;
  const float under = screen.min.y +
                      std::min(ui(kSaidOnTouch), (screen.max.y - screen.min.y) *
                                                     kSaidMostOnTouch) +
                      gap;
  layout.party = {screen.min.x + margin, under};
  layout.chat = At(layout.party,
                   {ui(kChatOnTouch.x),
                    std::min(ui(kChatOnTouch.y),
                             layout.controls.stick_rest.centre.y -
                                 layout.controls.stick_rest.radius - under)});
  layout.quests = {layout.party.x, under + ui(looks::kHood.y + 2.0f * kGap)};
  const float from = layout.controls.stick.max.x + gap;
  float to = screen.max.x;
  for (const Circle& disc : layout.controls.Buttons()) {
    to = std::min(to, disc.centre.x - disc.radius - gap);
  }
  const float health = std::min(ui(looks::kHealthOnTouch.x), to - from);
  layout.player_frame =
      At({(from + to - health) / 2.0f,
          screen.max.y - margin - ui(looks::kHealthOnTouch.y)},
         {health, ui(looks::kHealthOnTouch.y)});

  const float middle = (left + right) / 2.0f;
  const float room = right - left;
  float top = screen.min.y + ui(kCompassOnTouch);
  layout.compass_shown = !mapped && !board;
  if (board) {
    const float across = std::min(ui(kBoard.x), room);
    layout.board = At({middle - across / 2.0f, top}, {across, ui(kBoard.y)});
    top = layout.board.max.y + gap;
  } else if (layout.compass_shown) {
    const float compass = std::min(ui(kCompass.x), room);
    layout.compass =
        At({middle - compass / 2.0f, top}, {compass, ui(kCompass.y)});
    top = layout.compass.max.y + gap;
  }
  const float target = std::min(ui(looks::kTargetOnTouch.x), room);
  layout.target_frame =
      At({middle - target / 2.0f, top}, {target, ui(looks::kTargetOnTouch.y)});
  // Below a board the bar may reach the skill buttons, so keep it left of them.
  const float bar_top = layout.target_frame.max.y + gap;
  float bar_right = right;
  for (const Circle& disc : layout.controls.Buttons()) {
    if (disc.centre.y - disc.radius < bar_top + ui(kBossOnTouch)) {
      bar_right = std::min(bar_right, disc.centre.x - disc.radius - gap);
    }
  }
  const float bar = std::min(target, bar_right - left);
  const float bar_left = std::min(middle - bar / 2.0f, bar_right - bar);
  layout.boss_bar = At({bar_left, bar_top}, {bar, ui(kBossOnTouch)});
  return layout;
}

void DrawSideways(float time) {
  ImDrawList* draw = ImGui::GetForegroundDrawList();
  const ImVec2 size = ImGui::GetIO().DisplaySize;
  gilded::DrawBackdrop(draw, size, time);
  ImFont* text = GetFonts().text;
  const float icon = Ui(64.0f);
  const ImVec2 extent =
      text->CalcTextSizeA(icon, size.x, 0.0f, ICON_FA_MOBILE_SCREEN_BUTTON);
  gilded::DrawShadowedText(
      draw, text, icon, {(size.x - extent.x) / 2.0f, size.y * 0.3f - extent.y},
      colors::kGold, ICON_FA_MOBILE_SCREEN_BUTTON);
  gilded::DrawTitle(draw, {size.x / 2.0f, size.y * 0.36f}, Ui(30.0f),
                    Tr("Turn the phone"));
  const char* line = Tr("nanoMMO is played with the phone on its side.");
  const float wrap = size.x * 0.8f;
  const float points = Ui(20.0f);
  const ImVec2 words = text->CalcTextSizeA(points, size.x, wrap, line);
  draw->AddText(text, points, {(size.x - words.x) / 2.0f, size.y * 0.48f},
                colors::kPaper, line, nullptr, wrap);
}

}  // namespace nanommo
