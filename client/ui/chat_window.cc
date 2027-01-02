#include "client/ui/chat_window.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>
#include "absl/strings/ascii.h"
#include "absl/strings/match.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_replace.h"
#include "absl/strings/str_split.h"
#include "absl/strings/substitute.h"
#include "absl/time/clock.h"
#include "absl/time/time.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/messages.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/platform/input.h"
#include "client/ui/bag_window.h"
#include "client/ui/chat_commands.h"
#include "client/ui/events_window.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/grounds.h"
#include "client/ui/looks/strips.h"
#include "client/ui/text_box.h"
#include "client/ui/theme.h"
#include "common/content/items.h"
#include "common/terrain/lands.h"

namespace nanommo {

namespace {

constexpr float kButton = 23.0f;
constexpr float kRim = 4.0f;

constexpr ImVec4 kName{1.0f, 0.63f, 0.29f, 1.0f};
constexpr ImVec4 kServer{1.0f, 0.83f, 0.3f, 1.0f};
constexpr ImVec4 kGuild{0.45f, 0.9f, 0.45f, 1.0f};
constexpr ImVec4 kWhisper{1.0f, 0.5f, 0.8f, 1.0f};
constexpr ImVec4 kNearby{1.0f, 1.0f, 1.0f, 1.0f};
constexpr ImVec4 kEmote{0.62f, 0.62f, 0.62f, 1.0f};
constexpr ImVec4 kTime{0.5f, 0.5f, 0.5f, 1.0f};

constexpr std::array<const char*, kChatTabs> kTabNames = {
    N_("All"), N_("Guild"), N_("Whispers"), N_("Server")};

constexpr std::string_view kLinkMark = "[]";
constexpr std::string_view kPlaceMark = "{}";

bool Same(const protocol::Chat& a, const protocol::Chat& b) {
  return a.SerializeAsString() == b.SerializeAsString();
}

std::string SpeakerOf(const protocol::Chat& line, const Content& content) {
  if (line.npc() == 0) {
    return line.name();
  }
  const auto kind = content.npcs.kinds.find(line.npc());
  return kind != content.npcs.kinds.end() ? NameOf(kind->second)
                                          : Tr("something");
}

/// With the channel, and a colon.
std::string Speaker(const protocol::Chat& line, const Content& content) {
  const std::string speaker = SpeakerOf(line, content);
  if (line.channel() == protocol::CHANNEL_GUILD) {
    return absl::Substitute(Tr("[Guild] $0:"), speaker);
  }
  if (line.channel() == protocol::CHANNEL_WHISPER) {
    return line.to().empty() ? absl::Substitute(Tr("From $0:"), speaker)
                             : absl::Substitute(Tr("To $0:"), line.to());
  }
  return absl::StrCat(speaker, ":");
}

const items::Item* FindItem(const ItemTable& items, uint32_t id) {
  const auto found = items.by_id.find(id);
  return found != items.by_id.end() ? &found->second : nullptr;
}

std::string Bracketed(const ItemTable& items, const items::Stack& stack) {
  const items::Item* item = FindItem(items, stack.item());
  return absl::StrCat("[", item != nullptr ? NameOf(*item) : Tr("something"),
                      "]");
}

ImU32 RarityColor(const ItemTable& items, const items::Stack& stack) {
  const items::Item* item = FindItem(items, stack.item());
  if (item == nullptr) {
    return colors::kMuted;
  }
  switch (RarityOf(*item, stack)) {
    case Rarity::kCommon:
      return colors::kPaper;
    case Rarity::kUncommon:
      return colors::kGood;
    case Rarity::kRare:
      return IM_COL32(96, 165, 255, 255);
    case Rarity::kEpic:
      return IM_COL32(196, 120, 255, 255);
  }
  return colors::kPaper;
}

void Piece(std::string_view piece, bool spaced) {
  ImGui::SameLine(0.0f, spaced ? ImGui::CalcTextSize(" ").x : 0.0f);
  const std::string text(piece);
  if (ImGui::CalcTextSize(text.c_str()).x > ImGui::GetContentRegionAvail().x) {
    ImGui::NewLine();
  }
  ImGui::TextUnformatted(text.c_str());
}

void Words(std::string_view text, bool spaced) {
  for (std::string_view word : absl::StrSplit(text, ' ', absl::SkipEmpty())) {
    Piece(word, spaced);
    spaced = true;
  }
}

/// The marks stand at the end of a line without them.
std::string WithMarks(std::string_view text, const protocol::Chat& line) {
  std::string rest(text);
  if (line.has_item() && !rest.contains(kLinkMark)) {
    absl::StrAppend(&rest, " ", kLinkMark);
  }
  if (line.has_mark() && !rest.contains(kPlaceMark)) {
    absl::StrAppend(&rest, " ", kPlaceMark);
  }
  return rest;
}

std::optional<protocol::Mark> DrawLinked(std::string_view text,
                                         const protocol::Chat& line,
                                         const ItemTable& items) {
  const std::string rest = WithMarks(text, line);
  std::optional<protocol::Mark> clicked;
  std::string_view left = rest;
  bool spaced = true;
  while (!left.empty()) {
    const std::size_t link =
        line.has_item() ? left.find(kLinkMark) : std::string_view::npos;
    const std::size_t place =
        line.has_mark() ? left.find(kPlaceMark) : std::string_view::npos;
    const std::size_t at = std::min({link, place, left.size()});
    const std::string_view before = left.substr(0, at);
    Words(before, spaced);
    if (at == left.size()) {
      break;
    }
    const bool spaced_out = before.empty() || before.ends_with(' ');
    if (at == link) {
      ImGui::PushStyleColor(ImGuiCol_Text, RarityColor(items, line.item()));
      Piece(Bracketed(items, line.item()), spaced_out);
      ImGui::PopStyleColor();
      if (ImGui::IsItemHovered()) {
        StackTooltip(items, line.item());
      }
    } else {
      ImGui::PushStyleColor(ImGuiCol_Text, colors::kPin);
      Piece(MarkName(line.mark()), spaced_out);
      ImGui::PopStyleColor();
      if (ImGui::IsItemHovered()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        Tooltip(Tr("Pin it on the map"));
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
          clicked = line.mark();
        }
      }
    }
    left = left.substr(at + 2);
    spaced = left.starts_with(' ');
  }
  return clicked;
}

}  // namespace

