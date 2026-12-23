#include "client/ui/party_window.h"

#include <algorithm>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/translations.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

// Points at scale 1.
constexpr float kGap = 10.0f;
// Larger parties use smaller rows.
constexpr std::size_t kLarge = 5;
// Portraits shown on a phone.
constexpr std::size_t kHoods = 4;

float Share(uint32_t value, uint32_t most) {
  return most > 0 ? std::clamp(static_cast<float>(value) / most, 0.0f, 1.0f)
                  : 0.0f;
}

void MemberTip(const protocol::PartyMember& member) {
  if (ImGui::IsItemHovered()) {
    Tooltip(absl::StrCat(absl::Substitute(Tr("Level $0"), member.level()), "\n",
                         member.health(), " / ", member.max_health()));
  }
}

// Brightens dark colors, for contrast on the dark background.
ImU32 OnInk(uint32_t rgba) {
  const Color color = GetColor(rgba);
  const float most = static_cast<float>(
      std::max({int{color.r}, int{color.g}, int{color.b}, 1}));
  const float up = std::max(1.0f, 150.0f / most);
  const auto channel = [up](unsigned char value) {
    return static_cast<int>(std::min(static_cast<float>(value) * up, 255.0f));
  };
  return IM_COL32(channel(color.r), channel(color.g), channel(color.b), 255);
}

}  // namespace

void PartyWindow::Follow(const protocol::Party& party,
                         const std::vector<Figure>& figures,
                         const ItemTable& items) {
  for (const protocol::PartyMember& member : party.members()) {
    const auto figure = std::ranges::find_if(figures, [&](const Figure& f) {
      return f.id == member.id() && !f.monster && !f.npc;
    });
    if (figure == figures.end()) {
      continue;
    }
    cloths_[member.id()] = looks::kBone;
    for (const uint32_t id : figure->wearing) {
      const auto item = items.by_id.find(id);
      if (item != items.by_id.end() && item->second.look().has_tint() &&
          item->second.equip().slot() == items::SLOT_BACK) {
        cloths_[member.id()] = OnInk(item->second.look().tint());
      }
    }
  }
}

std::optional<protocol::PartyAction> PartyWindow::Build(
    const protocol::Party& party, uint32_t you, Vector2 corner, bool rows,
    bool hoods) {
  std::optional<protocol::PartyAction> action =
      BuildQuestion(party.invited_by());
  std::vector<const protocol::PartyMember*> others;
  for (const protocol::PartyMember& member : party.members()) {
    if (member.id() != you) {
      others.push_back(&member);
    }
  }
  if (!rows && hoods) {
    DrawHoods(others, corner);
  }
  if (!rows || others.empty()) {
    return action;
  }
  const bool small = others.size() > kLarge;
  // Aligns the rows with the chat below.
  corner.x -= ImGui::GetStyle().WindowPadding.x;
  corner.y -= Ui(20.0f);
  ImGui::SetNextWindowPos({corner.x, corner.y}, ImGuiCond_FirstUseEver);
  // "###" keeps the ImGui id constant while the member count changes.
  const std::string title =
      absl::StrCat(Tr("Party"), " (", party.members_size(), ")###Party");
  BeginPanel(title.c_str(), nullptr,
             ImGuiWindowFlags_NoResize | ImGuiWindowFlags_AlwaysAutoResize |
                 ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing |
                 ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoBringToFrontOnFocus,
             hovered_ ? 0.94f : 0.0f);
  hovered_ =
      ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows |
                             ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
  const ImGuiStyle& style = ImGui::GetStyle();
  const auto rows_shown = static_cast<float>(std::min(others.size(), kShown));
  const float tall = small ? looks::kMemberSmall : looks::kMember;
  const float width =
      Ui(looks::kMemberWide) +
      (others.size() > kShown ? style.ScrollbarSize + Ui(kGap) : 0.0f);
  const ImVec2 at = ImGui::GetWindowPos();
  const float tall_all = rows_shown * Ui(tall) + Ui(40.0f);
  looks::Dusk({0.0f, at.y - Ui(90.0f)},
              {at.x + width + Ui(130.0f), at.y + tall_all + Ui(90.0f)},
              {0.0f, 0.5f}, 0.62f);
  ImGui::BeginChild(
      "Rows",
      {width, rows_shown * Ui(tall) + (rows_shown - 1) * style.ItemSpacing.y});
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const uint32_t leader = party.members(0).id();
  for (const protocol::PartyMember* member : others) {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::Dummy({Ui(looks::kMemberWide), Ui(tall)});
    looks::DrawMember(draw, at, small, FaceOf(*member, member->id() == leader));
    MemberTip(*member);
  }
  ImGui::EndChild();
  EndPanel();
  return action;
}

void PartyWindow::DrawHoods(
    const std::vector<const protocol::PartyMember*>& others,
    Vector2 corner) const {
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  ImVec2 at{corner.x, corner.y};
  const std::size_t shown = std::min(others.size(), kHoods);
  for (std::size_t i = 0; i < shown; ++i) {
    looks::DrawHood(draw, at, FaceOf(*others[i], false));
    at.x += Ui(looks::kHood.x);
  }
  if (others.size() > shown) {
    looks::Ribbon(draw, GetFonts().bold, Ui(16.0f),
                  {at.x + Ui(4.0f), at.y + Ui(10.0f)},
                  absl::StrCat("+", others.size() - shown));
  }
}

looks::MemberFace PartyWindow::FaceOf(const protocol::PartyMember& member,
                                      bool leader) const {
  const auto cloth = cloths_.find(member.id());
  return {.name = member.name(),
          .share = Share(member.health(), member.max_health()),
          .leader = leader,
          .cloth = cloth != cloths_.end() ? cloth->second : looks::kBone,
          .seed = 210u + 13u * member.id() % 97u};
}

std::optional<protocol::PartyAction> PartyWindow::BuildQuestion(
    const std::string& from) {
  if (from != asked_by_) {
    asked_by_ = from;
    answered_ = -kAnswering;
  }
  if (from.empty() || ImGui::GetTime() - answered_ < kAnswering) {
    return std::nullopt;
  }
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({screen.x / 2.0f, screen.y * 0.3f}, ImGuiCond_Always,
                          {0.5f, 0.5f});
  bool open = true;
  std::optional<protocol::PartyAction> action;
  BeginPanel("Join a party?", &open,
             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoSavedSettings);
  ImGui::TextUnformatted(
      absl::Substitute(Tr("$0 asks you to join their party."), from).c_str());
  ImGui::Spacing();
  if (GameButton("Join", Ui(150.0f), true)) {
    action.emplace().set_accept(true);
  }
  ImGui::SameLine();
  if (GameButton("Not now", Ui(150.0f)) || !open) {
    action.emplace().set_decline(true);
  }
  EndPanel();
  if (action) {
    answered_ = ImGui::GetTime();
  }
  return action;
}

}  // namespace nanommo
