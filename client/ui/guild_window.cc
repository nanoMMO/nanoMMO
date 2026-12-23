#include "client/ui/guild_window.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/translations.h"
#include "client/platform/text_field.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// Seconds. Matches the lifetime of an invitation on the server.
constexpr double kInvitationLife = 60.0;

}  // namespace

const char* RankName(protocol::Rank rank) {
  switch (rank) {
    case protocol::RANK_LEADER:
      return Tr("Leader");
    case protocol::RANK_OFFICER:
      return Tr("Officer");
    default:
      return Tr("Member");
  }
}

std::string TimeLeft(uint32_t seconds) {
  const uint32_t past = seconds % 60;
  return absl::StrCat(seconds / 60, past < 10 ? ":0" : ":", past);
}

void GuildWindow::Invited(protocol::GuildInvite invite) {
  invite_ = std::move(invite);
  invited_at_ = ImGui::GetTime();
}

std::optional<protocol::GuildAction> GuildWindow::BuildDisband(
    const std::string& guild) {
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2.0f, display.y * 0.42f},
                          ImGuiCond_Always, {0.5f, 0.5f});
  bool open = true;
  std::optional<protocol::GuildAction> action;
  BeginPanel("Disband?", &open,
             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoSavedSettings);
  ImGui::TextUnformatted(
      absl::Substitute(Tr("Disband $0, for everyone in it, for good?"), guild)
          .c_str());
  ImGui::Spacing();
  if (GameButton("Disband", Ui(150.0f), true)) {
    action.emplace().set_disband(true);
    open = false;
  }
  ImGui::SameLine();
  if (GameButton("Keep it", Ui(150.0f)) ||
      ImGui::IsKeyPressed(ImGuiKey_Escape)) {
    open = false;
  }
  EndPanel();
  disbanding_ = open;
  return action;
}

std::optional<protocol::GuildAction> GuildWindow::BuildQuestion() {
  if (!invite_ || ImGui::GetTime() - invited_at_ > kInvitationLife) {
    invite_.reset();
    return std::nullopt;
  }
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2.0f, display.y * 0.3f},
                          ImGuiCond_Always, {0.5f, 0.5f});
  bool open = true;
  std::optional<protocol::GuildAction> action;
  BeginPanel("Join a guild?", &open,
             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoSavedSettings);
  ImGui::TextUnformatted(absl::Substitute(Tr("$0 asks you to join $1."),
                                          invite_->from(), invite_->guild())
                             .c_str());
  ImGui::Spacing();
  if (GameButton("Join", Ui(150.0f), true)) {
    action.emplace().set_accept(true);
    open = false;
  }
  ImGui::SameLine();
  // Declining clears the invitation on the server for the next one.
  if (GameButton("Not now", Ui(150.0f))) {
    action.emplace().set_decline(true);
    open = false;
  }
  EndPanel();
  if (!open) {
    invite_.reset();
  }
  return action;
}

}  // namespace nanommo