std::string MarkName(const protocol::Mark& mark) {
  const std::string land = mark.land() < Lands().size()
                               ? LandName(Lands()[mark.land()].name)
                               : Tr("somewhere");
  return absl::StrCat("[", land, " ", std::lround(mark.x()), ", ",
                      std::lround(mark.z()), "]");
}

std::string MarkedText(std::string_view text, const protocol::Mark& mark) {
  const std::size_t at = text.find(kPlaceMark);
  if (at == std::string_view::npos) {
    return absl::StrCat(text, " ", MarkName(mark));
  }
  return absl::StrCat(text.substr(0, at), MarkName(mark),
                      text.substr(at + kPlaceMark.size()));
}

std::string LinkedText(std::string_view text, const items::Stack& stack,
                       const ItemTable& items) {
  const std::size_t at = std::min(text.find(kLinkMark), text.size());
  return absl::StrCat(
      text.substr(0, at), Bracketed(items, stack),
      text.substr(std::min(at + kLinkMark.size(), text.size())));
}

void FieldHistory::Add(std::string line) {
  at_.reset();
  draft_.clear();
  if (!lines_.empty() && lines_.back() == line) {
    return;
  }
  lines_.push_back(std::move(line));
  if (lines_.size() > kKept) {
    lines_.pop_front();
  }
}

std::optional<std::string> FieldHistory::Up(std::string_view typing) {
  if (lines_.empty() || at_ == 0u) {
    return std::nullopt;
  }
  if (!at_) {
    draft_ = typing;
    at_ = lines_.size();
  }
  return lines_[--*at_];
}

