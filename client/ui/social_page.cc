// BuildPage() of PartyWindow and GuildWindow, which share a tab.

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"

#include "client/i18n/translations.h"
#include "client/platform/text_field.h"
#include "client/ui/game_menu.h"
#include "client/ui/guild_window.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/hand.h"
#include "client/ui/party_window.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

float Head(const MenuPage& page) { return Ui(page.small ? 30.0f : 46.0f); }

bool Asks(const char* id, const char* hint, std::span<char> text,
          const char* button, ImVec2 at, float wide) {
  ImGui::SetCursorScreenPos(at);
  ImGui::SetNextItemWidth(wide);
  const bool entered =
      TextField(id, hint, text, ImGuiInputTextFlags_EnterReturnsTrue);
  const bool some = text[0] != '\0';
  ImGui::SetCursorScreenPos({at.x, at.y + Ui(44.0f)});
  return (GameButton(button, wide, false, some) || entered) && some;
}

}  // namespace

std::optional<protocol::PartyAction> PartyWindow::BuildPage(
    const MenuPage& page, const protocol::Party& party) {
  const Fonts& fonts = GetFonts();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const float left = page.min.x;
  const float wide = page.wide();
  std::optional<protocol::PartyAction> action;
  float y = page.min.y;
  y += looks::Say(draw, fonts.title, Head(page), {left, y}, looks::kChalk,
                  Tr("Party")) +
       Ui(page.small ? 6.0f : 18.0f);
  if (party.members().empty()) {
    y +=
        looks::Say(draw, fonts.text, Ui(19.0f), {left, y}, looks::kAsh,
                   Tr("You're in no party. Asking someone starts one."), wide) +
        Ui(18.0f);
  }
  const float row = Ui(page.small ? 40.0f : 54.0f);
  const float foot = page.max.y - Ui(page.small ? 90.0f : 150.0f);
  ImGui::SetCursorScreenPos({left, y});
  const float tall =
      std::clamp(static_cast<float>(party.members_size()) * row + Ui(14.0f),
                 1.0f, std::max(foot - y, row));
  ImGui::BeginChild("##party", {wide, tall}, ImGuiChildFlags_None,
                    ImGuiWindowFlags_NoScrollbar);
  ImDrawList* inner = ImGui::GetWindowDrawList();
  ImVec2 at = ImGui::GetCursorScreenPos();
  bool first = true;
  for (const protocol::PartyMember& member : party.members()) {
    const float share = member.max_health() > 0
                            ? static_cast<float>(member.health()) /
                                  static_cast<float>(member.max_health())
                            : 0.0f;
    const ImU32 tone = share <= 0.0f ? looks::kDust : looks::kChalk;
    const float name = looks::Extent(fonts.bold, Ui(21.0f), member.name()).x;
    looks::Say(inner, fonts.bold, Ui(21.0f), at, tone, member.name());
    looks::Say(inner, fonts.text, Ui(16.0f),
               {at.x + name + Ui(12.0f), at.y + Ui(5.0f)}, looks::kAsh,
               first ? absl::Substitute(Tr("Level $0, leads"), member.level())
                     : absl::Substitute(Tr("Level $0"), member.level()));
    looks::SayRight(inner, fonts.text, Ui(16.0f),
                    {at.x + wide - Ui(14.0f), at.y + Ui(5.0f)}, looks::kAsh,
                    absl::StrCat(member.health(), " / ", member.max_health()));
    looks::Level(inner, {at.x, at.y + Ui(31.0f)},
                 {at.x + wide - Ui(14.0f), at.y + Ui(34.0f)}, share,
                 share < 0.4f ? looks::kVermilion : tone);
    at.y += row;
    first = false;
  }
  ImGui::SetCursorScreenPos(at);
  ImGui::Dummy({1.0f, 1.0f});
  looks::ShowMore();
  ImGui::EndChild();
  y += tall + Ui(12.0f);
  if (Asks("##asked", Tr("Someone playing here"), asked_,
           N_("Ask them to join"), {left, y}, std::min(wide, Ui(300.0f)))) {
    action.emplace().set_invite(asked_.data());
    asked_.fill('\0');
  }
  if (!party.members().empty()) {
    ImGui::SetCursorScreenPos({left, y + Ui(96.0f)});
    if (GameButton("Leave the party", std::min(wide, Ui(300.0f)))) {
      action.emplace().set_leave(true);
    }
  }
  return action;
}

