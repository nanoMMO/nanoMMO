// BuildPage() of PartyWindow and GuildWindow.

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "absl/time/time.h"

#include "client/i18n/translations.h"
#include "client/ui/control.h"
#include "client/ui/game_menu.h"
#include "client/ui/guild_window.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/hand.h"
#include "client/ui/page_parts.h"
#include "client/ui/party_window.h"
#include "client/ui/players_near.h"
#include "client/ui/pop_menu.h"
#include "client/ui/text_box.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// Of a member of the party.
float RowHeight(const MenuPage& page) { return Ui(page.small ? 40.0f : 54.0f); }

// "31/12 22:40" from seconds since the epoch.
std::string DayAndTime(int64_t at) {
  return absl::FormatTime("%d/%m %H:%M", absl::FromUnixSeconds(at),
                          absl::LocalTimeZone());
}

}  // namespace

std::optional<protocol::PartyAction> PartyWindow::BuildPage(
    const MenuPage& page, const protocol::Party& party, uint32_t you,
    const std::vector<PlayerNear>& near) {
  const Fonts& fonts = GetFonts();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const float left = page.min.x;
  std::optional<protocol::PartyAction> action;
  MenuPage list = page;
  list.min.y += looks::Say(draw, fonts.title, PageHead(page), page.min,
                           looks::kChalk, Tr("Party")) +
                Ui(page.small ? 10.0f : 26.0f);
  list.max.y -= TextBoxHeight() + Ui(kButtonHeight + 34.0f);
  const bool leads = party.members().empty() || party.members(0).id() == you;
  // A large party needs the whole second column.
  if (leads && party.members_size() <= RowsIn(list)) {
    MenuPage half = {.min = list.min, .max = page.max, .small = page.small};
    if (!party.members().empty()) {
      // Above the button to leave.
      half.max.y -= Ui(kButtonHeight + 16.0f);
    }
    if (const std::optional<MenuPage> beside = SplitForPlayersNear(half)) {
      std::vector<std::string_view> members;
      members.reserve(party.members_size());
      for (const protocol::PartyMember& member : party.members()) {
        members.push_back(member.name());
      }
      if (const std::optional<std::string> name =
              near_.Build(*beside, LeaveOut(near, members),
                          N_("Ask them to join"), N_("Asked"))) {
        action.emplace().set_invite(*name);
      }
    }
  }
  float y = list.min.y;
  if (party.members().empty()) {
    y = BuildAlone(page, y);
  } else {
    y = BuildMembers(list, party) + Ui(12.0f);
    const float button = Ui(210.0f);
    ImGui::SetCursorScreenPos(
        {page.max.x - button, page.max.y - Ui(kButtonHeight)});
    if (GameButton("Leave the party", button)) {
      action.emplace().set_leave(true);
    }
  }
  if (leads && AskBox("##asked", Tr("Someone playing here"), asked_,
                      N_("Ask them to join"), {left, y}, Ui(300.0f))) {
    action.emplace().set_invite(asked_.data());
    asked_.fill('\0');
  }
  return action;
}

float PartyWindow::BuildAlone(const MenuPage& page, float y) {
  MenuPage half = page;
  SplitForPlayersNear(half);
  const ImVec2 from{page.min.x, y};
  y += looks::Say(ImGui::GetWindowDrawList(), GetFonts().text, Ui(19.0f), from,
                  looks::kAsh,
                  Tr("You're in no party. Asking someone starts one."),
                  half.wide()) +
       Ui(18.0f);
  if (page.small) {
    return y;
  }
  y += SayWithIcon("party",
                   Tr("You see the health of the others, and where they are on "
                      "the map."),
                   {from.x, y}, half.wide());
  y += SayWithIcon("skull", Tr("You share one copy of a dungeon."), {from.x, y},
                   half.wide());
  return y + Ui(12.0f);
}

int PartyWindow::RowsIn(const MenuPage& page) {
  return std::max(static_cast<int>(page.tall() / RowHeight(page)), 1);
}

