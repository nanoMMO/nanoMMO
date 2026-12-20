#include "client/ui/layout.h"

#include <algorithm>

#include <imgui.h>
#include <raylib.h>
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/translations.h"
#include "client/platform/touch.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In points, at a scale of one. The HUD keeps this far from the screen's
// edges, and its pieces this far apart on a touch screen.
constexpr float kMargin = 18.0f;
constexpr float kGap = 10.0f;

// Each piece's size, as it's drawn. You are a portrait 80 across and a
// plate 300 wide beside it, with your faction under it (player_frame.cc).
constexpr Vector2 kPlayerFrame{344.0f, 107.0f};
// The chat, and its button while it's closed, with room for the count of new
// lines (chat_window.cc). A phone's is smaller, under the buttons.
constexpr Vector2 kChat{440.0f, 240.0f};
constexpr Vector2 kChatOnTouch{400.0f, 190.0f};
constexpr Vector2 kChatButton{64.0f, 56.0f};
// The buttons, 46 across and 10 apart, with room round them (menu.cc).
constexpr float kRoundButton = 46.0f;
constexpr float kRoundGap = 10.0f;
constexpr float kRim = 4.0f;
// The game's events (events_window.cc).
constexpr Vector2 kEvents{360.0f, 200.0f};
// The compass, which is narrower on a narrow screen (compass.cc), and the
// target's frame under it, whose plate starts at its ring's centre, with 6
// points of room left of the ring for its rim (player_frame.cc).
constexpr float kCompassTop = 14.0f;
constexpr Vector2 kCompass{620.0f, 48.0f};
constexpr float kTargetTop = 72.0f;
constexpr Vector2 kTargetFrame{282.0f, 64.0f};
// Campus Martius's board, 150 for each of three factions (battle_board.cc),
// and a boss's bar, under its name (boss_bar.cc). On a computer both are
// under the target's frame.
constexpr float kBoardTop = 146.0f;
constexpr Vector2 kBoard{450.0f, 114.0f};
constexpr Vector2 kBossBar{520.0f, 46.0f};
// The minimap's disc, and on a phone's shorter edges, a smaller one (map.cc).
constexpr float kMinimapRadius = 100.0f;
constexpr float kMinimapOnTouch = 56.0f;
// The hotbar, above the bottom of the screen (hotbar.cc).
constexpr float kHotbarMargin = 14.0f;

Box At(Vector2 min, Vector2 size) {
  return {.min = min, .max = {min.x + size.x, min.y + size.y}};
}

// The minimap's window, for a disc of the radius, with its ring round it and
// where you are under it.
Vector2 MinimapSize(float radius) {
  return {2.0f * (radius + 7.0f) + 8.0f, 2.0f * (radius + 7.0f) + 36.0f};
}