std::optional<protocol::GuildAction> GuildWindow::BuildPage(
    const MenuPage& page, const protocol::Guild& yours, uint32_t you) {
  const Fonts& fonts = GetFonts();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  std::optional<protocol::GuildAction> action;
  const float left = page.min.x;
  const float field = Ui(300.0f);
  float y = page.min.y;
  if (yours.name().empty()) {
    y += looks::Say(draw, fonts.title, Head(page), {left, y}, looks::kChalk,
                    Tr("Guild")) +
         Ui(page.small ? 6.0f : 18.0f);
    y += looks::Say(draw, fonts.text, Ui(19.0f), {left, y}, looks::kAsh,
                    absl::StrCat(Tr("You're in no guild. Found one with a name "
                                    "of 3 to 24 letters.")),
                    page.wide()) +
         Ui(18.0f);
    if (Asks("##name", Tr("Its name"), name_, N_("Found the guild"), {left, y},
             field)) {
      action.emplace().set_create(name_.data());
    }
    return action;
  }
  y += looks::Say(draw, fonts.title, Head(page), {left, y}, looks::kChalk,
                  yours.name());
  const auto online = std::ranges::count_if(
      yours.members(),
      [](const protocol::GuildMember& member) { return member.online(); });
  y +=
      looks::Say(draw, fonts.text, Ui(18.0f), {left, y + Ui(2.0f)}, looks::kAsh,
                 absl::StrCat(RankName(yours.rank()), ", ",
                              absl::Substitute(Tr("$0 of $1 playing now."),
                                               online, yours.members_size()))) +
      Ui(page.small ? 8.0f : 20.0f);
  if (yours.has_war()) {
    const protocol::GuildWar& war = yours.war();
    const auto since = static_cast<uint32_t>(ImGui::GetTime() - war_news_at_);
    y += looks::Say(draw, fonts.bold, Ui(21.0f), {left, y}, looks::kVermilion,
                    absl::Substitute(Tr("At war with $0"), war.enemy()));
    y += looks::Say(
             draw, fonts.text, Ui(18.0f), {left, y}, looks::kChalk,
             absl::StrCat(
                 absl::Substitute(Tr("Kills: $0 to $1"), war.kills(),
                                  war.enemy_kills()),
                 "    ",
                 absl::Substitute(
                     Tr("$0 left"),
                     TimeLeft(war.left() > since ? war.left() - since : 0)))) +
         Ui(18.0f);
  }
  const bool leads = yours.rank() == protocol::RANK_LEADER;
  const bool asks = yours.rank() != protocol::RANK_MEMBER;
  const float foot = page.max.y - Ui(asks ? 100.0f : 54.0f);
  const float row = Ui(page.small ? 32.0f : 38.0f);
  ImGui::SetCursorScreenPos({left, y});
  ImGui::BeginChild("##roster", {page.wide(), std::max(foot - y, row)},
                    ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
  ImDrawList* inner = ImGui::GetWindowDrawList();
  ImVec2 at = ImGui::GetCursorScreenPos();
  const float wide = page.wide() - Ui(16.0f);
  for (const protocol::GuildMember& member : yours.members()) {
    const bool lower = member.id() != you && yours.rank() > member.rank();
    ImGui::PushID(static_cast<int>(member.id()));
    ImGui::SetCursorScreenPos(at);
    const bool clicked = ImGui::InvisibleButton("##member", {wide, row});
    const bool hovered = ImGui::IsItemHovered();
    if (lower && (clicked || ImGui::IsItemClicked(ImGuiMouseButton_Right))) {
      ImGui::OpenPopup("Member");
    }
    if (lower && hovered) {
      ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    const ImU32 tone = member.online() ? looks::kChalk : looks::kDust;
    looks::Say(inner, member.online() ? fonts.bold : fonts.text, Ui(19.0f),
               {at.x, at.y + Ui(6.0f)}, tone, member.name());
    looks::Say(
        inner, fonts.text, Ui(17.0f), {at.x + wide * 0.5f, at.y + Ui(7.0f)},
        member.online() ? looks::kAsh : looks::kDust, RankName(member.rank()));
    looks::SayRight(inner, fonts.text, Ui(17.0f),
                    {at.x + wide, at.y + Ui(7.0f)},
                    member.online() ? looks::kAsh : looks::kDust,
                    absl::Substitute(Tr("Level $0"), member.level()));
    looks::Hairline(inner, {at.x, at.y + row - Ui(1.0f)},
                    {at.x + wide, at.y + row - Ui(1.0f)},
                    Faded(looks::kChalk, 0.14f));
    if (ImGui::BeginPopup("Member")) {
      if (leads && member.rank() == protocol::RANK_MEMBER &&
          ImGui::MenuItem(TrLabel("Make an officer"))) {
        action.emplace().set_promote(member.id());
      }
      if (leads && member.rank() == protocol::RANK_OFFICER &&
          ImGui::MenuItem(TrLabel("Make a member"))) {
        action.emplace().set_demote(member.id());
      }
      if (ImGui::MenuItem(TrLabel("Remove from the guild"))) {
        action.emplace().set_kick(member.id());
      }
      ImGui::EndPopup();
    }
    ImGui::PopID();
    at.y += row;
  }
  ImGui::SetCursorScreenPos(at);
  ImGui::Dummy({1.0f, 1.0f});
  looks::ShowMore();
  ImGui::EndChild();
  y = foot + Ui(12.0f);
  if (asks && Asks("##player", Tr("Someone playing here"), player_,
                   N_("Ask them in"), {left, y}, field)) {
    action.emplace().set_invite(player_.data());
    player_.fill('\0');
  }
  const float button = Ui(210.0f);
  ImGui::SetCursorScreenPos(
      {page.max.x - button, page.max.y - Ui(kButtonHeight)});
  if (GameButton("Leave the guild", button)) {
    action.emplace().set_leave(true);
  }
  if (leads) {
    ImGui::SetCursorScreenPos({page.max.x - 2.0f * button - Ui(16.0f),
                               page.max.y - Ui(kButtonHeight)});
    if (GameButton("Disband the guild", button)) {
      disbanding_ = true;
    }
  }
  if (disbanding_) {
    if (std::optional<protocol::GuildAction> disband =
            BuildDisband(yours.name())) {
      action = std::move(disband);
    }
  }
  return action;
}

}  // namespace nanommo
