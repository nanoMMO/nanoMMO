#include "client/ui/menu.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <map>
#include <span>
#include <string>
#include <utility>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/look.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

void SliderPercent(const char* label, float& value) {
  int percent = static_cast<int>(std::lround(value * 100.0f));
  if (GameSlider(label, &percent, 0, 100, "%d%%")) {
    value = static_cast<float>(percent) / 100.0f;
  }
}

void BuildGrass(GrassDetail& detail) {
  if (!ImGui::BeginCombo(TrLabel("Grass"),
                         Tr(kGrass[static_cast<std::size_t>(detail)]))) {
    return;
  }
  for (std::size_t k = 0; k < kGrass.size(); ++k) {
    const auto choice = static_cast<GrassDetail>(k);
    if (ImGui::Selectable(TrLabel(kGrass[k]), detail == choice)) {
      detail = choice;
    }
  }
  ImGui::EndCombo();
}

void BuildLook(UiLook& look) {
  const auto now =
      std::ranges::find(kLooks, look, &std::pair<UiLook, const char*>::first);
  if (!ImGui::BeginCombo(TrLabel("Look"), Tr(now->second))) {
    return;
  }
  for (const auto& [choice, name] : kLooks) {
    if (ImGui::Selectable(TrLabel(name), look == choice)) {
      look = choice;
    }
  }
  ImGui::EndCombo();
}

constexpr std::array<KeyLine, 26> kKeys = {{
    {N_("W A S D, or the arrows"), N_("Walk")},
    {N_("Shift"), N_("Run")},
    {N_("Space"), N_("Swing what you hold")},
    {N_("1 to 9, and with Shift"), N_("The hotbar's two rows of skills")},
    {N_("Click a monster"), N_("Pick it, to fight")},
    {N_("Double-click the ground"), N_("Walk there")},
    {N_("Click someone"), N_("Talk, learn or take a quest")},
    {N_("Q and E, or hold the right button"), N_("Turn the camera")},
    {N_("Mouse wheel"), N_("Zoom in and out")},
    {"M", N_("The map")},
    {"C", N_("Your character")},
    {"I", N_("Your bag")},
    {"T", N_("Your quests")},
    {"G", N_("Your guild")},
    {"K", N_("Crafting")},
    {"P", N_("Your skills")},
    {"Y", N_("Your party")},
    {"H", N_("Help")},
    {"O", N_("Settings")},
    {"X", N_("Get on your mount, or off it")},
    {"Z", N_("Photo mode, the world without the interface")},
    {"N", N_("Stats for nerds, and the world as its wires")},
    {N_("Enter"), N_("Chat")},
    {N_("Enter, then /g and a space"), N_("Talk to your guild")},
    {N_("Escape"), N_("Close what's open, or this menu")},
    {N_("Drag an item out of the bag"), N_("Throw it away")},
}};

constexpr std::array<KeyLine, 13> kTouch = {{
    {N_("The stick, bottom left"), N_("Walk, and pushed far, run")},
    {N_("Tap the ground"), N_("Walk there")},
    {N_("Tap a monster"), N_("Pick it, to fight")},
    {N_("Tap someone"), N_("Talk, learn or take a quest")},
    {N_("Tap the target's frame"), N_("Let go of it")},
    {N_("The big button, bottom right"), N_("Swing what you hold")},
    {N_("The buttons round it"), N_("Skills, and the next page of them")},
    {N_("Drag across the world"), N_("Turn the camera")},
    {N_("Pinch"), N_("Zoom in and out")},
    {N_("The bag's button"), N_("Your bag")},
    {N_("The menu's button"), N_("The other windows, and the settings")},
    {N_("Tap an item twice"), N_("Use it, or wear it")},
    {N_("Hold an item"), N_("Its menu, with Split for half a stack")},
}};

// In points.
constexpr float kRound = 23.0f;
constexpr float kRimRoom = 4.0f;
constexpr float kKeyRoom = 14.0f;

// The drawing for a button in the woodcut, and its key.
struct CutButton {
  std::string_view id;
  std::string_view icon;
  const char* key;
};
constexpr std::array<CutButton, 7> kCutButtons = {{
    {"##bag", "bag", "I"},
    {"##quests", "quests", "T"},
    {"##character", "character", "C"},
    {"##guild", "guild", "G"},
    {"##skills", "skills", "P"},
    {"##crafting", "craft", "K"},
    {"##menu", "settings", N_("Esc")},
}};

