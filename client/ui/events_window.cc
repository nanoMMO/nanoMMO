#include "client/ui/events_window.h"

#include <deque>
#include <string>

#include <imgui.h>
#include "absl/strings/substitute.h"

#include "client/i18n/messages.h"
#include "client/i18n/translations.h"
#include "client/ui/looks/look.h"
#include "client/ui/looks/modern.h"
#include "client/ui/looks/strips.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr ImVec4 kServer{1.0f, 0.83f, 0.3f, 1.0f};
constexpr ImVec4 kGuild{0.45f, 0.9f, 0.45f, 1.0f};
constexpr ImVec4 kLand{1.0f, 0.95f, 0.77f, 1.0f};
constexpr ImVec4 kWhisper{1.0f, 0.5f, 0.8f, 1.0f};
constexpr ImVec4 kRefused{1.0f, 0.45f, 0.38f, 1.0f};

}  // namespace

bool IsEvent(const protocol::Chat& line) {
  return line.name().empty() && line.npc() == 0 &&
         line.channel() != protocol::CHANNEL_NEARBY;
}

void DrawEvent(const protocol::Chat& line, const Content& content, bool right) {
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
  if (right) {
    const float room = ImGui::GetContentRegionAvail().x;
    const float wide =
        ImGui::CalcTextSize(text.c_str(), nullptr, false, room).x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + room - wide);
  }
  ImGui::TextWrapped("%s", text.c_str());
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
  ImGui::BeginChild("Lines");
  const bool cut = looks::Drawn();
  looks::Strips strips(ImGui::GetWindowDrawList(),
                       cut && !hovered ? looks::Strips::Behind::kAll
                                       : looks::Strips::Behind::kNone);
  for (const protocol::Chat& line : lines) {
    if (IsEvent(line)) {
      strips.Next();
      DrawEvent(line, content, cut);
    }
  }
  strips.End();
  if (looks::Modern() && !hovered && ImGui::GetCursorPosY() > Ui(20.0f)) {
    looks::Dusk({place.min.x - Ui(110.0f), place.min.y - Ui(110.0f)},
                ImGui::GetIO().DisplaySize, {1.0f, 0.72f}, 0.62f);
  }
  if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
    ImGui::SetScrollHereY(1.0f);
  }
  ImGui::EndChild();
  EndPanel();
}

}  // namespace nanommo
