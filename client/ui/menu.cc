#include "client/ui/menu.h"

#include <array>
#include <span>
#include <string_view>

#include <imgui.h>

#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/ui/looks/fight.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr std::array<KeyLine, 30> kKeys = {{
    {N_("W A S D, or the arrows"), N_("Walk, and dash on a double tap")},
    {N_("Shift"), N_("Run")},
    {N_("Space"), N_("Jump, and rise in deep water or on wings")},
    {"V", N_("Dash, dive in deep water, and sink on wings")},
    {N_("1 to 9 and 0, and with Shift"),
     N_("The hotbar's two rows of skills, with Strike on 1")},
    {N_("Click a monster"), N_("Pick it, and swing at it in reach")},
    {N_("Double-click the ground"), N_("Walk there")},
    {N_("Click someone"), N_("Talk, learn or take a quest")},
    {"F", N_("Pick up what lies near you")},
    {N_("Click something on the ground"), N_("Pick it up")},
    {N_("F at a gate, or a click on its magic"), N_("Go through it")},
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
    {N_("Escape"), N_("This menu, and closing what's open")},
    {N_("Drag an item out of the bag"), N_("Throw it away")},
}};

constexpr std::array<KeyLine, 18> kTouch = {{
    {N_("The stick, bottom left"), N_("Walk, and pushed far, run")},
    {N_("Tap the ground"), N_("Walk there")},
    {N_("Tap a monster"), N_("Pick it, to fight")},
    {N_("Tap someone"), N_("Talk, learn or take a quest")},
    {N_("Tap the magic over a gate"), N_("Go through it")},
    {N_("Tap something on the ground"), N_("Pick it up")},
    {N_("Tap the target's frame"), N_("Let go of it")},
    {N_("The big button, bottom right"), N_("Swing what you hold")},
    {N_("The button over it"), N_("Jump")},
    {N_("The button left of it"), N_("Dash")},
    {N_("The other buttons round it"), N_("Skills, and the next page of them")},
    {N_("The arrows there, in deep water or on wings"), N_("Go down and up")},
    {N_("Drag across the world"), N_("Turn the camera")},
    {N_("Pinch"), N_("Zoom in and out")},
    {N_("The bag's button"), N_("Your bag")},
    {N_("The menu's button"), N_("The other windows, and the settings")},
    {N_("Tap an item twice"), N_("Use it, or wear it")},
    {N_("Hold an item"), N_("Its menu, with Split for half a stack")},
}};

constexpr float kRound = 23.0f;
constexpr float kKeyRoom = 14.0f;

bool DrawnButton(const char* id, std::string_view icon, bool on) {
  const float side = Ui(kRound) * 2.0f;
  const bool clicked = ImGui::InvisibleButton(id, {side, side + Ui(kKeyRoom)});
  looks::DrawCornerButton(ImGui::GetWindowDrawList(), ImGui::GetItemRectMin(),
                          side, icon, on, ImGui::IsItemHovered());
  return clicked;
}

}  // namespace

std::span<const KeyLine> KeyLines() {
  return TouchScreen() ? std::span<const KeyLine>(kTouch)
                       : std::span<const KeyLine>(kKeys);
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
  if (DrawnButton("##bag", "bag", *bag)) {
    *bag = !*bag;
  }
  ImGui::SameLine();
  if (DrawnButton("##menu", "settings", *menu)) {
    *menu = !*menu;
  }
  ImGui::End();
  ImGui::PopStyleVar(2);
}

}  // namespace nanommo
