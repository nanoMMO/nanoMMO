#include "client/ui/layout.h"

#include <algorithm>

#include <imgui.h>
#include <raylib.h>
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/translations.h"
#include "client/platform/touch.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/look.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In points, at a scale of one, as all the sizes here.
constexpr float kMargin = 18.0f;
constexpr float kGap = 10.0f;

// player_frame.cc
constexpr Vector2 kPlayerFrame{344.0f, 107.0f};
// chat_window.cc, with room for the count of new lines.
constexpr Vector2 kChat{440.0f, 240.0f};
constexpr Vector2 kChatOnTouch{400.0f, 190.0f};
constexpr Vector2 kChatButton{64.0f, 56.0f};
// menu.cc
constexpr float kRoundButton = 46.0f;
constexpr float kRoundGap = 10.0f;
constexpr float kRim = 4.0f;
// events_window.cc
constexpr Vector2 kEvents{360.0f, 200.0f};
// compass.cc and player_frame.cc
constexpr float kCompassTop = 14.0f;
constexpr Vector2 kCompass{620.0f, 48.0f};
constexpr float kTargetTop = 72.0f;
constexpr Vector2 kTargetFrame{282.0f, 64.0f};
// 150 for each of three factions (battle_board.cc), and boss_bar.cc.
constexpr float kBoardTop = 146.0f;
constexpr Vector2 kBoard{450.0f, 114.0f};
constexpr Vector2 kBossBar{520.0f, 46.0f};
// map.cc
constexpr float kMinimapRadius = 100.0f;
constexpr float kMinimapOnTouch = 56.0f;
// hotbar.cc
constexpr float kHotbarMargin = 14.0f;

// The woodcut's own, on a computer.
constexpr float kCutMargin = 26.0f;
constexpr float kCutFoot = 34.0f;
constexpr float kCutHotbar = 22.0f;
constexpr float kCutHotbarHalf = 374.0f;
constexpr float kCutBeside = 350.0f;
constexpr float kCutOver = 176.0f;
constexpr Vector2 kCutCompass{460.0f, 26.0f};
constexpr float kCutCompassTop = 10.0f;
constexpr float kCutTargetTop = 48.0f;
constexpr float kCutBossTop = 152.0f;
constexpr float kCutPartyTop = 146.0f;
constexpr float kCutButtons = 66.0f;

// The modern look's, where it differs.
constexpr float kModernMargin = 44.0f;
constexpr float kModernPad = 24.0f;
constexpr float kModernFoot = 44.0f;
constexpr float kModernHotbar = 34.0f;
constexpr float kModernOver = 196.0f;
constexpr float kModernMap = 208.0f;
// What announcements.cc writes over on a computer, from the top left.
constexpr float kModernSaid = 336.0f;
// The share of a phone it writes over.
constexpr Vector2 kSaid{0.3f, 0.2f};

Box At(Vector2 min, Vector2 size) {
  return {.min = min, .max = {min.x + size.x, min.y + size.y}};
}

Vector2 MinimapSize(float radius) {
  return {2.0f * (radius + 7.0f) + 8.0f, 2.0f * (radius + 7.0f) + 36.0f};
}

Vector2 ButtonRow(float count) {
  return {count * kRoundButton + (count - 1.0f) * kRoundGap + 2.0f * kRim,
          kRoundButton + 2.0f * kRim};
}