bool DrawnButton(const char* id, bool on, const char* tip) {
  const auto drawn = std::ranges::find(kCutButtons, id, &CutButton::id);
  const float side = Ui(kRound) * 2.0f;
  const bool clicked = ImGui::InvisibleButton(id, {side, side + Ui(kKeyRoom)});
  const bool hovered = ImGui::IsItemHovered();
  looks::DrawCornerButton(ImGui::GetWindowDrawList(), ImGui::GetItemRectMin(),
                          side, drawn->icon,
                          TouchScreen() ? "" : Tr(drawn->key), on, hovered);
  if (hovered) {
    ImGui::SetTooltip("%s", Tr(tip));
  }
  return clicked;
}

bool BarButton(const char* id, const char* icon, bool on, const char* tip) {
  if (looks::Drawn()) {
    return DrawnButton(id, on, tip);
  }
  const float radius = Ui(kRound);
  const bool clicked =
      ImGui::InvisibleButton(id, {radius * 2.0f, radius * 2.0f});
  const bool hovered = ImGui::IsItemHovered();
  const ImVec2 min = ImGui::GetItemRectMin();
  DrawIconButton(ImGui::GetWindowDrawList(), {min.x + radius, min.y + radius},
                 radius, icon, hovered, on);
  if (hovered) {
    ImGui::SetTooltip("%s", Tr(tip));
  }
  return clicked;
}

}  // namespace

std::span<const KeyLine> KeyLines() {
  return TouchScreen() ? std::span<const KeyLine>(kTouch)
                       : std::span<const KeyLine>(kKeys);
}

void BuildKeys() {
  const std::span<const KeyLine> keys = KeyLines();
  if (ImGui::BeginTable("Keys", 2, ImGuiTableFlags_RowBg)) {
    for (const auto& [key, does] : keys) {
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      ImGui::PushFont(GetFonts().bold, 0.0f);
      ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(colors::kGold), "%s",
                         Tr(key));
      ImGui::PopFont();
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(Tr(does));
    }
    ImGui::EndTable();
  }
}

