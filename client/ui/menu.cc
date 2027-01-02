#include "client/ui/menu.h"

#include <array>
#include <span>
#include <string_view>

#include <imgui.h>

#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/platform/gamepad.h"
#include "client/platform/key_table.h"
#include "client/ui/looks/fight.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// The actions in their order, then what no key can change.
constexpr std::array kKeys = std::to_array<KeyLine>({
    {Action::kWalkAhead, N_("Walk ahead, and dash on a double tap")},
    {Action::kWalkBack, N_("Walk backwards, or with a run turn round")},
    {Action::kWalkLeft, N_("Walk to the left")},
    {Action::kWalkRight, N_("Walk to the right")},
    {Action::kRun, N_("Run")},
    {Action::kJump, N_("Jump, and rise in deep water or on wings")},
    {Action::kDash, N_("Dash, dive in deep water, and sink on wings")},
    {Action::kNextTarget,
     N_("Pick the nearest monster, and the next one with each press")},
    {Action::kUse,
     N_("Talk, pick up, harvest, sit down, and go through a gate")},
    {Action::kDrink, N_("Drink a healing potion")},
    {Action::kSlot1, N_("Hotbar, slot 1")},
    {Action::kSlot2, N_("Hotbar, slot 2")},
    {Action::kSlot3, N_("Hotbar, slot 3")},
    {Action::kSlot4, N_("Hotbar, slot 4")},
    {Action::kSlot5, N_("Hotbar, slot 5")},
    {Action::kSlot6, N_("Hotbar, slot 6")},
    {Action::kSlot7, N_("Hotbar, slot 7")},
    {Action::kSlot8, N_("Hotbar, slot 8")},
    {Action::kSlot9, N_("Hotbar, slot 9")},
    {Action::kSlot10, N_("Hotbar, slot 10")},
    {Action::kTurnLeft, N_("Turn the camera to the left")},
    {Action::kTurnRight, N_("Turn the camera to the right")},
    {Action::kTiltUp, N_("Raise the camera")},
    {Action::kTiltDown, N_("Lower the camera")},
    {Action::kCharacter, N_("Your character")},
    {Action::kBag, N_("Your bag")},
    {Action::kSkills, N_("Your skills")},
    {Action::kQuests, N_("Your quests")},
    {Action::kMap, N_("The map")},
    {Action::kCrafting, N_("Crafting")},
    {Action::kParty, N_("Your party")},
    {Action::kGuild, N_("Your guild")},
    {Action::kFriends, N_("Your friends")},
    {Action::kMount, N_("Get on your mount, or off it")},
    {Action::kHelp, N_("Help")},
    {Action::kSettings, N_("Settings")},
    {Action::kPhoto, N_("Photo mode, the world without the interface")},
    {Action::kNumbers, N_("Stats for nerds, and the world as its wires")},
    {N_("Shift with a key of the hotbar"), N_("The skills of its second row")},
    {N_("Click a monster"), N_("Pick it, and swing at it in reach")},
    {N_("Double-click the ground"), N_("Walk there")},
    {N_("Click someone"), N_("Talk, learn or take a quest")},
    {N_("Click something on the ground"), N_("Pick it up")},
    {N_("Click the magic of a gate"), N_("Go through it")},
    {N_("Drag the ground, or with the right button"), N_("Turn the camera")},
    {N_("The arrows"), N_("Turn the camera")},
    {N_("Mouse wheel"), N_("Zoom in and out")},
    {"F11", N_("Full screen")},
    {N_("Cmd or Ctrl with 1 to 9, in the menu"), N_("Its tabs, from the top")},
    {N_("Tab, held"), N_("The map")},
    {N_("Enter"), N_("Chat")},
    {N_("Enter, then /g and a space"), N_("Talk to your guild")},
    {N_("Escape"), N_("This menu, and closing what's open")},
    {N_("Drag an item out of the bag"), N_("Throw it away")},
});

constexpr std::array kTouch = std::to_array<KeyLine>({
    {N_("The stick, bottom left"), N_("Walk, and pushed far, run")},
    {N_("The stick, a little toward you"), N_("Walk backwards")},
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
});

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
  return TouchScreen() && !PlayersPad().in_use()
             ? std::span<const KeyLine>(kTouch)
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