void PlaceWoodcut(Vector2 display, float scale, Layout& layout) {
  const auto ui = [scale](float points) { return points * scale; };
  const float middle = display.x / 2.0f;
  const float margin = ui(kCutMargin);
  // The chat and the buttons are beside the hotbar where there's room for
  // them, narrower if they have to be, and over it where there isn't.
  const float beside = middle - ui(kCutHotbarHalf + kGap) - margin;
  const bool raised = beside < ui(kCutBeside);
  const float foot = display.y - ui(raised ? kCutOver : kCutFoot);
  const float most = raised ? middle - margin : beside;
  layout.player_frame = {{margin, ui(kCutPartyTop)},
                         {margin, ui(kCutPartyTop)}};
  layout.minimap_radius = looks::kMapSide / 2.0f;
  layout.minimap = {{display.x - margin - ui(looks::kMapSide), ui(24.0f)},
                    {display.x - margin, ui(24.0f + looks::kMapSide)}};
  // Text at twice the size leaves little height under the map and the board.
  const float under = ui(kCutBossTop + kBoard.y + kGap);
  // Their words line up with the margin, inside their windows' padding.
  const float pad = ui(kModernPad);
  layout.chat = {{margin - pad, std::max(foot - ui(kChat.y), under)},
                 {margin + std::min(ui(kChat.x), most), foot + pad * 0.6f}};
  layout.chat_button = {{margin - ui(kRim), foot - ui(kChatButton.y)},
                        {margin + ui(kChatButton.x), foot}};
  const float row = std::min(ui(ButtonRow(7.0f).x), most);
  layout.buttons = {{display.x - margin - row, foot - ui(kCutButtons)},
                    {display.x - margin, foot + ui(kRim)}};
  layout.events = {{display.x - margin - ui(kEvents.x),
                    std::max(layout.buttons.min.y - ui(kGap + kEvents.y),
                             layout.minimap.max.y + ui(kGap))},
                   {display.x - margin, layout.buttons.min.y - ui(kGap)}};
  const auto centred = [&](Vector2 size, float top) {
    const float half = std::min(ui(size.x), display.x * 0.6f) / 2.0f;
    return Box{{middle - half, ui(top)}, {middle + half, ui(top + size.y)}};
  };
  layout.compass = centred(kCutCompass, kCutCompassTop);
  const float clear =
      (layout.minimap.min.x - middle) * 2.0f / scale - 2.0f * kGap;
  layout.target_frame =
      centred({std::min(looks::kTargetSize.x, clear), looks::kTargetSize.y},
              kCutTargetTop);
  layout.board = centred(kBoard, kCutBossTop);
  layout.boss_bar = centred(kBossBar, kCutBossTop);
  layout.hotbar = {middle, display.y - ui(kCutHotbar)};
}

// The top left stays free for the announcements.
void PlaceModern(Vector2 display, float scale, bool mapped, Layout& layout) {
  const auto ui = [scale](float points) { return points * scale; };
  const float middle = display.x / 2.0f;
  const float margin = ui(kModernMargin);
  const float beside = middle - ui(kCutHotbarHalf + kGap) - margin;
  const bool raised = beside < ui(kCutBeside);
  const float foot = display.y - ui(raised ? kModernOver : kModernFoot);
  const float most = raised ? middle - margin : beside;
  const float party = std::min(ui(kModernSaid), display.y * 0.42f);
  layout.player_frame = {{margin, party}, {margin, party}};
  layout.minimap_radius = kModernMap / 2.0f;
  layout.minimap = {{display.x - margin - ui(kModernMap), margin * 0.75f},
                    {display.x - margin, margin * 0.75f + ui(kModernMap)}};
  const float under = ui(kCutBossTop + kBoard.y + kGap);
  // Their words line up with the margin, inside their windows' padding.
  const float pad = ui(kModernPad);
  layout.chat = {{margin - pad, std::max(foot - ui(kChat.y), under)},
                 {margin + std::min(ui(kChat.x), most), foot + pad * 0.6f}};
  layout.chat_button = {{margin - ui(kRim), foot - ui(kChatButton.y)},
                        {margin + ui(kChatButton.x), foot}};
  layout.events = {{display.x - margin - ui(kEvents.x), foot - ui(kEvents.y)},
                   {display.x - margin + pad, foot + pad * 0.6f}};
  const auto centred = [&](Vector2 size, float top) {
    const float half = std::min(ui(size.x), display.x * 0.38f) / 2.0f;
    return Box{{middle - half, ui(top)}, {middle + half, ui(top + size.y)}};
  };
  layout.compass_shown = !mapped;
  layout.compass = centred(kCutCompass, kCutCompassTop);
  layout.target_frame = centred({looks::kTargetSize.x, looks::kTargetSize.y},
                                mapped ? 26.0f : 44.0f);
  layout.board = centred(kBoard, kCutBossTop);
  layout.boss_bar = centred(kBossBar, kCutBossTop);
  layout.hotbar = {middle, display.y - ui(kModernHotbar)};
}

}  // namespace