std::optional<std::string> FieldHistory::Down() {
  if (!at_) {
    return std::nullopt;
  }
  if (++*at_ < lines_.size()) {
    return lines_[*at_];
  }
  at_.reset();
  return std::exchange(draft_, {});
}

std::string Completed(std::string_view typed,
                      const std::vector<std::string>& commands,
                      const std::vector<std::string>& names) {
  const std::size_t start = typed.rfind(' ') + 1;
  const std::string_view word = typed.substr(start);
  if (word.empty()) {
    return std::string(typed);
  }
  const bool command = start == 0 && word.starts_with('/');
  const std::vector<std::string>& words = command ? commands : names;
  std::vector<std::string_view> found;
  for (const std::string& candidate : words) {
    if (candidate.size() >= word.size() &&
        absl::EqualsIgnoreCase(candidate.substr(0, word.size()), word)) {
      found.push_back(candidate);
    }
  }
  if (found.empty()) {
    return std::string(typed);
  }
  std::size_t agree = found.front().size();
  for (const std::string_view other : found) {
    std::size_t same = 0;
    while (same < std::min(agree, other.size()) &&
           absl::ascii_tolower(other[same]) ==
               absl::ascii_tolower(found.front()[same])) {
      ++same;
    }
    agree = same;
  }
  return absl::StrCat(typed.substr(0, start), found.front().substr(0, agree),
                      found.size() == 1 ? " " : "");
}

int ChatWindow::Keys(ImGuiInputTextCallbackData* data) {
  auto* chat = static_cast<ChatWindow*>(data->UserData);
  std::optional<std::string> now;
  if (data->EventFlag == ImGuiInputTextFlags_CallbackHistory) {
    now = data->EventKey == ImGuiKey_UpArrow
              ? chat->history_.Up(
                    {data->Buf, static_cast<std::size_t>(data->BufTextLen)})
              : chat->history_.Down();
  } else if (data->EventFlag == ImGuiInputTextFlags_CallbackCompletion) {
    std::vector<std::string> commands = ChatCommands(chat->game_master_);
    for (const std::string& emote : chat->emotes_) {
      commands.push_back(absl::StrCat("/", emote));
    }
    now = Completed({data->Buf, static_cast<std::size_t>(data->BufTextLen)},
                    commands, chat->names_);
  }
  if (now) {
    data->DeleteChars(0, data->BufTextLen);
    data->InsertChars(0, now->c_str());
  }
  return 0;
}

void ChatWindow::Begin(std::string_view text) {
  open_ = true;
  Fill(text);
}

void ChatWindow::Fill(std::string_view text) {
  const std::size_t length = std::min(text.size(), kMaxChatLength);
  typing_.fill('\0');
  text.copy(typing_.data(), length);
  focus_ = true;
  to_end_ = true;
}

bool InTab(const protocol::Chat& line, ChatTab tab, bool events) {
  if (IsEvent(line) && !line.refused()) {
    return events && (tab == ChatTab::kAll || tab == ChatTab::kServer);
  }
  switch (tab) {
    case ChatTab::kAll:
      return true;
    case ChatTab::kGuild:
      return line.channel() == protocol::CHANNEL_GUILD;
    case ChatTab::kWhispers:
      return line.channel() == protocol::CHANNEL_WHISPER;
    case ChatTab::kServer:
      return line.name().empty() && line.npc() == 0 &&
             line.channel() != protocol::CHANNEL_NEARBY;
  }
  return false;
}

bool Mentions(const protocol::Chat& line, std::string_view name) {
  if (name.empty() || line.earlier() || line.npc() != 0 ||
      line.name().empty() || absl::EqualsIgnoreCase(line.name(), name)) {
    return false;
  }
  const std::string text = absl::AsciiStrToLower(line.text());
  const std::string lower = absl::AsciiStrToLower(name);
  for (std::size_t at = text.find(lower); at != std::string::npos;
       at = text.find(lower, at + 1)) {
    const std::size_t after = at + lower.size();
    if ((at == 0 || !absl::ascii_isalnum(text[at - 1])) &&
        (after == text.size() || !absl::ascii_isalnum(text[after]))) {
      return true;
    }
  }
  return false;
}

