#include "client/ui/events_window.h"

#include <algorithm>
#include <cstdint>
#include <deque>
#include <string>

#include <imgui.h>
#include "absl/strings/substitute.h"

#include "client/i18n/messages.h"
#include "client/i18n/translations.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/pages.h"
#include "client/ui/looks/strips.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr ImVec4 kServer{1.0f, 0.83f, 0.3f, 1.0f};
constexpr ImVec4 kGuild{0.45f, 0.9f, 0.45f, 1.0f};
constexpr ImVec4 kLand{1.0f, 0.95f, 0.77f, 1.0f};
constexpr ImVec4 kWhisper{1.0f, 0.5f, 0.8f, 1.0f};
constexpr ImVec4 kRefused{1.0f, 0.45f, 0.38f, 1.0f};

// Item id in the message arguments, 0 if none.
uint32_t ItemOf(const protocol::Chat& line) {
  const auto& args = line.message().args();
  const auto item = std::ranges::find_if(args, &protocol::Arg::has_item);
  return item != args.end() ? item->item() : 0;
}

}  // namespace

bool IsEvent(const protocol::Chat& line) {
  return line.name().empty() && line.npc() == 0 &&
         line.channel() != protocol::CHANNEL_NEARBY;
}

void DrawEvent(const protocol::Chat& line, const Content& content,
               looks::Strips& strips, bool right) {
  std::string text =
      line.has_message() ? Translated(line.message(), content) : line.text();
  const bool land = line.channel() == protocol::CHANNEL_LAND;
  ImVec4 colour = land ? kLand : kServer;
  if (line.refused()) {
    colour = kRefused;
  } else if (line.channel() == protocol::CHANNEL_GUILD) {
    colour = kGuild;
    text = absl::Substitute(Tr("[Guild] $0"), text);
  } else if (line.channel() == protocol::CHANNEL_WHISPER) {
    colour = kWhisper;
  }
  ImGui::PushFont(land ? GetFonts().bold : nullptr, 0.0f);
  ImGui::PushStyleColor(ImGuiCol_Text, colour);
  const uint32_t item = ItemOf(line);
  const float side = item != 0 ? Ui(30.0f) : 0.0f;
  const float beside = item != 0 ? side + Ui(9.0f) : 0.0f;
  const ImVec2 at = ImGui::GetCursorScreenPos();
  const float across = ImGui::GetContentRegionAvail().x;
  if (item != 0) {
    const float x = right ? at.x + across - side : at.x;
    looks::DrawItemTile(ImGui::GetWindowDrawList(), {x, at.y},
                        {x + side, at.y + side}, item);
    strips.Skip();
    ImGui::SetCursorScreenPos(
        {right ? at.x : at.x + beside,
         at.y + (side - ImGui::GetTextLineHeight()) / 2.0f});
  }
  if (right) {
    const float room = across - beside;
    const float wide =
        ImGui::CalcTextSize(text.c_str(), nullptr, false, room).x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + room - wide);
  }
  ImGui::PushTextWrapPos(at.x - ImGui::GetWindowPos().x + across -
                         (right ? beside : 0.0f));
  ImGui::TextUnformatted(text.c_str());
  ImGui::PopTextWrapPos();
  if (item != 0) {
    const float under = std::max(ImGui::GetCursorScreenPos().y,
                                 at.y + side + ImGui::GetStyle().ItemSpacing.y);
    ImGui::SetCursorScreenPos({at.x, under});
    ImGui::Dummy({0.0f, 0.0f});
  }
  ImGui::PopStyleColor();
  ImGui::PopFont();
}

void BuildEvents(const std::deque<protocol::Chat>& lines,
                 const Content& content, const Box& place, bool* open) {
  ImGui::SetNextWindowPos({place.min.x, place.min.y}, ImGuiCond_Always);
  ImGui::SetNextWindowSize(
      {place.max.x - place.min.x, place.max.y - place.min.y});
  const bool hovered = ImGui::IsMouseHoveringRect(
      {place.min.x, place.min.y}, {place.max.x, place.max.y}, false);
  BeginPanel("Events", open,
             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                 ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing |
                 ImGuiWindowFlags_NoSavedSettings,
             hovered ? 0.94f : 0.25f);
  ImGui::BeginChild("Lines", {0.0f, 0.0f}, ImGuiChildFlags_None,
                    ImGuiWindowFlags_NoScrollbar);
  looks::Strips strips(
      ImGui::GetWindowDrawList(),
      !hovered ? looks::Strips::Behind::kAll : looks::Strips::Behind::kNone);
  for (const protocol::Chat& line : lines) {
    if (IsEvent(line)) {
      strips.Next();
      DrawEvent(line, content, strips, true);
    }
  }
  strips.End();
  // Room for the last line's descenders, which the child clips.
  ImGui::Dummy({0.0f, Ui(4.0f)});
  if (!hovered && ImGui::GetCursorPosY() > Ui(20.0f)) {
    const float top = ImGui::GetWindowPos().y;
    looks::Dusk({place.min.x, top},
                {place.max.x, top + Ui(12.0f) +
                                  std::min(ImGui::GetCursorPosY(),
                                           ImGui::GetWindowHeight())},
                0.8f);
  }
  if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
    ImGui::SetScrollHereY(1.0f);
  }
  looks::ShowMore();
  ImGui::EndChild();
  EndPanel();
}

}  // namespace nanommo
