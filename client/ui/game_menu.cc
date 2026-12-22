#include "client/ui/game_menu.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"

#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/platform/input.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/modern.h"
#include "client/ui/looks/woodcut.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In seconds.
constexpr float kOpens = 0.18f;
constexpr float kTurns = 0.16f;
constexpr float kReels = 0.9f;
// Your health stays up this long after a blow, and goes in kFades.
constexpr float kTells = 4.0f;
constexpr float kFades = 0.5f;

// In points, at a scale of one.
constexpr float kMargin = 96.0f;
constexpr float kMarginSmall = 28.0f;
constexpr float kTab = 25.0f;
constexpr float kTabSmall = 21.0f;
constexpr float kGap = 46.0f;
constexpr float kGapSmall = 26.0f;
constexpr float kBaseline = 92.0f;
constexpr float kBaselineSmall = 46.0f;

constexpr std::array<const char*, kMenuTabs> kNames = {
    N_("Character"), N_("Skills"),          N_("Quests"),  N_("Map"),
    N_("Crafting"),  N_("Party and guild"), N_("Settings")};

float Eased(float share) {
  const float left = 1.0f - std::clamp(share, 0.0f, 1.0f);
  return 1.0f - left * left * left;
}

}  // namespace

void GameMenu::Open(MenuTab tab) {
  if (tab != tab_) {
    side_ = tab > tab_ ? 1.0f : -1.0f;
    turned_ = open_ ? 0.0f : 1.0f;
  }
  tab_ = tab;
  open_ = true;
}

void GameMenu::Toggle(MenuTab tab) {
  if (open_ && tab == tab_) {
    Close();
  } else {
    Open(tab);
  }
}

void GameMenu::Turn(int by) {
  const int to =
      (static_cast<int>(tab_) + by % kMenuTabs + kMenuTabs) % kMenuTabs;
  Open(static_cast<MenuTab>(to));
  side_ = by > 0 ? 1.0f : -1.0f;
}

void GameMenu::Keys() {
  if (!open_ || Writing()) {
    return;
  }
  if (IsKeyPressed(KEY_Q) || IsKeyPressed(KEY_LEFT)) {
    Turn(-1);
  } else if (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_RIGHT)) {
    Turn(1);
  }
  for (const int key : {KEY_W, KEY_A, KEY_S, KEY_D}) {
    if (IsKeyPressed(key)) {
      Close();
    }
  }
}

float GameMenu::veil() const {
  return Eased(shown_) * (1.0f - 0.7f * struck_ * struck_);
}

float GameMenu::veiled() const {
  constexpr float kView = 0.36f;
  return 1.0f - kView * Eased(viewed_);
}

Vector2 GameMenu::bar() {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  return {screen.x / 2.0f, screen.y - Ui(72.0f)};
}

std::optional<MenuPage> GameMenu::Begin(const MenuHealth& health) {
  const float seconds = std::min(ImGui::GetIO().DeltaTime, 0.05f);
  shown_ =
      std::clamp(shown_ + (open_ ? seconds : -seconds) / kOpens, 0.0f, 1.0f);
  turned_ = std::min(turned_ + seconds / kTurns, 1.0f);
  viewed_ = std::clamp(viewed_ + (view_ && open_ ? seconds : -seconds) / kOpens,
                       0.0f, 1.0f);
  struck_ = std::max(struck_ - seconds / kReels, 0.0f);
  since_ += seconds;
  if (health.health < health_.health && health.health > 0 && open_) {
    lost_ = health_.health - health.health;
    struck_ = 1.0f;
    since_ = 0.0f;
  }
  health_ = health;
  if (!showing()) {
    return std::nullopt;
  }
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const SafeArea safe = ScreenSafeArea();
  const bool small = TouchScreen();
  const float margin = Ui(small ? kMarginSmall : kMargin);
  const float top = Ui(small ? kBaselineSmall + 22.0f : kBaseline + 58.0f);
  const float foot = Ui(small ? 70.0f : 128.0f);
  page_ = {
      .min = {safe.left + margin, safe.top + top},
      .max = {screen.x - safe.right - margin, screen.y - safe.bottom - foot},
      .small = small};
  ImGui::SetNextWindowPos({0.0f, 0.0f});
  ImGui::SetNextWindowSize(screen);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  ImGui::Begin("##game menu", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
                   ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoScrollWithMouse |
                   ImGuiWindowFlags_NoBringToFrontOnFocus);
  ImGui::PopStyleVar();
  looks::EnterGround(looks::Ground::kPaper);
  const float slide = (1.0f - Eased(turned_)) * side_ * Ui(70.0f);
  const float rise = (1.0f - Eased(shown_)) * Ui(30.0f);
  MenuPage moved = page_;
  moved.min.x += slide;
  moved.max.x += slide;
  moved.min.y += rise;
  moved.max.y += rise;
  return moved;
}

void GameMenu::End() {
  DrawTabs(page_);
  DrawHealth(page_);
  looks::Reink(ImGui::GetCurrentWindow(), looks::Ground::kPaper);
  const float clear = Eased(shown_);
  FadeWindow(open_ ? clear * (0.25f + 0.75f * Eased(turned_)) : clear);
  ImGui::End();
  looks::LeaveGround();
}