std::optional<std::size_t> HelpSpot::In(
    const std::deque<protocol::Chat>& lines) {
  if (std::exchange(asked_, false)) {
    shown_ = true;
    after_ = lines.empty() ? protocol::Chat() : lines.back();
  }
  if (!shown_) {
    return std::nullopt;
  }
  for (std::size_t i = lines.size(); i > 0; --i) {
    if (Same(lines[i - 1], after_)) {
      return i;
    }
  }
  shown_ = Same(after_, protocol::Chat());
  return shown_ ? std::optional<std::size_t>(0) : std::nullopt;
}

Vector2 ChatWindow::kept_size() const {
  return {size_.x / Ui(1.0f), size_.y / Ui(1.0f)};
}

void ChatWindow::Restore(Vector2 points) {
  if (points.x > 0.0f && points.y > 0.0f) {
    size_ = {points.x * Ui(1.0f), points.y * Ui(1.0f)};
    restore_ = true;
  }
}

void ChatWindow::Tabs(const std::deque<protocol::Chat>& lines) {
  const ImVec2 corner = ImGui::GetWindowPos();
  const float padding = ImGui::GetStyle().WindowPadding.x;
  const float row = ImGui::GetFrameHeight();
  ImGui::SetCursorScreenPos(
      {corner.x + padding,
       corner.y + Ui(8.0f) + CloseSize() / 2.0f - row / 2.0f});
  ImGui::BeginChild(
      "##tab row",
      {ImGui::GetWindowWidth() - 2.0f * padding - CloseSize() - Ui(6.0f),
       row + Ui(2.0f)},
      ImGuiChildFlags_None,
      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse |
          ImGuiWindowFlags_NoBackground);
  ImGui::PushStyleVar(ImGuiStyleVar_TabBarBorderSize, 0.0f);
  if (!ImGui::BeginTabBar("##tabs", ImGuiTabBarFlags_FittingPolicyShrink)) {
    ImGui::PopStyleVar();
    ImGui::EndChild();
    return;
  }
  for (int index = 0; index < kChatTabs; ++index) {
    const ChatTab tab = static_cast<ChatTab>(index);
    std::size_t unread = 0;
    if (tab != tab_) {
      const std::optional<protocol::Chat>& seen = tab_seen_[index];
      for (const protocol::Chat& line : std::views::reverse(lines)) {
        if (seen && Same(line, *seen)) {
          break;
        }
        unread += InTab(line, tab, events_) ? 1 : 0;
      }
    }
    const std::string label = absl::StrCat(
        Tr(kTabNames[index]),
        unread == 0
            ? ""
            : absl::StrCat(" (", unread > 99 ? "99+" : std::to_string(unread),
                           ")"),
        "###tab", index);
    if (ImGui::BeginTabItem(label.c_str(), nullptr,
                            tab_named_[index]
                                ? ImGuiTabItemFlags_UnsavedDocument
                                : ImGuiTabItemFlags_None)) {
      tab_ = tab;
      ImGui::EndTabItem();
    }
  }
  ImGui::EndTabBar();
  ImGui::PopStyleVar();
  ImGui::EndChild();
  const int shown = static_cast<int>(tab_);
  tab_named_[shown] = false;
  if (!lines.empty()) {
    tab_seen_[shown] = lines.back();
  }
}

std::string SpokenLine(const protocol::Chat& line, const Content& content) {
  std::string text = WithMarks(
      line.has_message() ? Translated(line.message(), content) : line.text(),
      line);
  if (line.has_item()) {
    absl::StrReplaceAll({{kLinkMark, Bracketed(content.items, line.item())}},
                        &text);
  }
  if (line.has_mark()) {
    absl::StrReplaceAll({{kPlaceMark, MarkName(line.mark())}}, &text);
  }
  return line.name().empty() && line.npc() == 0
             ? text
             : absl::StrCat(Speaker(line, content), " ", text);
}

