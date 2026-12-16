#include "client/ui/herald_window.h"

#include <imgui.h>
#include <raylib.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// The server sends nobody there with a minute or less left.
constexpr uint32_t kLastMinute = 60;

constexpr float kLeave = 6.0f;

}  // namespace

void HeraldWindow::Open(uint32_t npc, std::string name, uint32_t faction) {
  npc_ = npc;
  name_ = std::move(name);
  faction_ = faction;
  asking_ = false;
}

void HeraldWindow::Close() {
  npc_.reset();
  asking_ = false;
}

std::optional<protocol::Input> HeraldWindow::Build(
    const std::vector<Figure>& figures, const protocol::Battle& battle,
    int64_t now) {
  const auto theirs = factions_.find(faction_);
  if (!npc_ || theirs == factions_.end()) {
    return std::nullopt;
  }
  const auto you = std::ranges::find_if(figures, &Figure::you);
  if (WalkedAway(figures, *npc_, kLeave)) {
    Close();
    return std::nullopt;
  }
  const auto yours =
      factions_.find(you != figures.end() ? you->faction : uint32_t{0});
  const char* faction = NameOf(theirs->second);
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2, display.y * 0.7f},
                          ImGuiCond_Appearing, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({Ui(380.0f), 0.0f});
  bool open = true;
  BeginPanel(name_.c_str(), &open,
             ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings);
  // The faction's name, in its colour, as it goes by its players' names.
  const Color color = GetColor(theirs->second.color());
  ImGui::PushFont(GetFonts().title, 22.0f);
  ImGui::TextColored(
      ImGui::ColorConvertU32ToFloat4(IM_COL32(color.r, color.g, color.b, 255)),
      "%s", faction);
  ImGui::PopFont();
  ImGui::Separator();
  std::optional<protocol::Input> asked;
  if (yours == theirs && battle.lobby() > kLastMinute) {
    const uint32_t minutes = (battle.lobby() + 59) / 60;
    ImGui::TextWrapped(
        "%s",
        absl::Substitute(
            TrN("The lobbies of Campus Martius are open for $0 more minute.",
                "The lobbies of Campus Martius are open for $0 more minutes.",
                minutes),
            minutes)
            .c_str());
    if (GameButton("To Campus Martius", -1.0f, true)) {
      asked.emplace().set_march(*npc_);
      open = false;
    }
  } else if (yours == theirs && battle.lobby() > 0) {
    ImGui::TextWrapped(
        "%s", Tr("The lobbies of Campus Martius close in under a minute."));
  } else if (yours == theirs && battle.has_lobby() && battle.left() > 0) {
    ImGui::TextWrapped(
        "%s",
        absl::Substitute(Tr("The fight in Campus Martius has started, and I "
                            "send nobody there until it opens again at $0 "
                            "UTC."),
                         Clock(NextOpening(campus_, now + battle.left())))
            .c_str());
  } else if (yours == theirs && battle.left() > kLastMinute) {
    // Their own go to Campus Martius while it's open, with over a minute left,
    // as the server has it.
    const uint32_t minutes = (battle.left() + 59) / 60;
    ImGui::TextWrapped(
        "%s", absl::Substitute(
                  TrN("Campus Martius is open for $0 more minute.",
                      "Campus Martius is open for $0 more minutes.", minutes),
                  minutes)
                  .c_str());
    if (GameButton("To Campus Martius", -1.0f, true)) {
      asked.emplace().set_march(*npc_);
      open = false;
    }
  } else if (yours == theirs && battle.left() > 0) {
    ImGui::TextWrapped("%s", Tr("Campus Martius closes in under a minute."));
  } else if (yours == theirs) {
    ImGui::TextWrapped(
        "%s", absl::Substitute(Tr("Campus Martius opens every day at $0 UTC."),
                               Clock(NextOpening(campus_, now)))
                  .c_str());
  } else if (yours != factions_.end()) {
    // Another, which is for good.
    ImGui::TextWrapped("%s", absl::Substitute(Tr("You're sworn to $0 already."),
                                              NameOf(yours->second))
                                 .c_str());
  } else if (!asking_) {
    ImGui::TextWrapped(
        "%s",
        absl::Substitute(Tr("Swear to $0, and its colour goes by your name, "
                            "for everyone to see."),
                         faction)
            .c_str());
    if (GameButton("Enlist", -1.0f, true)) {
      asking_ = true;
    }
  } else {
    ImGui::TextWrapped(
        "%s", absl::Substitute(Tr("It's for good: there's no leaving $0, nor "
                                  "swearing to another."),
                               faction)
                  .c_str());
    if (GameButton("Swear", Ui(170.0f), true)) {
      asked.emplace().set_enlist(*npc_);
      open = false;
    }
    ImGui::SameLine();
    if (GameButton("Not now", Ui(170.0f))) {
      open = false;
    }
  }
  EndPanel();
  if (!open) {
    Close();
  }
  return asked;
}

std::string Clock(int64_t unix_seconds) {
  constexpr int64_t kDay = 24 * 60 * 60;
  const int64_t into = (unix_seconds % kDay + kDay) % kDay;
  return absl::StrCat(absl::Dec(into / 3600, absl::kZeroPad2), ":",
                      absl::Dec(into % 3600 / 60, absl::kZeroPad2));
}

}  // namespace nanommo
