#include "client/ui/game_menu.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"

#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/platform/gamepad.h"
#include "client/platform/input.h"
#include "client/platform/key_table.h"
#include "client/ui/control.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/hand.h"
#include "client/ui/looks/parts.h"
#include "client/ui/looks/slab.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"
#include "client/ui/told.h"

namespace nanommo {

namespace {

// Seconds.
constexpr float kOpens = 0.18f;
constexpr float kTurns = 0.16f;
// Seconds the health line stays up after a hit, and its fade-out.
constexpr float kTells = 4.0f;
constexpr float kFades = 0.5f;

// Of an icon, and of the gap to its name, in heights of the name.
constexpr float kIcon = 0.86f;
constexpr float kIconGap = 0.36f;
constexpr float kCross = 16.0f;

// Points, from the edges of the screen or its safe area.
struct Arrangement {
  float left;
  float top;
  float right;
  float foot;
  // Of a name, and from one tab to the next.
  float tab;
  float step;
  // Between the column and the page.
  float gap;
  // Least width of a page beside names.
  float least;
};
constexpr Arrangement kRoomy = {.left = 64.0f,
                                .top = 84.0f,
                                .right = 96.0f,
                                .foot = 128.0f,
                                .tab = 33.0f,
                                .step = 66.0f,
                                .gap = 72.0f,
                                .least = 960.0f};
constexpr Arrangement kSmall = {.left = 20.0f,
                                .top = 24.0f,
                                .right = 48.0f,
                                .foot = 70.0f,
                                .tab = 25.0f,
                                .step = 52.0f,
                                .gap = 30.0f,
                                .least = 760.0f};

// A screen with fewer points gets the arrangement of a phone.
constexpr float kShort = 760.0f;

struct TabLook {
  const char* name;
  const char* icon;
};

constexpr std::array<TabLook, kMenuTabs> kTabs = {
    {{N_("Character"), "character"},
     {N_("Skills"), "skills"},
     {N_("Quests"), "quests"},
     {N_("Map"), "map"},
     {N_("Crafting"), "craft"},
     {N_("Party"), "party"},
     {N_("Guild"), "guild"},
     {N_("Friends"), "friends"},
     {N_("Settings"), "settings"}}};

constexpr std::array<std::pair<Action, MenuTab>, 8> kTabActions = {{
    {Action::kCharacter, MenuTab::kCharacter},
    {Action::kSkills, MenuTab::kSkills},
    {Action::kQuests, MenuTab::kQuests},
    {Action::kMap, MenuTab::kMap},
    {Action::kCrafting, MenuTab::kCrafting},
    {Action::kParty, MenuTab::kParty},
    {Action::kGuild, MenuTab::kGuild},
    {Action::kFriends, MenuTab::kFriends},
}};
constexpr std::array kOtherActions = {Action::kHelp,      Action::kSettings,
                                      Action::kTurnLeft,  Action::kTurnRight,
                                      Action::kWalkLeft,  Action::kWalkBack,
                                      Action::kWalkAhead, Action::kWalkRight};
constexpr std::array<int, 5> kOtherKeys = {KEY_TAB, KEY_UP, KEY_LEFT, KEY_RIGHT,
                                           KEY_DOWN};

float Eased(float share) {
  const float left = 1.0f - std::clamp(share, 0.0f, 1.0f);
  return 1.0f - left * left * left;
}

}  // namespace

TabColumn StackTabs(const std::array<float, kMenuTabs>& names, float size,
                    float step, ImVec2 room, float least) {
  const float scale = std::min(1.0f, room.y / (step * kMenuTabs));
  TabColumn column{.size = size * scale, .step = step * scale};
  const float icon = kIcon * column.size;
  const float full =
      icon + kIconGap * column.size + scale * std::ranges::max(names);
  column.names = room.x - full >= least;
  column.wide = column.names ? full : icon;
  return column;
}

void GameMenu::set_shut(bool shut) {
  shut_ = shut;
  open_ = open_ && !shut;
}

void GameMenu::Open(MenuTab tab) {
  if (shut_) {
    return;
  }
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

void GameMenu::ToggleSettings(bool helps) {
  const bool there = open_ && tab_ == MenuTab::kSettings && helps_ == helps;
  helps_ = helps;
  if (there) {
    Close();
  } else {
    Open(MenuTab::kSettings);
  }
}

void GameMenu::Keys() {
  if (const std::optional<int> number = PressedCommandNumber()) {
    Pick(*number);
  }
  if (Writing()) {
    return;
  }
  const auto read = [&](int key) {
    const bool taken = Navigating() ? key != KEY_TAB && ForWindow(key)
                                    : key == KEY_TAB && WindowTakesTab();
    if (IsKeyPressed(key) && !CommandHeld() && !taken) {
      Press(key);
    }
    if (IsKeyReleased(key)) {
      Release(key);
    }
  };
  std::set<int> keys(kOtherKeys.begin(), kOtherKeys.end());
  for (const auto& [action, tab] : kTabActions) {
    keys.insert(KeysInUse().Of(action));
  }
  for (const Action action : kOtherActions) {
    keys.insert(KeysInUse().Of(action));
  }
  std::ranges::for_each(keys, read);
  const Gamepad& pad = PlayersPad();
  for (const auto& [action, tab] : kTabActions) {
    if (pad.Pressed(action)) {
      Toggle(tab);
    }
  }
  if (open_ && pad.KeyPressed(KEY_PAGE_UP)) {
    Turn(-1);
  }
  if (open_ && pad.KeyPressed(KEY_PAGE_DOWN)) {
    Turn(1);
  }
}

void GameMenu::Press(int key) {
  const std::optional<Action> action = KeysInUse().ActionOf(key);
  for (const auto& [opens, tab] : kTabActions) {
    if (action == opens) {
      return Toggle(tab);
    }
  }
  if (action == Action::kHelp || action == Action::kSettings) {
    return ToggleSettings(action == Action::kHelp);
  }
  if (!open_) {
    map_held_ = key == KEY_TAB;
    if (map_held_) {
      Open(MenuTab::kMap);
    }
    return;
  }
  if (key == KEY_LEFT || key == KEY_UP || action == Action::kTurnLeft) {
    return Turn(-1);
  }
  if (key == KEY_RIGHT || key == KEY_DOWN || action == Action::kTurnRight) {
    return Turn(1);
  }
  if (action && *action <= Action::kWalkRight) {
    return Close();
  }
}

void GameMenu::Pick(int number) {
  if (open_ && number <= kMenuTabs) {
    Open(static_cast<MenuTab>(number - 1));
  }
}

void GameMenu::Release(int key) {
  if (key == KEY_TAB && std::exchange(map_held_, false) &&
      tab_ == MenuTab::kMap) {
    Close();
  }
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
  since_ += seconds;
  if (health.health < health_.health && health.health > 0 && open_) {
    lost_ = health_.health - health.health;
    since_ = 0.0f;
  }
  health_ = health;
  if (!showing()) {
    return std::nullopt;
  }
  Arrange();
  DrawBoard();
  ImGui::SetNextWindowPos({0.0f, 0.0f});
  ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  ImGui::Begin("##game menu", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_NoSavedSettings |
                   ImGuiWindowFlags_NoScrollWithMouse |
                   ImGuiWindowFlags_NoBringToFrontOnFocus);
  ImGui::PopStyleVar();
  TellWindow(Tr(kTabs[static_cast<std::size_t>(tab_)].name));
  if (map_held_) {
    ImGui::SetKeyOwner(ImGuiKey_Tab, ImGui::GetID("map"));
  }
  looks::EnterGround(looks::Ground::kSlab);
  const float rise = (1.0f - Eased(turned_)) * side_ * Ui(50.0f) +
                     (1.0f - Eased(shown_)) * Ui(30.0f);
  MenuPage moved = page_;
  moved.min.y += rise;
  moved.max.y += rise;
  return moved;
}

void GameMenu::DrawBoard() const {
  constexpr uint32_t kGrain = 77;
  constexpr float kLit = 0.8f;
  // Share of the screen that stays clear on the Graphics page.
  constexpr float kView = 0.32f;
  // Points that keep the rough edge out of the screen.
  constexpr float kPast = 10.0f;
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float past = Ui(kPast);
  const float right =
      std::lerp(screen.x + past, (1.0f - kView) * screen.x, Eased(viewed_));
  looks::Slab(ImGui::GetBackgroundDrawList(), {-past, -past},
              {right, screen.y + past}, kGrain, Eased(shown_), kLit);
}

void GameMenu::Arrange() {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const SafeArea safe = ScreenSafeArea();
  const bool small = TouchScreen() || screen.y < Ui(kShort);
  const Arrangement& by = small ? kSmall : kRoomy;
  const float left = safe.left + Ui(by.left);
  page_ = {.min = {left, safe.top + Ui(by.top)},
           .max = {screen.x - safe.right - Ui(by.right),
                   screen.y - safe.bottom - Ui(by.foot)},
           .small = small};
  std::array<float, kMenuTabs> names{};
  std::ranges::transform(kTabs, names.begin(), [&](const TabLook& tab) {
    return looks::Extent(GetFonts().title, Ui(by.tab), Tr(tab.name)).x;
  });
  column_ = StackTabs(names, Ui(by.tab), Ui(by.step),
                      {page_.wide() - Ui(by.gap), page_.tall()}, Ui(by.least));
  page_.min.x += column_.wide + Ui(by.gap);
}

void GameMenu::End() {
  DrawTabs();
  DrawHealth(page_);
  looks::Reink(ImGui::GetCurrentWindow(), looks::Ground::kSlab);
  const float clear = Eased(shown_);
  FadeWindow(open_ ? clear * (0.25f + 0.75f * Eased(turned_)) : clear);
  CrossColumns();
  ImGui::End();
  looks::LeaveGround();
}

void GameMenu::DrawTabs() {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  ImFont* font = GetFonts().title;
  const Arrangement& by = page_.small ? kSmall : kRoomy;
  const float size = column_.size;
  const float half = Ui(by.gap) / 2.0f;
  const float left = page_.min.x - Ui(by.gap) - column_.wide;
  for (int i = 0; i < kMenuTabs; ++i) {
    const auto each = static_cast<std::size_t>(i);
    const auto tab = static_cast<MenuTab>(i);
    const bool picked = tab == tab_;
    const std::string name = Tr(kTabs[each].name);
    const float middle =
        page_.min.y + column_.step * (static_cast<float>(i) + 0.5f);
    const float base = middle + 0.32f * size;
    ImGui::SetCursorScreenPos({left - half, middle - column_.step / 2.0f});
    ImGui::PushID(i);
    if (Control("##tab", {column_.wide + 2.0f * half, column_.step})) {
      Open(tab);
    }
    ImGui::PopID();
    TellAbout(name);
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) {
      ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    const ImU32 color = picked || hovered ? looks::kChalk : looks::kAsh;
    const float icon = kIcon * size;
    looks::CutOver(draw, kTabs[each].icon, {left + icon / 2.0f, middle}, icon,
                   color, looks::kDust);
    float across = icon;
    if (column_.names) {
      const ImVec2 extent = looks::Extent(font, size, name);
      across += kIconGap * size;
      looks::Say(draw, font, size, {left + across, base - extent.y * 0.79f},
                 color, name);
      across += extent.x;
    } else if (hovered && !page_.small) {
      ImGui::SetTooltip("%s", name.c_str());
    }
    if (picked) {
      looks::DrawTabCut(draw, {left - Ui(3.0f), base + Ui(9.0f)},
                        across + Ui(6.0f), Eased(turned_),
                        540u + static_cast<uint32_t>(i));
    }
  }
  // In the corner past the page.
  const float in = Ui(by.right) / 2.0f;
  const ImVec2 close{page_.max.x + in, ScreenSafeArea().top + in};
  const float reach = Ui(24.0f);
  ImGui::SetCursorScreenPos({close.x - reach, close.y - reach});
  if (Control("##close", {2.0f * reach, 2.0f * reach})) {
    Close();
  }
  TellAbout(Tr("Close"));
  looks::DrawCross(draw, close, Ui(kCross) / 2.0f, ImGui::IsItemHovered(),
                   true);
}

void GameMenu::DrawHealth(const MenuPage& page) {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float foot = screen.y - ScreenSafeArea().bottom;
  // The Character tab shows the health too.
  const float shown = tab_ == MenuTab::kCharacter
                          ? 0.0f
                          : std::clamp((kTells - since_) / kFades, 0.0f, 1.0f);
  if (shown > 0.0f) {
    const int first = draw->VtxBuffer.Size;
    looks::Stir(true, 0.0f);
    const Box line{{page.min.x, foot - Ui(46.0f)},
                   {page.max.x, foot - Ui(10.0f)}};
    looks::DrawHealth(draw, line, Box{}, {page.min.x, foot - Ui(29.0f)},
                      {.health = health_.health,
                       .most = health_.most,
                       .level = health_.level,
                       .experience = health_.experience});
    looks::FadeSince(draw, first, shown);
  }
  DrawBlow(foot);
}

void GameMenu::DrawBlow(float foot) {
  constexpr float kPops = 0.16f;
  constexpr float kStays = 1.0f;
  constexpr float kGone = 1.5f;
  if (since_ >= kGone) {
    return;
  }
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float shown = Eased(shown_);
  // Under the page, which stays readable.
  ImDrawList* under = ImGui::GetBackgroundDrawList();
  const int first = under->VtxBuffer.Size;
  looks::DrawCut(under, screen,
                 static_cast<float>(lost_) / static_cast<float>(health_.most),
                 since_);
  looks::FadeSince(under, first, shown);
  const std::string lost = absl::StrCat("-", lost_);
  const float pops = 1.0f - Eased(std::min(since_ / kPops, 1.0f));
  const float size = Ui(page_.small ? 56.0f : 96.0f) * (1.0f + 0.5f * pops);
  const ImVec2 extent = looks::Extent(GetFonts().number, size, lost);
  const float fades =
      1.0f - std::clamp((since_ - kStays) / (kGone - kStays), 0.0f, 1.0f);
  looks::WriteOver(ImGui::GetWindowDrawList(), GetFonts().number, size,
                   {(screen.x - extent.x) / 2.0f,
                    foot - Ui(page_.small ? 70.0f : 100.0f) - extent.y / 2.0f},
                   Faded(looks::kChalk, fades), lost);
}

}  // namespace nanommo