std::size_t ChatWindow::Unread(const std::deque<protocol::Chat>& lines,
                               const std::optional<protocol::Chat>& seen,
                               bool events) {
  // seen may have been dropped from the start of the deque.
  std::size_t unread = 0;
  for (const protocol::Chat& line : std::views::reverse(lines)) {
    if (seen && Same(line, *seen)) {
      break;
    }
    if (events || line.refused() || !IsEvent(line)) {
      ++unread;
    }
  }
  return unread;
}

void ChatWindow::DrawLine(const protocol::Chat& line, const Content& content) {
  if (times_ && line.at() != 0) {
    ImGui::TextColored(
        kTime, "%s",
        absl::FormatTime("%H:%M", absl::FromUnixSeconds(line.at()),
                         absl::LocalTimeZone())
            .c_str());
    ImGui::SameLine();
  }
  const std::string text =
      line.has_message() ? Translated(line.message(), content) : line.text();
  if (line.channel() == protocol::CHANNEL_NEARBY && line.name().empty()) {
    ImGui::PushStyleColor(ImGuiCol_Text, kEmote);
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
    return;
  }
  if (line.channel() == protocol::CHANNEL_GUILD && line.name().empty() &&
      line.npc() == 0) {
    ImGui::PushStyleColor(ImGuiCol_Text, kGuild);
    ImGui::PushFont(GetFonts().bold, 0.0f);
    ImGui::TextUnformatted(Tr("[Guild]"));
    ImGui::PopFont();
    ImGui::SameLine();
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopStyleColor();
    return;
  }
  const bool guild = line.channel() == protocol::CHANNEL_GUILD;
  const bool whisper = line.channel() == protocol::CHANNEL_WHISPER;
  const bool nearby = line.channel() == protocol::CHANNEL_NEARBY;
  if (guild || whisper || nearby) {
    ImGui::PushStyleColor(ImGuiCol_Text,
                          guild ? kGuild : (whisper ? kWhisper : kNearby));
  }
  ImGui::PushFont(GetFonts().bold, 0.0f);
  const std::string speaker = Speaker(line, content);
  if (guild || whisper || nearby) {
    ImGui::TextUnformatted(speaker.c_str());
  } else {
    ImGui::TextColored(kName, "%s", speaker.c_str());
  }
  ImGui::PopFont();
  const std::string& who =
      whisper && !line.to().empty() ? line.to() : line.name();
  if (line.npc() == 0 && !who.empty() && who != you_ &&
      ImGui::IsItemHovered()) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    const ImGuiIO& io = ImGui::GetIO();
    constexpr float kLongPress = 0.5f;
    const bool long_press = io.MouseDownDuration[0] >= kLongPress &&
                            io.MouseDownDuration[0] - io.DeltaTime < kLongPress;
    if (ImGui::IsMouseReleased(ImGuiMouseButton_Left) ||
        ImGui::IsMouseClicked(ImGuiMouseButton_Right) || long_press) {
      picked_ = who;
    }
  }
  if (line.has_item() || line.has_mark()) {
    if (std::optional<protocol::Mark> mark =
            DrawLinked(text, line, content.items)) {
      pin_ = *std::move(mark);
    }
  } else {
    ImGui::SameLine();
    ImGui::TextWrapped("%s", text.c_str());
  }
  if (guild || whisper || nearby) {
    ImGui::PopStyleColor();
  }
}

