#include "client/ui/guild_window.h"

#include <algorithm>
#include <cstdint>
#include <ctime>
#include <deque>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include <imgui.h>
#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/translations.h"
#include "client/ui/theme.h"
#include "common/protocol/messages.h"

namespace nanommo {

namespace {

// Seconds. Match the lifetimes on the server.
constexpr double kInvitationLife = 60.0;
constexpr int64_t kWarAskLife = 60;
// Minutes, as Guilds::kWarLength on the server.
constexpr int kWarMinutes = 30;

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

const char* ResultOf(const protocol::GuildWar& war) {
  if (war.kills() == war.enemy_kills()) {
    // Translators: Neither side won.
    return Tr("guild war", "Draw");
  }
  return war.kills() > war.enemy_kills() ? Tr("Victory") : Tr("Defeat");
}

std::optional<uint32_t> TypedGold(std::string_view text) {
  uint32_t gold = 0;
  if (text.size() > 9 || !absl::SimpleAtoi(text, &gold) || gold == 0) {
    return std::nullopt;
  }
  return gold;
}

uint32_t WarClock::Left(const protocol::GuildWar& war, double now) {
  if (war.left() != told_) {
    told_ = war.left();
    told_at_ = now;
  }
  const auto since = static_cast<uint32_t>(std::max(0.0, now - told_at_));
  return told_ > since ? told_ - since : 0;
}

const protocol::Chat* WarAsk(const std::deque<protocol::Chat>& chat,
                             const protocol::Guild& yours, int64_t now) {
  if (yours.rank() != protocol::RANK_LEADER || !yours.war().enemy().empty()) {
    return nullptr;
  }
  for (auto line = chat.rbegin();
       line != chat.rend() && now - line->at() < kWarAskLife; ++line) {
    if (!AsksToWar(*line).empty()) {
      return &*line;
    }
  }
  return nullptr;
}

void GuildWindow::Invited(protocol::GuildInvite invite) {
  invite_ = std::move(invite);
  invited_at_ = ImGui::GetTime();
}

uint32_t GuildWindow::WarLeft(const protocol::GuildWar& war) {
  return war_clock_.Left(war, ImGui::GetTime());
}

std::optional<protocol::GuildAction> GuildWindow::BuildDisband(
    const protocol::Guild& yours) {
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2.0f, display.y * 0.42f},
                          ImGuiCond_Always, {0.5f, 0.5f});
  bool open = true;
  std::optional<protocol::GuildAction> action;
  BeginPanel("Disband?", &open,
             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoSavedSettings);
  ImGui::TextUnformatted(
      absl::Substitute(Tr("Disband $0, for everyone in it, for good?"),
                       yours.name())
          .c_str());
  if (const uint32_t gold = yours.bank().gold(); gold > 0) {
    ImGui::TextUnformatted(
        absl::Substitute(TrN("The $0 aureus in its bank goes to you.",
                             "The $0 aurei in its bank go to you.", gold),
                         gold)
            .c_str());
  }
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

std::optional<protocol::GuildAction> GuildWindow::BuildWarQuestion(
    const std::deque<protocol::Chat>& chat, const protocol::Guild& yours) {
  const protocol::Chat* ask = WarAsk(chat, yours, std::time(nullptr));
  if (ask == nullptr || ask->at() == war_answered_) {
    return std::nullopt;
  }
  const std::string enemy = AsksToWar(*ask);
  const ImVec2 display = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({display.x / 2.0f, display.y * 0.3f},
                          ImGuiCond_Always, {0.5f, 0.5f});
  bool open = true;
  std::optional<protocol::GuildAction> action;
  BeginPanel("Go to war?", &open,
             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoSavedSettings);
  ImGui::TextUnformatted(
      absl::Substitute(Tr("$0 asks your guild to a war of $1 minutes."), enemy,
                       kWarMinutes)
          .c_str());
  ImGui::Spacing();
  if (GameButton("To war", Ui(150.0f), true)) {
    action.emplace().set_war(enemy);
    open = false;
  }
  ImGui::SameLine();
  if (GameButton("Not now", Ui(150.0f))) {
    open = false;
  }
  EndPanel();
  if (!open) {
    war_answered_ = ask->at();
  }
  return action;
}

}  // namespace nanommo