Menu::Choice Menu::Build(Settings& settings, bool* reset_hotbar,
                         const OpenWindows& windows) {
  Choice choice = Choice::kNothing;
  if (open_) {
    ImGui::GetBackgroundDrawList()->AddRectFilled(
        {0.0f, 0.0f}, ImGui::GetIO().DisplaySize, Faded(IM_COL32_BLACK, 0.45f));
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const bool touch = TouchScreen();
    ImGui::SetNextWindowPos({display.x / 2.0f, display.y * 0.45f},
                            ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({Ui(touch ? 440.0f : 300.0f), 0.0f});
    BeginPanel("Menu", &open_,
               ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                   ImGuiWindowFlags_NoSavedSettings);
    if (GameButton("Back to the game", -1.0f, true)) {
      open_ = false;
    }
    if (touch) {
      const std::array<std::pair<const char*, bool*>, 8> listed = {{
          {N_("Character"), windows.character},
          {N_("Bag"), windows.bag},
          {N_("Skills"), windows.skills},
          {N_("Quests"), windows.quests},
          {N_("Guild"), windows.guild},
          {N_("Crafting"), windows.crafting},
          {N_("Map"), windows.map},
          {N_("Help"), windows.help},
      }};
      const float half =
          (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) /
          2.0f;
      for (std::size_t i = 0; i < listed.size(); ++i) {
        if (i % 2 == 1) {
          ImGui::SameLine();
        }
        const auto& [name, shown] = listed[i];
        if (GameButton(name, half)) {
          *shown = true;
          open_ = false;
        }
      }
    }
    if (!touch && GameButton("Help", -1.0f)) {
      *windows.help = true;
      open_ = false;
    }
    if (GameButton("Settings", -1.0f)) {
      settings_ = true;
      open_ = false;
    }
    if (GameButton("Log out", -1.0f)) {
      choice = Choice::kLogOut;
      open_ = false;
    }
    // A page or an app isn't quit from inside.
    if (!touch && GameButton("Quit", -1.0f)) {
      choice = Choice::kQuit;
    }
    ImGui::Spacing();
    EndPanel();
  }
  if (settings_) {
    BuildSettings(settings, reset_hotbar);
  }
  return choice;
}

void Menu::BuildSettings(Settings& settings, bool* reset_hotbar) {
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2.0f, display.y / 2.0f},
                          ImGuiCond_Appearing, {0.5f, 0.5f});
  ImGui::SetNextWindowSize(Ui(ImVec2{700.0f, 470.0f}), ImGuiCond_Appearing);
  ImGui::SetNextWindowSizeConstraints(Ui(ImVec2{600.0f, 360.0f}),
                                      Ui(ImVec2{1100.0f, 900.0f}));
  BeginPanel("Settings", &settings_, ImGuiWindowFlags_NoSavedSettings);

  struct Tab {
    Page page;
    const char* icon;
    const char* name;
  };
  constexpr std::array<Tab, 4> kPages = {{
      {Page::kInterface, ICON_FA_TABLE_COLUMNS, N_("Interface")},
      {Page::kSound, ICON_FA_VOLUME_HIGH, N_("Sound")},
      {Page::kGraphics, ICON_FA_DISPLAY, N_("Graphics")},
      {Page::kKeys, ICON_FA_KEYBOARD, N_("Keys")},
  }};
  ImGui::BeginChild("Pages", {Ui(170.0f), 0.0f});
  for (const auto& [page, icon, name] : kPages) {
    const std::string id = absl::StrCat("###", name);
    if (SideTab(id.c_str(), icon, Tr(name), page_ == page)) {
      page_ = page;
    }
  }
  ImGui::EndChild();
  DrawUpright(ImGui::GetWindowDrawList(),
              {ImGui::GetItemRectMax().x + Ui(8.0f), ImGui::GetItemRectMin().y},
              ImGui::GetItemRectSize().y);
  ImGui::SameLine(0.0f, Ui(16.0f));
  ImGui::BeginChild("Page");
  ImGui::PushItemWidth(Ui(260.0f));
  switch (page_) {
    case Page::kInterface: {
      ImGui::SeparatorText(Tr("Interface"));
      const auto chosen =
          std::ranges::find(kLanguages, settings.ui.language, &Language::code);
      if (ImGui::BeginCombo(TrLabel("Language"),
                            chosen != kLanguages.end()
                                ? chosen->name
                                : settings.ui.language.c_str())) {
        for (const Language& language : kLanguages) {
          if (ImGui::Selectable(language.name,
                                settings.ui.language == language.code)) {
            settings.ui.language = language.code;
          }
        }
        ImGui::EndCombo();
      }
      BuildLook(settings.ui.look);
      if (!ImGui::IsAnyItemActive() || scale_ == 0.0f) {
        scale_ = settings.ui.scale;
      }
      int percent = static_cast<int>(std::lround(scale_ * 100.0f));
      if (GameSlider(TrLabel("Size"), &percent, 75, 150, "%d%%")) {
        scale_ = static_cast<float>(percent) / 100.0f;
      }
      if (ImGui::IsItemDeactivatedAfterEdit()) {
        settings.ui.scale = scale_;
      }
      ImGui::TextDisabled(
          "%s", Tr("On top of its size for your screen, which grows with it."));
      ImGui::Spacing();
      ImGui::Checkbox(TrLabel("Show the minimap"), &settings.ui.minimap);
      ImGui::BeginDisabled(!settings.ui.minimap);
      ImGui::Checkbox(TrLabel("Turn the minimap with the camera"),
                      &settings.ui.minimap_turns);
      ImGui::EndDisabled();
      if (!TouchScreen()) {
        ImGui::Checkbox(TrLabel("Show events in a window of their own"),
                        &settings.ui.events);
      }
      ImGui::Checkbox(TrLabel("Show speech bubbles over heads"),
                      &settings.ui.bubbles);
      ImGui::Checkbox(TrLabel("Show when chat lines were said"),
                      &settings.ui.chat_times);
      ImGui::Spacing();
      if (GameButton("Put the hotbar back in order")) {
        settings.ui.hotbar.clear();
        *reset_hotbar = true;
      }
      ImGui::TextDisabled("%s", Tr("Drag a skill onto another to swap them."));

      ImGui::SeparatorText(Tr("Names over heads"));
      ImGui::TextDisabled(
          "%s", Tr("Each shows while you point at it, or it's picked."));
      if (looks::Woodcut()) {
        ImGui::TextDisabled(
            "%s", Tr("The woodcut also names your party and those near you."));
      }
      ImGui::TextDisabled("%s", Tr("Always show them over:"));
      NameplateSettings& plates = settings.ui.nameplates;
      ImGui::Checkbox(TrLabel("Monsters"), &plates.monsters);
      ImGui::SameLine(Ui(150.0f));
      ImGui::Checkbox(TrLabel("Other players"), &plates.players);
      ImGui::Checkbox(TrLabel("NPCs"), &plates.npcs);
      ImGui::SameLine(Ui(150.0f));
      ImGui::Checkbox(TrLabel("You"), &plates.yours);
      ImGui::TextDisabled("%s", Tr("With them:"));
      ImGui::Checkbox(TrLabel("Health"), &plates.health);
      ImGui::SameLine(Ui(150.0f));
      ImGui::Checkbox(TrLabel("Levels"), &plates.levels);
      ImGui::Checkbox(TrLabel("Guilds"), &plates.guilds);
      break;
    }
    case Page::kSound:
      ImGui::SeparatorText(Tr("Sound"));
      SliderPercent(TrLabel("Volume"), settings.sound.master);
      SliderPercent(TrLabel("Music"), settings.sound.music);
      SliderPercent(TrLabel("Effects"), settings.sound.effects);
      ImGui::Checkbox(TrLabel("Mute"), &settings.sound.muted);
      break;
    case Page::kGraphics:
      ImGui::SeparatorText(Tr("Graphics"));
      ImGui::Checkbox(TrLabel("Bloom"), &settings.graphics.bloom);
      ImGui::Checkbox(TrLabel("Shadows"), &settings.graphics.shadows);
      ImGui::Checkbox(TrLabel("Light shafts"), &settings.graphics.light_shafts);
      ImGui::Checkbox(TrLabel("Soft light"), &settings.graphics.soft_light);
      ImGui::Checkbox(TrLabel("Reflections"), &settings.graphics.reflections);
      ImGui::Checkbox(TrLabel("Anti-aliasing"), &settings.graphics.antialias);
      BuildGrass(settings.graphics.grass);
      SliderPercent(TrLabel("Heavy blows"), settings.graphics.heavy_blows);
      ImGui::SeparatorText(
          absl::StrCat(ICON_FA_CLOUD_SUN "  ", Tr("Sky")).c_str());
      ImGui::Checkbox(TrLabel("Weather"), &settings.graphics.weather);
      ImGui::Checkbox(TrLabel("Day and night"), &settings.graphics.day_night);
      break;
    case Page::kKeys:
      ImGui::SeparatorText(Tr("Keys"));
      BuildKeys();
      break;
  }
  ImGui::PopItemWidth();
  ImGui::EndChild();
  EndPanel();
}