void ChatWindow::Listen(const std::deque<protocol::Chat>& lines) {
  for (const protocol::Chat& line : std::views::reverse(lines)) {
    if (line.channel() == protocol::CHANNEL_WHISPER && !line.name().empty() &&
        line.to().empty()) {
      whisperer_ = line.name();
      break;
    }
  }
  // No sound for lines from before the first frame.
  for (const protocol::Chat& line : std::views::reverse(lines)) {
    if (!listening_ || (heard_ && Same(line, *heard_))) {
      break;
    }
    if (!Mentions(line, you_)) {
      continue;
    }
    named_ = true;
    for (int index = 0; index < kChatTabs; ++index) {
      if (InTab(line, static_cast<ChatTab>(index), events_) &&
          (!open_ || static_cast<int>(tab_) != index)) {
        tab_named_[index] = true;
      }
    }
  }
  listening_ = true;
  if (!lines.empty()) {
    heard_ = lines.back();
  }
}

void ChatWindow::BuildButton(const std::deque<protocol::Chat>& lines,
                             const Box& button, bool enter) {
  const float radius = Ui(kButton);
  const float room = Ui(kRim);
  ImGui::SetNextWindowPos({button.min.x, button.min.y}, ImGuiCond_Always);
  ImGui::SetNextWindowSize(
      {button.max.x - button.min.x, button.max.y - button.min.y});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  ImGui::Begin("Chat closed", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
                   ImGuiWindowFlags_NoFocusOnAppearing |
                   ImGuiWindowFlags_NoSavedSettings);
  ImGui::PopStyleVar();
  const ImVec2 corner = ImGui::GetWindowPos();
  const ImVec2 centre{corner.x + room + radius, corner.y + Ui(6.0f) + radius};
  ImGui::SetCursorScreenPos({centre.x - radius, centre.y - radius});
  const bool clicked =
      ImGui::InvisibleButton("##open", {radius * 2.0f, radius * 2.0f});
  const bool hovered = ImGui::IsItemHovered();
  if (hovered) {
    Tooltip(Tr("Chat (Enter)"));
  }
  ImDrawList* draw = ImGui::GetWindowDrawList();
  looks::DrawCornerButton(draw, {centre.x - radius, centre.y - radius},
                          radius * 2.0f, "chat", false, hovered);
  if (const std::size_t unread = Unread(lines, seen_, events_); unread > 0) {
    const std::string count = unread > 99 ? "99+" : std::to_string(unread);
    const ImVec2 badge{centre.x + radius * 0.75f, centre.y - radius * 0.75f};
    looks::DrawBadge(draw, badge, count);
  }
  FadeWhenLeftAlone();
  ImGui::End();
  if (clicked || enter) {
    open_ = true;
    focus_ = enter;
  }
}

Box ChatWindow::PlaceWindow(const Box& home) {
  const ImVec2 least{home.max.x - home.min.x, home.max.y - home.min.y};
  // A window at the minimum size follows the minimum, for a change of scale.
  if (size_.x <= least_.x + 1.0f && size_.y <= least_.y + 1.0f &&
      (least.x < least_.x || least.y < least_.y)) {
    size_ = {least.x, least.y};
    restore_ = true;
  }
  least_ = {least.x, least.y};
  size_ = {std::max(size_.x, least.x), std::max(size_.y, least.y)};
  const Box place{{home.min.x, home.max.y - size_.y},
                  {home.min.x + size_.x, home.max.y}};
  ImGui::SetNextWindowPos({place.min.x, place.min.y}, ImGuiCond_Always);
  ImGui::SetNextWindowSize({size_.x, size_.y}, std::exchange(restore_, false)
                                                   ? ImGuiCond_Always
                                                   : ImGuiCond_Appearing);
  ImGui::SetNextWindowSizeConstraints(least, {least.x * 2.5f, least.y * 2.5f});
  return place;
}

void ChatWindow::DrawHelp() {
  ImGui::PushStyleColor(ImGuiCol_Text, kServer);
  for (const char* line : ChatHelp()) {
    ImGui::TextWrapped("%s", Tr(line));
  }
  if (game_master_) {
    ImGui::Spacing();
    ImGui::TextUnformatted(Tr("For game masters"));
    for (const char* line : GameMasterHelp()) {
      ImGui::TextWrapped("%s", Tr(line));
    }
  }
  ImGui::PopStyleColor();
}