void GameMenu::DrawTabs(const MenuPage& page) {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const Fonts& fonts = GetFonts();
  const float base =
      ScreenSafeArea().top + Ui(page.small ? kBaselineSmall : kBaseline);
  const float cross = Ui(page.small ? 9.0f : 8.0f);
  // Each has the room of its name in bold, and they stay where they are.
  std::array<std::string, kMenuTabs> names;
  std::array<float, kMenuTabs> wide{};
  float size = Ui(page.small ? kTabSmall : kTab);
  float gap = Ui(page.small ? kGapSmall : kGap);
  float sum = gap * static_cast<float>(kMenuTabs - 1);
  for (std::size_t i = 0; i < names.size(); ++i) {
    names[i] = Tr(kNames[i]);
    wide[i] = std::max(looks::Extent(fonts.title, size, names[i]).x,
                       looks::Extent(fonts.text, size, names[i]).x);
    sum += wide[i];
  }
  const float room = page.wide() - 2.0f * cross - Ui(60.0f);
  const float fit = std::min(1.0f, room / sum);
  size *= fit;
  gap *= fit;
  const auto letter = [&](const char* key, float middle) {
    const ImVec2 extent = looks::Extent(fonts.bold, Ui(14.0f), key);
    looks::Say(draw, fonts.bold, Ui(14.0f),
               {middle - extent.x / 2.0f, base - extent.y * 0.79f}, looks::kAsh,
               key);
  };
  float x = page.min.x;
  if (!page.small) {
    letter("Q", x - Ui(52.0f));
  }
  for (int i = 0; i < kMenuTabs; ++i) {
    const auto each = static_cast<std::size_t>(i);
    const auto tab = static_cast<MenuTab>(i);
    const bool picked = tab == tab_;
    const float across = wide[each] * fit;
    ImGui::SetCursorScreenPos({x - gap / 2.0f, base - Ui(40.0f)});
    ImGui::PushID(i);
    if (ImGui::InvisibleButton("##tab", {across + gap, Ui(60.0f)})) {
      Open(tab);
    }
    ImGui::PopID();
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) {
      ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    ImFont* font = picked ? fonts.title : fonts.text;
    const float up = looks::Extent(font, size, names[each]).y;
    looks::Say(draw, font, size, {x, base - up * 0.79f},
               picked || hovered ? looks::kChalk : looks::kAsh, names[each]);
    if (picked) {
      const float tall = up * 0.86f * Eased(turned_);
      looks::DrawNick(draw, {x - Ui(18.0f) * fit, base - up * 0.3f}, tall);
    }
    x += across + gap;
  }
  if (!page.small) {
    letter("E", x + Ui(6.0f));
  }
  const ImVec2 middle{page.max.x - cross, base - Ui(8.0f)};
  const float reach = Ui(24.0f);
  ImGui::SetCursorScreenPos({middle.x - reach, middle.y - reach});
  if (ImGui::InvisibleButton("##close", {2.0f * reach, 2.0f * reach})) {
    Close();
  }
  const ImU32 ink = ImGui::IsItemHovered() ? looks::kVermilion : looks::kChalk;
  for (const auto& [color, thick] :
       {std::pair{Faded(looks::kSoot, 0.5f), 5.0f}, std::pair{ink, 2.0f}}) {
    draw->AddLine({middle.x - cross, middle.y - cross},
                  {middle.x + cross, middle.y + cross}, color, Ui(thick));
    draw->AddLine({middle.x + cross, middle.y - cross},
                  {middle.x - cross, middle.y + cross}, color, Ui(thick));
  }
}

void GameMenu::DrawHealth(const MenuPage& page) {
  const bool own = tab_ == MenuTab::kCharacter;
  const float shown =
      own ? 1.0f : std::clamp((kTells - since_) / kFades, 0.0f, 1.0f);
  if (shown <= 0.0f) {
    return;
  }
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const int first = draw->VtxBuffer.Size;
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  // On the other tabs it's the screen's own edge, under what they show.
  const float foot = screen.y - ScreenSafeArea().bottom -
                     (own ? Ui(page.small ? 16.0f : 44.0f) : 0.0f);
  const float thin = std::max(1.0f, std::round(Ui(2.0f)));
  looks::Stir(true, 0.0f);
  Box line{{own ? page.min.x : 0.0f, foot - Ui(46.0f)},
           {own ? page.max.x : screen.x, foot}};
  looks::DrawHealth(
      draw, line,
      own ? Box{{0.0f, screen.y - thin}, {screen.x, screen.y}} : Box{}, {},
      {.health = health_.health,
       .most = health_.most,
       .level = health_.level,
       .experience = health_.experience});
  looks::FadeSince(draw, first, shown);
  if (struck_ <= 0.0f) {
    return;
  }
  // Bars at both sides, which close as the blow passes.
  const float wide = Ui(page.small ? 20.0f : 34.0f) * struck_ * struck_;
  draw->AddRectFilled({0.0f, 0.0f}, {wide, screen.y}, looks::kVermilion);
  draw->AddRectFilled({screen.x - wide, 0.0f}, screen, looks::kVermilion);
  const std::string lost = absl::StrCat("-", lost_);
  const float size = Ui(page.small ? 34.0f : 54.0f);
  const ImVec2 extent = looks::Extent(GetFonts().title, size, lost);
  looks::WriteOver(draw, GetFonts().title, size,
                   {(screen.x - extent.x) / 2.0f, foot - extent.y - Ui(12.0f)},
                   Faded(looks::kVermilion, std::min(1.0f, 2.5f * struck_)),
                   lost);
}

}  // namespace nanommo