float PartyWindow::BuildMembers(const MenuPage& page,
                                const protocol::Party& party) {
  const Fonts& fonts = GetFonts();
  const float row = RowHeight(page);
  const float gap = Ui(page.small ? 32.0f : 72.0f);
  // The second column starts once the first one is full.
  const int rows = std::max(std::min(party.members_size(), RowsIn(page)),
                            (party.members_size() + 1) / 2);
  const float tall =
      std::min(static_cast<float>(rows) * row + Ui(14.0f), page.tall());
  const float wide = (page.wide() - gap) / 2.0f - Ui(8.0f);
  ImGui::SetCursorScreenPos(page.min);
  ImGui::BeginChild("##party", {page.wide(), tall},
                    ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const ImVec2 from = ImGui::GetCursorScreenPos();
  for (int i = 0; i < party.members_size(); ++i) {
    const protocol::PartyMember& member = party.members(i);
    const int column = i / rows;
    const ImVec2 at{from.x + static_cast<float>(column) * (wide + gap),
                    from.y + static_cast<float>(i % rows) * row};
    const float share = member.max_health() > 0
                            ? static_cast<float>(member.health()) /
                                  static_cast<float>(member.max_health())
                            : 0.0f;
    const ImU32 tone = share <= 0.0f ? looks::kDust : looks::kChalk;
    const float name = looks::Extent(fonts.bold, Ui(21.0f), member.name()).x;
    looks::Say(draw, fonts.bold, Ui(21.0f), at, tone, member.name());
    looks::Say(draw, fonts.text, Ui(16.0f),
               {at.x + name + Ui(12.0f), at.y + Ui(5.0f)}, looks::kAsh,
               absl::Substitute(i == 0 ? Tr("Level $0, leads") : Tr("Level $0"),
                                member.level()));
    looks::SayRight(draw, fonts.text, Ui(16.0f), {at.x + wide, at.y + Ui(5.0f)},
                    looks::kAsh,
                    absl::StrCat(member.health(), " / ", member.max_health()));
    looks::Level(draw, {at.x, at.y + Ui(31.0f)},
                 {at.x + wide, at.y + Ui(34.0f)}, share,
                 share < 0.4f ? looks::kVermilion : tone);
  }
  ImGui::SetCursorScreenPos({from.x, from.y + static_cast<float>(rows) * row});
  ImGui::Dummy({1.0f, 1.0f});
  looks::ShowMore();
  ImGui::EndChild();
  return page.min.y + tall;
}

std::optional<protocol::GuildAction> GuildWindow::BuildPage(
    const MenuPage& page, const protocol::Guild& yours, uint32_t you,
    const std::vector<PlayerNear>& near, uint32_t gold) {
  const Fonts& fonts = GetFonts();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  std::optional<protocol::GuildAction> action;
  const float left = page.min.x;
  const float field = Ui(300.0f);
  float y = page.min.y;
  if (yours.name().empty()) {
    y += looks::Say(draw, fonts.title, PageHead(page), {left, y}, looks::kChalk,
                    Tr("Guild")) +
         Ui(page.small ? 6.0f : 18.0f);
    y += looks::Say(draw, fonts.text, Ui(19.0f), {left, y}, looks::kAsh,
                    absl::StrCat(Tr("You're in no guild. Found one with a name "
                                    "of 3 to 24 letters.")),
                    page.wide()) +
         Ui(18.0f);
    const uint32_t fee = rules_.founding_gold();
    const std::string price =
        absl::Substitute(TrN("$0 aureus", "$0 aurei", fee), fee);
    const float room =
        page.wide() - looks::Extent(fonts.text, Ui(19.0f), price).x - Ui(12.0f);
    const bool beside = room >= Ui(120.0f);
    const float wide = std::min(field, beside ? room : page.wide());
    if (AskBox("##name", Tr("A name for it"), name_, N_("Found the guild"),
               {left, y}, wide, gold >= fee)) {
      action.emplace().set_create(name_.data());
    }
    const ImVec2 at = ImGui::GetItemRectMin();
    looks::Say(draw, fonts.text, Ui(19.0f),
               beside ? ImVec2{at.x + wide + Ui(12.0f),
                               at.y + Ui((kButtonHeight - 19.0f) / 2.0f)}
                      : ImVec2{at.x, at.y + Ui(kButtonHeight + 4.0f)},
               looks::kAsh, price);
    if (!page.small) {
      y += TextBoxHeight() + Ui(kButtonHeight + (beside ? 40.0f : 64.0f));
      const float lines = std::min(page.wide(), Ui(620.0f));
      y += SayWithIcon("chat",
                       Tr("A line that starts with /g goes to all members, "
                          "wherever they are."),
                       {left, y}, lines);
      y += SayWithIcon("coin",
                       Tr("All members can put aurei in the bank, and the "
                          "leader takes them out."),
                       {left, y}, lines);
      SayWithIcon("sword",
                  Tr("The leader can take the guild to war with another one, "
                     "with /war and that guild's name."),
                  {left, y}, lines);
    }
    return action;
  }
  y += looks::Say(draw, fonts.title, PageHead(page), {left, y}, looks::kChalk,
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
    y += looks::Say(draw, fonts.bold, Ui(21.0f), {left, y}, looks::kVermilion,
                    absl::Substitute(Tr("At war with $0"), war.enemy()));
    y += looks::Say(
             draw, fonts.text, Ui(18.0f), {left, y}, looks::kChalk,
             absl::StrCat(
                 absl::Substitute(Tr("Kills: $0 to $1"), war.kills(),
                                  war.enemy_kills()),
                 "    ",
                 absl::Substitute(Tr("$0 left"), TimeLeft(WarLeft(war))))) +
         Ui(18.0f);
  } else if (yours.has_last_war()) {
    const protocol::GuildWar& war = yours.last_war();
    y += looks::Say(draw, fonts.bold, Ui(21.0f), {left, y}, looks::kAsh,
                    absl::Substitute(Tr("Last war, against $0"), war.enemy()));
    y += looks::Say(
             draw, fonts.text, Ui(18.0f), {left, y}, looks::kChalk,
             absl::StrCat(ResultOf(war), "    ",
                          absl::Substitute(Tr("Kills: $0 to $1"), war.kills(),
                                           war.enemy_kills()),
                          "    ", DayAndTime(war.ended()))) +
         Ui(18.0f);
  }
  MenuPage rest = page;
  rest.min.y = y;
  BuildSwitch(rest);
  rest.min.y += Ui(page.small ? 34.0f : 44.0f);
  action = shows_bank_ ? BuildBank(rest, yours)
                       : BuildRoster(rest, yours, you, near);
  const float button = Ui(210.0f);
  ImGui::SetCursorScreenPos(
      {page.max.x - button, page.max.y - Ui(kButtonHeight)});
  if (GameButton("Leave the guild", button)) {
    action.emplace().set_leave(true);
  }
  if (yours.rank() == protocol::RANK_LEADER) {
    ImGui::SetCursorScreenPos({page.max.x - 2.0f * button - Ui(16.0f),
                               page.max.y - Ui(kButtonHeight)});
    if (GameButton("Disband the guild", button)) {
      disbanding_ = true;
    }
  }
  if (disbanding_) {
    if (std::optional<protocol::GuildAction> disband = BuildDisband(yours)) {
      action = std::move(disband);
    }
  }
  return action;
}

void GuildWindow::BuildSwitch(const MenuPage& page) {
  const Fonts& fonts = GetFonts();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const float size = Ui(20.0f);
  const float tall = Ui(page.small ? 28.0f : 32.0f);
  ImVec2 at = page.min;
  for (const bool bank : {false, true}) {
    const std::string name = bank ? Tr("Bank") : Tr("Members");
    const float wide = looks::Extent(fonts.bold, size, name).x;
    ImGui::SetCursorScreenPos(at);
    if (Control(bank ? "##bank" : "##members", {wide, tall})) {
      shows_bank_ = bank;
    }
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) {
      ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    const bool picked = shows_bank_ == bank;
    looks::Say(draw, fonts.bold, size, at,
               picked || hovered ? looks::kChalk : looks::kDust, name);
    if (picked) {
      looks::Hairline(draw, {at.x, at.y + tall - Ui(3.0f)},
                      {at.x + wide, at.y + tall - Ui(3.0f)}, looks::kVermilion,
                      2.0f);
    }
    at.x += wide + Ui(28.0f);
  }
}

std::optional<protocol::GuildAction> GuildWindow::BuildBank(
    const MenuPage& page, const protocol::Guild& yours) {
  const Fonts& fonts = GetFonts();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  std::optional<protocol::GuildAction> action;
  const float left = page.min.x;
  float y = page.min.y;
  const uint32_t held = yours.bank().gold();
  y += looks::Say(draw, fonts.bold, Ui(24.0f), {left, y}, looks::kChalk,
                  absl::Substitute(TrN("$0 aureus", "$0 aurei", held), held)) +
       Ui(page.small ? 6.0f : 14.0f);
  const float field = Ui(page.small ? 130.0f : 170.0f);
  const float button = Ui(page.small ? 110.0f : 130.0f);
  const float gap = Ui(12.0f);
  ImGui::SetCursorScreenPos({left, y});
  ImGui::SetNextItemWidth(field);
  TextBox("##gold", Tr("How many"), gold_, ImGuiInputTextFlags_CharsDecimal);
  const std::optional<uint32_t> typed = TypedGold(gold_.data());
  ImGui::SetCursorScreenPos({left + field + gap, y});
  if (GameButton("Put in", button, false, typed.has_value()) && typed) {
    action.emplace().set_deposit(*typed);
  }
  if (yours.rank() == protocol::RANK_LEADER) {
    ImGui::SetCursorScreenPos({left + field + button + 2.0f * gap, y});
    if (GameButton("Take out", button, false, typed && *typed <= held) &&
        typed) {
      action.emplace().set_withdraw(*typed);
    }
  }
  if (action) {
    gold_.fill('\0');
  }
  y += TextBoxHeight() + Ui(page.small ? 12.0f : 22.0f);
  const float foot = page.max.y - Ui(54.0f);
  const float row = Ui(page.small ? 28.0f : 32.0f);
  ImGui::SetCursorScreenPos({left, y});
  ImGui::BeginChild("##log", {page.wide(), std::max(foot - y, row)},
                    ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar);
  ImDrawList* inner = ImGui::GetWindowDrawList();
  ImVec2 at = ImGui::GetCursorScreenPos();
  const float wide = page.wide() - Ui(16.0f);
  if (yours.bank().log().empty()) {
    at.y += looks::Say(
        inner, fonts.text, Ui(18.0f), at, looks::kAsh,
        Tr("Nobody has put aurei in yet. All members can, and the leader "
           "takes them out."),
        wide);
  }
  for (const protocol::BankEntry& entry : yours.bank().log()) {
    const bool in = entry.gold() > 0;
    looks::Say(inner, fonts.text, Ui(18.0f), {at.x, at.y + Ui(4.0f)},
               looks::kChalk,
               entry.name().empty() ? Tr("Someone who is gone") : entry.name());
    looks::Say(inner, fonts.bold, Ui(18.0f),
               {at.x + wide * 0.45f, at.y + Ui(4.0f)},
               in ? looks::kChalk : looks::kVermilion,
               absl::StrCat(in ? "+" : "", entry.gold()));
    looks::SayRight(
        inner, fonts.text, Ui(16.0f), {at.x + wide, at.y + Ui(5.0f)},
        looks::kAsh,
        entry.at() == 0 ? Tr("on the way") : DayAndTime(entry.at()));
    looks::Hairline(inner, {at.x, at.y + row - Ui(1.0f)},
                    {at.x + wide, at.y + row - Ui(1.0f)},
                    Faded(looks::kChalk, 0.14f));
    at.y += row;
  }
  ImGui::SetCursorScreenPos(at);
  ImGui::Dummy({1.0f, 1.0f});
  looks::ShowMore();
  ImGui::EndChild();
  return action;
}

std::optional<protocol::GuildAction> GuildWindow::BuildRoster(
    const MenuPage& whole, const protocol::Guild& yours, uint32_t you,
    const std::vector<PlayerNear>& near) {
  const Fonts& fonts = GetFonts();
  std::optional<protocol::GuildAction> action;
  MenuPage page = whole;
  const float left = page.min.x;
  const bool leads = yours.rank() == protocol::RANK_LEADER;
  const bool asks = yours.rank() != protocol::RANK_MEMBER;
  const float foot = page.max.y - Ui(asks ? 100.0f : 54.0f);
  const float row = Ui(page.small ? 32.0f : 38.0f);
  // Two columns to read down, where the page has the room and a small guild
  // leaves the second one to those it can ask.
  int columns = page.small ? 1 : 2;
  if (asks &&
      static_cast<float>(yours.members_size()) * row <= foot - page.min.y) {
    if (std::optional<MenuPage> beside = SplitForPlayersNear(page)) {
      columns = 1;
      beside->max.y = foot;
      std::vector<PlayerNear> free = near;
      std::erase_if(
          free, [](const PlayerNear& player) { return !player.guild.empty(); });
      if (const std::optional<std::string> name =
              near_.Build(*beside, free, N_("Ask them in"), N_("Asked"))) {
        action.emplace().set_invite(*name);
      }
    }
  }
  ImGui::SetCursorScreenPos(page.min);
  ImGui::BeginChild("##roster", {page.wide(), std::max(foot - page.min.y, row)},
                    ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoScrollbar);
  ImDrawList* inner = ImGui::GetWindowDrawList();
  const ImVec2 from = ImGui::GetCursorScreenPos();
  const int rows = (yours.members_size() + columns - 1) / columns;
  const float gap = Ui(72.0f);
  const float wide = (page.wide() - Ui(16.0f) + gap) / columns - gap;
  for (int i = 0; i < yours.members_size(); ++i) {
    const protocol::GuildMember& member = yours.members(i);
    const int column = i / rows;
    const ImVec2 at{from.x + static_cast<float>(column) * (wide + gap),
                    from.y + static_cast<float>(i % rows) * row};
    const bool lower = member.id() != you && yours.rank() > member.rank();
    ImGui::PushID(static_cast<int>(member.id()));
    ImGui::SetCursorScreenPos(at);
    const bool clicked = Control("##member", {wide, row});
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
    if (PopMenu menu("Member"); menu) {
      menu.Title(member.name(), RankName(member.rank()));
      if (leads && member.rank() == protocol::RANK_MEMBER &&
          menu.Line("guild", Tr("Make an officer"))) {
        action.emplace().set_promote(member.id());
      }
      if (leads && member.rank() == protocol::RANK_OFFICER &&
          menu.Line("character", Tr("Make a member"))) {
        action.emplace().set_demote(member.id());
      }
      if (menu.Line("", Tr("Remove from the guild"))) {
        action.emplace().set_kick(member.id());
      }
    }
    ImGui::PopID();
  }
  ImGui::SetCursorScreenPos({from.x, from.y + static_cast<float>(rows) * row});
  ImGui::Dummy({1.0f, 1.0f});
  looks::ShowMore();
  ImGui::EndChild();
  if (asks && AskBox("##player", Tr("Someone playing here"), player_,
                     N_("Ask them in"), {left, foot + Ui(12.0f)}, Ui(300.0f))) {
    action.emplace().set_invite(player_.data());
    player_.fill('\0');
  }
  return action;
}

}  // namespace nanommo