// A row of so many buttons, with room round it.
Vector2 ButtonRow(float count) {
  return {count * kRoundButton + (count - 1.0f) * kRoundGap + 2.0f * kRim,
          kRoundButton + 2.0f * kRim};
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
  const float margin = ui(kMargin);
  const float rim = ui(kRim);
  layout.player_frame =
      At({screen.min.x + margin, screen.min.y + margin}, sized(kPlayerFrame));
  layout.minimap_radius = touch ? kMinimapOnTouch : kMinimapRadius;
  const Vector2 minimap = sized(MinimapSize(layout.minimap_radius));
  layout.minimap =
      At({screen.max.x - margin - minimap.x, screen.min.y + margin}, minimap);

  if (!touch) {
    layout.chat_button =
        At({margin - rim, display.y - margin + rim - ui(kChatButton.y)},
           sized(kChatButton));
    layout.chat = At({margin, display.y - margin - ui(kChat.y)}, sized(kChat));
    // Character, bag, quests, guild, crafting, map, help and the menu.
    const Vector2 row = sized(ButtonRow(8.0f));
    layout.buttons =
        At({display.x - margin + rim - row.x, display.y - margin + rim - row.y},
           row);
    const float events_bottom = layout.buttons.min.y + rim - ui(kGap);
    layout.events =
        At({display.x - margin - ui(kEvents.x), events_bottom - ui(kEvents.y)},
           sized(kEvents));
    const float compass = std::min(ui(kCompass.x), display.x * 0.6f);
    layout.compass = At({(display.x - compass) / 2.0f, ui(kCompassTop)},
                        {compass, ui(kCompass.y)});
    layout.target_frame = At(
        {display.x / 2.0f - ui(kTargetFrame.x / 2.0f + 3.0f), ui(kTargetTop)},
        sized(kTargetFrame));
    layout.board =
        At({(display.x - ui(kBoard.x)) / 2.0f, ui(kBoardTop)}, sized(kBoard));
    layout.boss_bar = At({(display.x - ui(kBossBar.x)) / 2.0f, ui(kBoardTop)},
                         sized(kBossBar));
    layout.hotbar = {display.x / 2.0f, display.y - ui(kHotbarMargin)};
    // You're beside the hotbar, which leaves the corner to the party, from
    // its top.
    layout.player_frame.max.y = layout.player_frame.min.y;
    return layout;
  }

  // Under you, the chat's button, and the bag's and the menu's beside it,
  // which keeps the bottom free for the thumbs. The chat opens under them,
  // and while it's closed, the quests go there.
  const float gap = ui(kGap);
  layout.chat_button =
      At({layout.player_frame.min.x - rim, layout.player_frame.max.y + gap},
         sized(kChatButton));
  layout.buttons = At({layout.chat_button.max.x, layout.chat_button.min.y},
                      sized(ButtonRow(2.0f)));
  layout.chat = At({layout.player_frame.min.x, layout.buttons.max.y + gap},
                   sized(kChatOnTouch));
  layout.quests = layout.chat.min;

  // Between you and the minimap, the compass, or in Campus Martius the
  // board, which has more to say there, then the target's frame, then a
  // boss's bar.
  const float left = layout.player_frame.max.x + gap;
  const float right =
      mapped ? layout.minimap.min.x - gap : screen.max.x - margin;
  const float middle = (left + right) / 2.0f;
  const float room = right - left;
  float top = screen.min.y + ui(kCompassTop);
  if (battle) {
    layout.compass_shown = false;
    const float board = std::min(ui(kBoard.x), room);
    layout.board = At({middle - board / 2.0f, top}, {board, ui(kBoard.y)});
    top = layout.board.max.y + gap;
  } else {
    const float compass = std::min(ui(kCompass.x), room);
    layout.compass =
        At({middle - compass / 2.0f, top}, {compass, ui(kCompass.y)});
    top = layout.compass.max.y + gap;
  }
  layout.target_frame =
      At({middle - ui(kTargetFrame.x / 2.0f + 3.0f), top}, sized(kTargetFrame));
  const float bar = std::min(ui(kBossBar.x), room);
  layout.boss_bar = At({middle - bar / 2.0f, layout.target_frame.max.y + gap},
                       {bar, ui(kBossBar.y)});
  return layout;
}

void DrawSideways(float time) {
  // Over everything, windows too.
  ImDrawList* draw = ImGui::GetForegroundDrawList();
  const ImVec2 size = ImGui::GetIO().DisplaySize;
  DrawBackdrop(draw, size, time);
  ImFont* text = GetFonts().text;
  const float icon = Ui(64.0f);
  const ImVec2 extent =
      text->CalcTextSizeA(icon, size.x, 0.0f, ICON_FA_MOBILE_SCREEN_BUTTON);
  DrawShadowedText(draw, text, icon,
                   {(size.x - extent.x) / 2.0f, size.y * 0.3f - extent.y},
                   colors::kGold, ICON_FA_MOBILE_SCREEN_BUTTON);
  DrawTitle(draw, {size.x / 2.0f, size.y * 0.36f}, Ui(30.0f),
            Tr("Turn the phone"));
  // Wrapped to the card's width, a line at a time, centred.
  const char* line = Tr("nanoMMO is played with the phone on its side.");
  const float wrap = size.x * 0.8f;
  const float points = Ui(20.0f);
  const ImVec2 words = text->CalcTextSizeA(points, size.x, wrap, line);
  draw->AddText(text, points, {(size.x - words.x) / 2.0f, size.y * 0.48f},
                colors::kPaper, line, nullptr, wrap);
}

}  // namespace nanommo