void Menu::BuildButtons(const OpenWindows& windows, const Box& place) {
  const float room = Ui(kRimRoom);
  ImGui::SetNextWindowPos({place.max.x, place.max.y}, ImGuiCond_Always,
                          {1.0f, 1.0f});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {room, room});
  // The woodcut's seven come closer where there's less room.
  const float gap =
      looks::Drawn() && !TouchScreen()
          ? (place.max.x - place.min.x - 2.0f * room - 14.0f * Ui(kRound)) /
                6.0f
          : Ui(10.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, Ui(10.0f)});
  ImGui::Begin("Buttons", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
                   ImGuiWindowFlags_AlwaysAutoResize |
                   ImGuiWindowFlags_NoFocusOnAppearing |
                   ImGuiWindowFlags_NoSavedSettings);
  const bool touch = TouchScreen();
  const auto button = [](const char* id, const char* icon, bool* open,
                         const char* tip) {
    if (BarButton(id, icon, *open, tip)) {
      *open = !*open;
    }
    ImGui::SameLine();
  };
  button("##bag", ICON_FA_BAG_SHOPPING, windows.bag, N_("Bag (I)"));
  if (!touch) {
    button("##quests", ICON_FA_SCROLL, windows.quests, N_("Quests (T)"));
    // In the present look, the portrait opens it.
    if (looks::Drawn()) {
      button("##character", ICON_FA_USER, windows.character,
             N_("Character (C)"));
    }
    button("##guild", ICON_FA_SHIELD_HALVED, windows.guild, N_("Guild (G)"));
    button("##skills", ICON_FA_BOOK_OPEN, windows.skills, N_("Skills (P)"));
    button("##crafting", ICON_FA_HAMMER, windows.crafting, N_("Crafting (K)"));
  }
  if (BarButton("##menu", ICON_FA_BARS, open_ || settings_, "Menu (Escape)")) {
    open_ = !open_;
  }
  FadeWhenLeftAlone();
  ImGui::End();
  ImGui::PopStyleVar(2);
}

void Menu::BuildTouchButtons(bool* bag, bool* menu, const Box& place) {
  ImGui::SetNextWindowPos({place.max.x, place.min.y}, ImGuiCond_Always,
                          {1.0f, 0.0f});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {Ui(10.0f), 0.0f});
  ImGui::Begin("Buttons", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
                   ImGuiWindowFlags_AlwaysAutoResize |
                   ImGuiWindowFlags_NoFocusOnAppearing |
                   ImGuiWindowFlags_NoSavedSettings);
  if (DrawnButton("##bag", *bag, N_("Bag (I)"))) {
    *bag = !*bag;
  }
  ImGui::SameLine();
  if (DrawnButton("##menu", *menu, N_("Menu (Escape)"))) {
    *menu = !*menu;
  }
  ImGui::End();
  ImGui::PopStyleVar(2);
}

}  // namespace nanommo