void ChatWindow::DrawLines(const std::deque<protocol::Chat>& lines,
                           const Content& content, const Box& place,
                           bool bare) {
  ImGui::BeginChild("Lines", {0.0f, -ImGui::GetFrameHeightWithSpacing()},
                    ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
  ImDrawList* lines_draw = ImGui::GetWindowDrawList();
  lines_draw->ChannelsSplit(2);
  lines_draw->ChannelsSetCurrent(1);
  looks::Strips strips(lines_draw);
  bool earlier = false;
  const auto say_help = [&] {
    strips.Next(false);
    DrawHelp();
  };
  const std::optional<std::size_t> help = help_.In(lines);
  const int64_t now = absl::ToUnixSeconds(absl::Now());
  for (std::size_t i = 0; i < lines.size(); ++i) {
    const protocol::Chat& line = lines[i];
    if (help == i) {
      say_help();
    }
    if (!InTab(line, tab_, events_) || Lapsed(line, now)) {
      continue;
    }
    if (line.earlier() != earlier) {
      if (line.earlier()) {
        ImGui::SeparatorText(Tr("Earlier"));
      } else {
        ImGui::Separator();
      }
      earlier = line.earlier();
    }
    strips.Next(!IsEvent(line) && Mentions(line, you_));
    if (IsEvent(line)) {
      DrawEvent(line, content);
      continue;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha,
                        ImGui::GetStyle().Alpha * (earlier ? 0.55f : 1.0f));
    DrawLine(line, content);
    ImGui::PopStyleVar();
  }
  if (help == lines.size()) {
    say_help();
  }
  strips.End();
  if (bare && ImGui::GetCursorPosY() > Ui(20.0f)) {
    const float top = ImGui::GetWindowPos().y;
    looks::Dusk({place.min.x, top},
                {place.max.x, top + std::min(ImGui::GetCursorPosY(),
                                             ImGui::GetWindowHeight())},
                0.8f);
  }
  if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
    ImGui::SetScrollHereY(1.0f);
  }
  lines_draw->ChannelsMerge();
  looks::ShowMore();
  ImGui::EndChild();
}

std::optional<std::string> ChatWindow::BuildField(const Box& place, bool bare,
                                                  bool enter) {
  if (enter || focus_) {
    ImGui::SetKeyboardFocusHere();
    focus_ = false;
  }
  // Hidden while the chat isn't in use, except on a phone, which taps it.
  const float shown = !bare || typing_[0] != '\0' ? 1.0f
                      : TouchScreen()             ? 0.5f
                                                  : 0.0f;
  const TextBoxLook look{.ground = Faded(looks::kPeat, shown),
                         .edge = Faded(looks::kDust, shown),
                         .padding = 8.0f};
  const float margin = Ui(10.0f);
  ImGui::SetCursorScreenPos(
      {place.min.x + margin, place.max.y - TextBoxHeight(look) - margin});
  // Clear of the grip in the corner.
  ImGui::SetNextItemWidth(place.max.x - place.min.x - 2.0f * margin - Ui(8.0f));
  const bool entered =
      TextBox("##say", TouchScreen() ? Tr("Say something") : "", typing_,
              ImGuiInputTextFlags_EnterReturnsTrue |
                  ImGuiInputTextFlags_CallbackHistory |
                  ImGuiInputTextFlags_CallbackCompletion,
              look, &ChatWindow::Keys, this);
  typing_here_ = ImGui::IsItemActive() || typing_[0] != '\0';
  if (to_end_ && ImGui::IsItemActive()) {
    if (ImGuiInputTextState* state =
            ImGui::GetInputTextState(ImGui::GetItemID())) {
      state->ReloadUserBufAndMoveToEnd();
    }
    to_end_ = false;
  }
  if (!entered || typing_[0] == '\0') {
    return std::nullopt;
  }
  std::string said = typing_.data();
  typing_.fill('\0');
  history_.Add(said);
  if (said == "/help") {
    help_.Ask();
    return std::nullopt;
  }
  mark_asked_ = said == "/loc";
  if (mark_asked_) {
    return std::nullopt;
  }
  if (said.starts_with("/r ") && !whisperer_.empty()) {
    said = absl::StrCat("/w ", whisperer_, " ", said.substr(3));
  }
  return said;
}