Layout LayOut(Vector2 display, SafeArea safe, bool touch, float scale,
              bool battle, bool mapped, UiLook look) {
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
  const bool modern = look == UiLook::kModern;
  const bool cut = look == UiLook::kWoodcut || modern;
  layout.player_frame = At({screen.min.x + margin, screen.min.y + margin},
                           sized(touch && cut ? Vector2{looks::kHealthOnTouch.x,
                                                        looks::kHealthOnTouch.y}
                                              : kPlayerFrame));
  layout.minimap_radius = touch ? kMinimapOnTouch : kMinimapRadius;
  const Vector2 minimap = sized(MinimapSize(layout.minimap_radius));
  layout.minimap =
      At({screen.max.x - margin - minimap.x, screen.min.y + margin}, minimap);

  // On a phone the player's frame and the buttons have the corner.
  layout.announcements = {
      screen.min.x, touch ? layout.player_frame.max.y + ui(kGap + kChatButton.y)
                          : screen.min.y};

  if (!touch) {
    layout.chat_button =
        At({margin - rim, display.y - margin + rim - ui(kChatButton.y)},
           sized(kChatButton));
    layout.chat = At({margin, display.y - margin - ui(kChat.y)}, sized(kChat));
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
    layout.player_frame.max.y = layout.player_frame.min.y;
    if (modern) {
      PlaceModern(display, scale, mapped, layout);
    } else if (cut) {
      PlaceWoodcut(display, scale, layout);
    }
    layout.party = {layout.player_frame.min.x,
                    layout.player_frame.max.y + ui(kGap)};
    return layout;
  }

  const float gap = ui(kGap);
  layout.chat_button =
      At({layout.player_frame.min.x - rim, layout.player_frame.max.y + gap},
         sized(kChatButton));
  layout.buttons = At({layout.chat_button.max.x, layout.chat_button.min.y},
                      sized(ButtonRow(2.0f)));
  layout.party = {layout.player_frame.min.x, layout.player_frame.max.y + gap};
  layout.chat = At({layout.player_frame.min.x, layout.buttons.max.y + gap},
                   sized(kChatOnTouch));
  layout.quests = layout.chat.min;

  float left = layout.player_frame.max.x + gap;
  float right = mapped ? layout.minimap.min.x - gap : screen.max.x - margin;
  Vector2 target_size = kTargetFrame;
  if (cut) {
    // The windows' buttons are beside the map, which has the compass's marks.
    layout.buttons = At({right - ui(ButtonRow(2.0f).x), screen.min.y + margin},
                        sized(ButtonRow(2.0f)));
    right = layout.buttons.min.x - gap;
    layout.party = {layout.chat_button.max.x + ui(6.0f),
                    layout.chat_button.min.y};
    layout.compass_shown = !mapped;
    target_size = {std::min(looks::kTargetOnTouch.x, (right - left) / scale),
                   looks::kTargetOnTouch.y};
  }
  if (modern) {
    // The chat's button is with the others, which leaves the top left free.
    const float wide = ui(kChatButton.x) + rim;
    layout.chat_button =
        At({right - wide, layout.buttons.min.y}, sized(kChatButton));
    right = layout.chat_button.min.x - gap;
    left = screen.min.x + (screen.max.x - screen.min.x) * kSaid.x;
    const float under =
        screen.min.y + (screen.max.y - screen.min.y) * kSaid.y + gap;
    layout.party = {screen.min.x + margin, under};
    layout.chat = At(layout.party, sized(kChatOnTouch));
    layout.quests = {layout.party.x, under + ui(looks::kHood.y + 2.0f * kGap)};
    target_size.x = std::min(looks::kTargetOnTouch.x, (right - left) / scale);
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
    layout.announcements = {screen.min.x, screen.min.y};
  }
  const float middle = (left + right) / 2.0f;
  const float room = right - left;
  float top = screen.min.y + ui(kCompassTop);
  if (battle) {
    layout.compass_shown = false;
    const float board = std::min(ui(kBoard.x), room);
    layout.board = At({middle - board / 2.0f, top}, {board, ui(kBoard.y)});
    top = layout.board.max.y + gap;
  } else if (layout.compass_shown) {
    const Vector2 size = cut ? kCutCompass : kCompass;
    const float compass = std::min(ui(size.x), room);
    layout.compass = At({middle - compass / 2.0f, top}, {compass, ui(size.y)});
    top = layout.compass.max.y + gap;
  }
  layout.target_frame =
      At({middle - ui(target_size.x / 2.0f + (cut ? 0.0f : 3.0f)), top},
         sized(target_size));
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
  const char* line = Tr("nanoMMO is played with the phone on its side.");
  const float wrap = size.x * 0.8f;
  const float points = Ui(20.0f);
  const ImVec2 words = text->CalcTextSizeA(points, size.x, wrap, line);
  draw->AddText(text, points, {(size.x - words.x) / 2.0f, size.y * 0.48f},
                colors::kPaper, line, nullptr, wrap);
}

}  // namespace nanommo
