#include "client/ui/herald_window.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// Seconds. The server admits no players this late in the lobby or the battle.
constexpr uint32_t kLastMinute = 60;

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
    const Company& company, const protocol::Battle& battle, int64_t now) {
  const auto theirs = factions_.find(faction_);
  if (!npc_ || theirs == factions_.end()) {
    return std::nullopt;
  }
  const auto you = std::ranges::find_if(company.figures, &Figure::you);
  if (WalkedAway(company, *npc_)) {
    Close();
    return std::nullopt;
  }
  const auto yours =
      factions_.find(you != company.figures.end() ? you->faction : uint32_t{0});
  const char* faction = NameOf(theirs->second);
  bool open = true;
  BeginMeeting(company, *npc_, name_, Ui(380.0f), &open);
  const Color color = GetColor(theirs->second.color());
  const ImU32 theirs_in = IM_COL32(color.r, color.g, color.b, 255);
  ImGui::PushFont(GetFonts().title, 28.0f);
  const ImVec2 at = ImGui::GetCursorScreenPos();
  looks::Block(ImGui::GetWindowDrawList(), {at.x, at.y + Ui(4.0f)},
               {at.x + Ui(10.0f), at.y + ImGui::GetTextLineHeight()}, 570,
               theirs_in);
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + Ui(18.0f));
  ImGui::TextUnformatted(faction);
  ImGui::PopFont();
  ImGui::Separator();
  std::optional<protocol::Input> asked;
  if (yours == theirs && battle.lobby() > kLastMinute) {
    const uint32_t minutes = (battle.lobby() + 59) / 60;
    SpokenText(absl::Substitute(
        TrN("The lobbies of Campus Martius are open for $0 more minute.",
            "The lobbies of Campus Martius are open for $0 more minutes.",
            minutes),
        minutes));
    if (GameButton("To Campus Martius", -1.0f, true)) {
      asked.emplace().set_march(*npc_);
      open = false;
    }
  } else if (yours == theirs && battle.lobby() > 0) {
    SpokenText(Tr("The lobbies of Campus Martius close in under a minute."));
  } else if (yours == theirs && battle.left() > kLastMinute) {
    const uint32_t minutes = (battle.left() + 59) / 60;
    SpokenText(absl::Substitute(
        TrN("Campus Martius is open for $0 more minute.",
            "Campus Martius is open for $0 more minutes.", minutes),
        minutes));
    if (GameButton("To Campus Martius", -1.0f, true)) {
      asked.emplace().set_march(*npc_);
      open = false;
    }
  } else if (yours == theirs && battle.left() > 0) {
    SpokenText(Tr("Campus Martius closes in under a minute."));
  } else if (yours == theirs) {
    SpokenText(absl::Substitute(Tr("Campus Martius opens every day at $0 UTC."),
                                Clock(NextOpening(campus_, now))));
  } else if (yours != factions_.end()) {
    SpokenText(absl::Substitute(Tr("You're sworn to $0 already."),
                                NameOf(yours->second)));
  } else if (!asking_) {
    SpokenText(
        absl::Substitute(Tr("Swear to $0, and the faction's color goes by your "
                            "name, for everyone to see."),
                         faction));
    if (GameButton("Enlist", -1.0f, true)) {
      asking_ = true;
    }
  } else {
    SpokenText(absl::Substitute(Tr("It's for good: there's no leaving $0, nor "
                                   "swearing to another."),
                                faction));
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