std::optional<std::string> ChatWindow::Build(
    const std::deque<protocol::Chat>& lines, const Content& content,
    const Box& home, const Box& button) {
  Listen(lines);
  const bool enter = !ImGui::GetIO().WantTextInput && !Navigating() &&
                     ImGui::IsKeyPressed(ImGuiKey_Enter, false);
  if (!open_) {
    BuildButton(lines, button, enter);
    return std::nullopt;
  }

  Box place = PlaceWindow(home);
  const bool using_it = typing_here_ || ImGui::IsMouseHoveringRect(
                                            {place.min.x, place.min.y},
                                            {place.max.x, place.max.y}, false);
  // Without NoNavInputs, Space reopens the input after each line.
  bool open = true;
  BeginPanel("##Chat", &open,
             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNavInputs |
                 ImGuiWindowFlags_NoFocusOnAppearing |
                 ImGuiWindowFlags_NoSavedSettings,
             using_it ? 0.94f : 0.25f);
  const ImVec2 at = ImGui::GetWindowPos();
  const ImVec2 size = ImGui::GetWindowSize();
  size_ = {size.x, size.y};
  place = {{at.x, at.y}, {at.x + size.x, at.y + size.y}};

  ImGui::PushStyleVar(ImGuiStyleVar_Alpha,
                      using_it ? ImGui::GetStyle().Alpha : 0.0f);
  Tabs(lines);
  ImGui::PopStyleVar();
  DrawLines(lines, content, place, !using_it);
  std::optional<std::string> said = BuildField(place, !using_it, enter);
  EndPanel();
  open_ = open;
  if (!lines.empty()) {
    seen_ = lines.back();
  }
  return said;
}

void ChatWindow::Link(items::Stack stack, const ItemTable& items) {
  std::string typed = typing_.data();
  if (!typed.empty() && !typed.ends_with(' ')) {
    typed += ' ';
  }
  const std::string name = Bracketed(items, stack);
  typed += name;
  if (typed.size() > kMaxChatLength) {
    return;
  }
  typed.copy(typing_.data(), typed.size());
  typing_[typed.size()] = '\0';
  link_ = std::move(stack);
  link_name_ = name;
  open_ = true;
  focus_ = true;
  to_end_ = true;
}

void ChatWindow::Mark(const protocol::Mark& here) {
  std::string typed = typing_.data();
  if (!mark_name_.empty()) {
    if (const std::size_t at = typed.find(mark_name_);
        at != std::string::npos) {
      typed.erase(at, mark_name_.size());
    }
  }
  if (!typed.empty() && !typed.ends_with(' ')) {
    typed += ' ';
  }
  const std::string name = MarkName(here);
  typed += name;
  if (typed.size() > kMaxChatLength) {
    return;
  }
  typed.copy(typing_.data(), typed.size());
  typing_[typed.size()] = '\0';
  mark_name_ = name;
  open_ = true;
  focus_ = true;
  to_end_ = true;
}

bool ChatWindow::TakeMark(std::string& line) {
  const std::string name = std::exchange(mark_name_, {});
  const std::size_t at = name.empty() ? std::string::npos : line.find(name);
  if (at == std::string::npos) {
    return false;
  }
  line.replace(at, name.size(), kPlaceMark);
  return true;
}

std::optional<items::Stack> ChatWindow::TakeLink(std::string& line) {
  std::optional<items::Stack> link = std::exchange(link_, std::nullopt);
  const std::size_t at = line.find(link_name_);
  if (!link || at == std::string::npos) {
    return std::nullopt;
  }
  line.replace(at, link_name_.size(), kLinkMark);
  return link;
}

}  // namespace nanommo
