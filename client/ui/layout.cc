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

// In points, at a scale of one, as all the sizes here.
constexpr float kMargin = 44.0f;
constexpr float kMarginOnTouch = 18.0f;
constexpr float kGap = 10.0f;
// theme.cc's, inside a window.
constexpr float kPad = 24.0f;
// From the screen's foot to the chat and the events, and where they go over
// the hotbar.
constexpr float kFoot = 44.0f;
constexpr float kOver = 212.0f;

// chat_window.cc, with room for the count of new lines.
constexpr Vector2 kChat{440.0f, 240.0f};
constexpr Vector2 kChatOnTouch{400.0f, 190.0f};
constexpr Vector2 kChatButton{64.0f, 56.0f};
// The least that's worth a place beside the hotbar.
constexpr float kChatBeside = 300.0f;
// menu.cc
constexpr float kRoundButton = 46.0f;
constexpr float kRoundGap = 10.0f;
constexpr float kRim = 4.0f;
// events_window.cc
constexpr Vector2 kEvents{360.0f, 200.0f};
constexpr float kEventsOver = 120.0f;
// compass.cc and player_frame.cc
constexpr Vector2 kCompass{460.0f, 26.0f};
constexpr float kCompassTop = 10.0f;
constexpr float kCompassOnTouch = 14.0f;
constexpr float kTargetTop = 44.0f;
constexpr float kTargetAlone = 26.0f;
// 150 for each of three factions (battle_board.cc), and boss_bar.cc.
constexpr float kBoardTop = 152.0f;
constexpr Vector2 kBoard{450.0f, 114.0f};
constexpr Vector2 kBossBar{520.0f, 46.0f};
// map.cc
constexpr float kMinimapRadius = 110.0f;
constexpr float kMinimapOnTouch = 56.0f;
// hotbar.cc
constexpr float kHotbarFoot = 34.0f;
constexpr float kHotbarHalf = 374.0f;
// What announcements.cc writes over, from the top, and the most of the screen
// that's kept for it. On a phone that's down to its last words.
constexpr float kSaid = 336.0f;
constexpr float kSaidMost = 0.42f;
constexpr float kSaidOnTouch = 158.0f;
constexpr float kSaidMostOnTouch = 0.34f;
constexpr float kSaidWideOnTouch = 0.3f;

Box At(Vector2 min, Vector2 size) {
  return {.min = min, .max = {min.x + size.x, min.y + size.y}};
}

// Two buttons side by side.
Vector2 ButtonRow() {
  return {2.0f * kRoundButton + kRoundGap + 2.0f * kRim,
          kRoundButton + 2.0f * kRim};
}

// The top left stays free for the announcements.
void PlaceOnDesk(Vector2 display, float scale, bool mapped, Layout& layout) {
  const auto ui = [scale](float points) { return points * scale; };
  const float middle = display.x / 2.0f;
  const float margin = ui(kMargin);
  // The chat and the events are beside the hotbar where there's room for
  // them, narrower if they have to be, and over it where there isn't.
  const float beside = middle - ui(kHotbarHalf + kGap) - margin;
  const bool raised = beside < ui(kChatBeside);
  const float foot = display.y - ui(raised ? kOver : kFoot);
  // Up there the party has the edge of the screen.
  const float chat =
      raised ? margin + ui(looks::kMemberWide + kPad + kGap) : margin;
  const float most = raised ? middle - chat : beside;
  layout.party = {margin,
                  std::min(ui(kSaid), display.y * kSaidMost) + ui(kGap)};
  layout.player_frame = {{margin, layout.party.y}, {margin, layout.party.y}};
  layout.minimap_radius = kMinimapRadius;
  const float map = ui(2.0f * kMinimapRadius);
  layout.minimap = At({display.x - margin - map, margin * 0.75f}, {map, map});
  // Text at twice the size leaves little height under the board.
  const float under = ui(kBoardTop + kBoard.y + kGap);
  // Their words line up with the margin, inside their windows' padding.
  const float pad = ui(kPad);
  layout.chat = {{chat - pad, std::max(foot - ui(kChat.y), under)},
                 {chat + std::min(ui(kChat.x), most), foot + pad * 0.6f}};
  layout.chat_button = {{chat - ui(kRim), foot - ui(kChatButton.y)},
                        {chat + ui(kChatButton.x), foot}};
  const float events = raised ? ui(kEvents.x) : std::min(ui(kEvents.x), beside);
  layout.events = {{display.x - margin - events,
                    foot - ui(raised ? kEventsOver : kEvents.y)},
                   {display.x - margin + pad, foot + pad * 0.6f}};
  const auto centred = [&](Vector2 size, float top) {
    const float half = std::min(ui(size.x), display.x * 0.38f) / 2.0f;
    return Box{{middle - half, ui(top)}, {middle + half, ui(top + size.y)}};
  };
  // The map has the compass's marks.
  layout.compass_shown = !mapped;
  layout.compass = centred(kCompass, kCompassTop);
  layout.target_frame = centred({looks::kTargetSize.x, looks::kTargetSize.y},
                                mapped ? kTargetAlone : kTargetTop);
  layout.board = centred(kBoard, kBoardTop);
  layout.boss_bar = centred(kBossBar, kBoardTop);
  layout.hotbar = {middle, display.y - ui(kHotbarFoot)};
}

}  // namespace

Layout LayOut(Vector2 display, SafeArea safe, bool touch, float scale,
              bool battle, bool mapped) {
  const auto ui = [scale](float points) { return points * scale; };
  const auto sized = [scale](Vector2 points) {
    return Vector2{points.x * scale, points.y * scale};
  };
  Layout layout;
  layout.touch = touch;
  layout.portrait = touch && display.y > display.x;
  const Box screen{.min = {safe.left, safe.top},
                   .max = {display.x - safe.right, display.y - safe.bottom}};
  layout.controls = TouchControlsIn(screen);
  layout.announcements = screen.min;
  if (!touch) {
    PlaceOnDesk(display, scale, mapped, layout);
    return layout;
  }

  const float gap = ui(kGap);
  const float margin = ui(kMarginOnTouch);
  layout.minimap_radius = kMinimapOnTouch;
  const float map = ui(2.0f * kMinimapOnTouch);
  layout.minimap =
      At({screen.max.x - margin - map, screen.min.y + margin}, {map, map});
  // The buttons are beside the map, which leaves the top left free.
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
  // Between the thumbs.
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
  layout.compass_shown = !mapped && !battle;
  if (battle) {
    const float board = std::min(ui(kBoard.x), room);
    layout.board = At({middle - board / 2.0f, top}, {board, ui(kBoard.y)});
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
  // Under a board it can be as low as the skills, and keeps left of them.
  const float bar_top = layout.target_frame.max.y + gap;
  float bar_right = right;
  for (const Circle& disc : layout.controls.Buttons()) {
    if (disc.centre.y - disc.radius < bar_top + ui(kBossBar.y)) {
      bar_right = std::min(bar_right, disc.centre.x - disc.radius - gap);
    }
  }
  const float bar = std::min(ui(kBossBar.x), bar_right - left);
  const float bar_left = std::min(middle - bar / 2.0f, bar_right - bar);
  layout.boss_bar = At({bar_left, bar_top}, {bar, ui(kBossBar.y)});
  return layout;
}

void DrawSideways(float time) {
  ImDrawList* draw = ImGui::GetForegroundDrawList();
  const ImVec2 size = ImGui::GetIO().DisplaySize;
  gilded::DrawBackdrop(draw, size, time);
  ImFont* text = gilded::GetFonts().text;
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
