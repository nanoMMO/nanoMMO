#include "client/ui/login_screen.h"

#include <algorithm>
#include <cfloat>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>
#include <raylib.h>
#include "absl/strings/str_cat.h"
#include "absl/strings/str_join.h"
#include "absl/strings/str_split.h"
#include "absl/strings/substitute.h"
#include "extras/IconsFontAwesome6.h"

#include "client/i18n/messages.h"
#include "client/i18n/names.h"
#include "client/i18n/translations.h"
#include "client/platform/text_field.h"
#include "client/render/scene.h"
#include "client/ui/logo.h"
#include "client/ui/safe_area.h"
#include "client/ui/theme.h"
#include "common/protocol/limits.h"
#include "common/protocol/version.h"

namespace nanommo {

namespace {

constexpr ImGuiWindowFlags kWindowFlags = ImGuiWindowFlags_NoMove |
                                          ImGuiWindowFlags_NoResize |
                                          ImGuiWindowFlags_NoSavedSettings;

// A window that's only a place to draw in, and to take the mouse.
constexpr ImGuiWindowFlags kBare =
    ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBringToFrontOnFocus;

// How far a pixel of a drag turns the character, in radians.
constexpr float kTurnPerPixel = 0.012f;

// In seconds, how often the list of worlds asks for itself again.
constexpr double kRelist = 5.0;

// In points, from the corner of the window to the version.
constexpr float kCornerMargin = 14.0f;

// Under this height, in points at the interface's scale, as on a phone on its
// side, the panels on the right have their rows closer together, so they fit.
constexpr float kShortScreen = 560.0f;

// Places the next panel on the right, as the characters' and a new one's
// are, halfway down the screen's safe area, with its rows closer together on
// a short screen. PopStyleVar after its EndPanel.
void PlaceRightPanel(float width) {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const SafeArea safe = ScreenSafeArea();
  ImGui::SetNextWindowPos(
      {screen.x - safe.right - Ui(48.0f),
       safe.top + (screen.y - safe.top - safe.bottom) * 0.48f},
      ImGuiCond_Always, {1.0f, 0.5f});
  ImGui::SetNextWindowSize({Ui(width), 0.0f});
  const ImVec2 spacing = ImGui::GetStyle().ItemSpacing;
  ImGui::PushStyleVar(
      ImGuiStyleVar_ItemSpacing,
      {spacing.x, screen.y < Ui(kShortScreen) ? spacing.y * 0.4f : spacing.y});
}

// Places the next panel in the middle of the screen's safe area, as the
// login's is, with its rows closer together on a short screen. PopStyleVar
// after its EndPanel.
void PlaceMiddlePanel(float width) {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const bool short_screen = screen.y < Ui(kShortScreen);
  const SafeArea safe = ScreenSafeArea();
  ImGui::SetNextWindowPos(
      {screen.x / 2.0f, safe.top + (screen.y - safe.top - safe.bottom) / 2.0f},
      ImGuiCond_Always, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({Ui(width), 0.0f});
  const ImVec2 spacing = ImGui::GetStyle().ItemSpacing;
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,
                      {spacing.x, short_screen ? spacing.y * 0.4f : spacing.y});
}

// A fingerprint in four lines of eight bytes, as scripts/certificates.sh
// prints it.
void FourLines(const std::string& fingerprint) {
  const std::vector<std::string_view> pairs = absl::StrSplit(fingerprint, ':');
  for (std::size_t i = 0; i < pairs.size(); i += 8) {
    const std::size_t end = std::min(pairs.size(), i + 8);
    ImGui::TextUnformatted(
        absl::StrJoin(pairs.begin() + i, pairs.begin() + end, ":").c_str());
  }
}

// In points, how wide the buttons that do something are, such as entering
// the world, which side by side are one width.
constexpr float kActionWidth = 300.0f;

// In points, the space above and below the text in the login's fields, which
// makes them taller than the other windows' fields.
constexpr float kLoginFieldPadding = 11.0f;

// A field drawn as a well as wide as the panel, with its hint, already in the
// player's language, inside it while it's empty. Returns what TextField does.
bool WellField(const char* id, const char* hint, std::span<char> text,
               ImGuiInputTextFlags flags = 0) {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  // The field on top, and its well, drawn once the field's place is known,
  // beneath it. The well's gold rim shows the keys' focus, in place of
  // ImGui's square box round it.
  ImGui::PushStyleColor(ImGuiCol_NavCursor, IM_COL32(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(0, 0, 0, 0));
  ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(0, 0, 0, 0));
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);
  draw->ChannelsSplit(2);
  draw->ChannelsSetCurrent(1);
  ImGui::SetNextItemWidth(-FLT_MIN);
  const bool done = TextField(id, hint, text, flags);
  const bool active = ImGui::IsItemActive();
  const bool hovered = ImGui::IsItemHovered();
  draw->ChannelsSetCurrent(0);
  DrawWell(draw, ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), active,
           hovered);
  draw->ChannelsMerge();
  ImGui::PopStyleVar();
  ImGui::PopStyleColor(4);
  return done;
}

// Words to click, in small carved capitals, muted, and gold under the mouse,
// for what a player does less often than the buttons above them do. Returns
// whether they were clicked.
bool Link(const char* label) {
  const char* text = Tr(label);
  ImFont* font = GetFonts().title;
  const float size = Ui(14.0f);
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
  const bool clicked =
      ImGui::InvisibleButton(label, {extent.x, extent.y + Ui(4.0f)});
  const bool hovered = ImGui::IsItemHovered();
  const ImVec2 min = ImGui::GetItemRectMin();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  DrawShadowedText(draw, font, size, min,
                   hovered ? colors::kGoldLight : colors::kMuted, text);
  if (hovered) {
    const float under = min.y + extent.y + Ui(1.0f);
    draw->AddLine({min.x, under}, {min.x + extent.x, under}, colors::kGoldDark,
                  std::max(1.0f, Ui(1.0f)));
  }
  return clicked;
}

// How wide Link draws its words.
float LinkWidth(const char* label) {
  return GetFonts().title->CalcTextSizeA(Ui(14.0f), FLT_MAX, 0.0f, Tr(label)).x;
}

// A notice across the panel, as an error is, on a band of wine that fades to
// the right, with an edge on its left in the colour, its words wrapped.
void Notice(const char* text, ImU32 color) {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  ImFont* font = GetFonts().text;
  const float size = ImGui::GetFontSize();
  const float width = ImGui::GetContentRegionAvail().x;
  const float inset = Ui(12.0f);
  const float pad = Ui(7.0f);
  const float wrap = width - inset - pad;
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, wrap, text);
  const ImVec2 min = ImGui::GetCursorScreenPos();
  const ImVec2 max{min.x + width, min.y + extent.y + 2.0f * pad};
  ImGui::Dummy({width, max.y - min.y});
  draw->AddRectFilledMultiColor(
      min, max, Faded(colors::kWine, 0.8f), Faded(colors::kWine, 0.2f),
      Faded(colors::kWine, 0.2f), Faded(colors::kWine, 0.8f));
  draw->AddRectFilled(min, {min.x + Ui(2.0f), max.y}, color);
  draw->AddText(font, size, {min.x + inset, min.y + pad}, colors::kPaper, text,
                nullptr, wrap);
}

// Under a panel's buttons, Connecting… while the client asks the servers on
// another thread, or else the last error, while there is one.
void ShowStatus(const std::string& error, bool connecting) {
  if (connecting) {
    Notice(Tr("Connecting…"), colors::kGoldDark);
  } else if (!error.empty()) {
    Notice(error.c_str(), colors::kEmber);
  }
}

// The game's logo over the login's panel, whose top is at panel_top, as wide
// as looks best or as the room above the panel and across the screen lets it
// be, and left out where that would make it too small to read.
void DrawCrest(float panel_top) {
  constexpr float kWidest = 620.0f;
  constexpr float kNarrowest = 200.0f;
  const float across = ImGui::GetIO().DisplaySize.x;
  const float bottom = panel_top - Ui(26.0f);
  const float room = bottom - ScreenSafeArea().top - Ui(12.0f);
  const float width =
      std::min({Ui(kWidest), across - Ui(48.0f), room / LogoHeight(1.0f)});
  if (width < Ui(kNarrowest)) {
    return;
  }
  DrawLogo(ImGui::GetBackgroundDrawList(),
           {across / 2.0f, bottom - LogoHeight(width) / 2.0f}, width);
}

// A row to pick, as a world or a character is: its name, in carved capitals,
// with a line under it, lit while it's picked, with an ember's edge. Returns
// whether it was clicked, and sets twice when that was a double click.
bool Row(const char* id, const std::string& name, const std::string& line,
         bool picked, bool* twice = nullptr) {
  const float height = Ui(58.0f);
  const float width = ImGui::GetContentRegionAvail().x;
  const bool clicked = ImGui::InvisibleButton(id, {width, height});
  const bool hovered = ImGui::IsItemHovered();
  if (twice != nullptr) {
    *twice = hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
  }
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  if (picked) {
    draw->AddRectFilledMultiColor(
        min, max, Faded(colors::kCrimson, 0.55f), Faded(colors::kWine, 0.2f),
        Faded(colors::kWine, 0.2f), Faded(colors::kCrimson, 0.55f));
    draw->AddRectFilled(min, {min.x + Ui(3.0f), max.y}, colors::kEmber);
    draw->AddRect(min, max, Faded(colors::kGoldDark, 0.7f), 0.0f, 0, Ui(1.0f));
  } else if (hovered) {
    draw->AddRectFilled(min, max, Faded(colors::kWine, 0.45f));
  }
  DrawGradientText(draw, GetFonts().title, Ui(18.0f),
                   {min.x + Ui(14.0f), min.y + Ui(8.0f)},
                   picked ? colors::kGoldLight : colors::kPaper,
                   picked ? colors::kGold : colors::kMuted, name.c_str());
  DrawShadowedText(draw, GetFonts().text, Ui(15.0f),
                   {min.x + Ui(14.0f), min.y + Ui(32.0f)}, colors::kMuted,
                   line.c_str());
  return clicked;
}

// A button with a triangle on it, pointing the way: left, for a way below
// zero, or right.
bool Arrow(const char* id, float width, float way) {
  const bool clicked = GameButton(id, width);
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();
  // In the middle of the button's face, which sinks onto its block while it's
  // held.
  const float depth = ButtonShadow(max.y - min.y);
  const float sunk = ImGui::IsItemActive() ? depth : 0.0f;
  const ImVec2 centre{(min.x + max.x) / 2.0f,
                      (min.y + max.y - depth) / 2.0f + sunk};
  const float half = Ui(6.0f);
  ImVec2 tip{centre.x + way * half, centre.y};
  ImVec2 top{centre.x - way * half * 0.7f, centre.y - half};
  ImVec2 bottom{centre.x - way * half * 0.7f, centre.y + half};
  // ImGui smooths the edges of a shape whose corners go round clockwise.
  if (way < 0.0f) {
    std::swap(top, bottom);
  }
  ImGui::GetWindowDrawList()->AddTriangleFilled(tip, bottom, top,
                                                colors::kPaper);
  return clicked;
}

// One of a few, by its name, between an arrow back and an arrow on, which go
// round them, under its label, in the player's language. With only one,
// there's nothing to choose, so it isn't shown.
void Stepper(const char* label, const std::vector<std::string>& names,
             uint32_t* at) {
  if (names.size() < 2) {
    return;
  }
  ImGui::TextDisabled("%s", Tr(label));
  const auto count = static_cast<uint32_t>(names.size());
  *at %= count;
  ImGui::PushID(label);
  const float arrow = Ui(38.0f);
  const float gap = ImGui::GetStyle().ItemSpacing.x;
  const float middle = ImGui::GetContentRegionAvail().x - 2.0f * (arrow + gap);
  if (Arrow("##back", arrow, -1.0f)) {
    *at = (*at + count - 1) % count;
  }
  ImGui::SameLine();
  ImGui::Dummy({middle, Ui(kButtonHeight)});
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();
  ImFont* font = GetFonts().text;
  const float size = Ui(17.0f);
  const std::string& name = names[*at];
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, name.c_str());
  DrawShadowedText(
      ImGui::GetWindowDrawList(), font, size,
      {(min.x + max.x - extent.x) / 2.0f, (min.y + max.y - extent.y) / 2.0f},
      colors::kPaper, name.c_str());
  ImGui::SameLine();
  if (Arrow("##on", arrow, 1.0f)) {
    *at = (*at + 1) % count;
  }
  ImGui::PopID();
}

// The players' colours, as 0xRRGGBBAA, for the shirt's swatches.
google::protobuf::RepeatedField<uint32_t> Shirts() {
  google::protobuf::RepeatedField<uint32_t> colors;
  for (int shirt = 0; shirt < kShirtColors; ++shirt) {
    colors.Add(static_cast<uint32_t>(
        ColorToInt(ShirtColor(static_cast<uint32_t>(shirt)))));
  }
  return colors;
}

// Colours, as 0xRRGGBBAA, each a round swatch to click, with gold round the
// one picked, under its label, in the player's language, unless there's only
// one.
void Swatches(const char* label,
              const google::protobuf::RepeatedField<uint32_t>& palette,
              uint32_t* at, bool by_lightness = false) {
  if (palette.size() < 2) {
    return;
  }
  ImGui::TextDisabled("%s", Tr(label));
  *at %= static_cast<uint32_t>(palette.size());
  ImGui::PushID(label);
  const float size = Ui(34.0f);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  // In the list's order, or from the lightest to the darkest, as many to a
  // row as fit.
  std::vector<int> order(palette.size());
  std::iota(order.begin(), order.end(), 0);
  if (by_lightness) {
    auto lightness = [&](int i) {
      const Color c = GetColor(palette[i]);
      return 0.299f * c.r + 0.587f * c.g + 0.114f * c.b;
    };
    std::ranges::stable_sort(
        order, [&](int a, int b) { return lightness(a) > lightness(b); });
  }
  const float step = size + ImGui::GetStyle().ItemSpacing.x;
  const int per_row =
      std::max(1, static_cast<int>((ImGui::GetContentRegionAvail().x +
                                    ImGui::GetStyle().ItemSpacing.x) /
                                   step));
  for (int n = 0; n < palette.size(); ++n) {
    const int i = order[n];
    if (n % per_row != 0) {
      ImGui::SameLine();
    }
    ImGui::PushID(i);
    if (ImGui::InvisibleButton("##swatch", {size, size})) {
      *at = static_cast<uint32_t>(i);
    }
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    const ImVec2 centre{(min.x + max.x) / 2.0f, (min.y + max.y) / 2.0f};
    const Color color = GetColor(palette[i]);
    draw->AddCircleFilled(centre, size * 0.36f,
                          IM_COL32(color.r, color.g, color.b, 255));
    draw->AddCircle(centre, size * 0.36f, colors::kShadow, 0, Ui(1.0f));
    if (*at == static_cast<uint32_t>(i)) {
      draw->AddCircle(centre, size * 0.47f, colors::kGold, 0, Ui(2.0f));
    } else if (hovered) {
      draw->AddCircle(centre, size * 0.47f, Faded(colors::kPaper, 0.5f), 0,
                      Ui(1.5f));
    }
    ImGui::PopID();
  }
  ImGui::PopID();
}

// What each build or way to wear the hair is called, in the player's
// language, or, without a name, its number.
template <typename Named>
std::vector<std::string> NamesOf(
    const google::protobuf::RepeatedPtrField<Named>& each) {
  std::vector<std::string> names;
  names.reserve(each.size());
  for (int i = 0; i < each.size(); ++i) {
    names.push_back(each[i].name().empty() ? absl::StrCat(i + 1)
                                           : NameOf(each[i]));
  }
  return names;
}

}  // namespace

Figure LoginScreen::FigureOf(const protocol::CharacterListing& character,
                             const ItemTable& items,
                             const figures::Figures& figures) {
  Figure figure;
  figure.id = character.id();
  if (character.has_looks()) {
    figure.features = FeaturesOf(figures, character.looks());
  }
  figure.name = character.name();
  figure.level = static_cast<int>(character.level());
  figure.weapon = character.weapon();
  figure.wearing = {character.wearing().begin(), character.wearing().end()};
  // A character that's never entered gets the kit as it does: it's shown in
  // it now, the way the world will dress it.
  if (character.fresh()) {
    std::vector<items::Slot> taken;
    for (const items::Stack& stack : items.starting) {
      const auto item = items.by_id.find(stack.item());
      if (item == items.by_id.end() || !item->second.has_equip()) {
        continue;
      }
      const items::Slot slot = item->second.equip().slot();
      if (std::ranges::find(taken, slot) != taken.end()) {
        continue;
      }
      taken.push_back(slot);
      if (slot == items::SLOT_MAIN_HAND) {
        figure.weapon = stack.item();
      } else {
        figure.wearing.push_back(stack.item());
      }
    }
  }
  figure.from = protocol::MOTION_IDLE;
  figure.to = protocol::MOTION_IDLE;
  figure.blend = 1.0f;
  return figure;
}

std::optional<protocol::LoginRequest> LoginScreen::Build() {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  ImDrawList* back = ImGui::GetBackgroundDrawList();
  DrawBackdrop(back, screen, static_cast<float>(ImGui::GetTime()));

  // The version, in the corner, as most other games show it, so a player can
  // tell which one they have.
  // Clear of a phone's rounded corner.
  const SafeArea safe = ScreenSafeArea();
  const std::string version = absl::StrCat("nanoMMO ", kVersion);
  ImFont* font = GetFonts().text;
  const float size = Ui(14.0f);
  const ImVec2 extent =
      font->CalcTextSizeA(size, FLT_MAX, 0.0f, version.c_str());
  back->AddText(font, size,
                {screen.x - safe.right - extent.x - Ui(kCornerMargin),
                 screen.y - safe.bottom - extent.y - Ui(kCornerMargin)},
                colors::kFaint, version.c_str());

  if (!lost_.empty()) {
    BuildLost();
    return std::nullopt;
  }
  ImGui::BeginDisabled(connecting_);
  std::optional<protocol::LoginRequest> request;
  switch (step_) {
    case Step::kAccount:
      if (question_) {
        BuildQuestion();
      } else {
        request = BuildAccount();
      }
      break;
    case Step::kWorlds:
      request = BuildWorlds();
      break;
    case Step::kCharacters:
      request = BuildCharacters();
      break;
    case Step::kCreate:
      request = BuildCreate();
      break;
  }
  ImGui::EndDisabled();
  return request;
}

void LoginScreen::Show(const protocol::LoginReply& reply) {
  // The server's sentence, in the language in use. A login server before
  // 0.96.0, which turns this client away for its version, sends the English
  // alone.
  error_ = reply.ok()        ? ""
           : reply.has_why() ? Translated(reply.why())
                             : reply.error();
  // Without a session, the login failed, or the one we had ran out: back to
  // the login, with what the server said.
  if (reply.session().empty()) {
    session_.clear();
    step_ = Step::kAccount;
    return;
  }
  if (session_.empty()) {
    step_ = Step::kWorlds;
  }
  session_ = reply.session();
  if (reply.ok()) {
    worlds_ = {reply.worlds().begin(), reply.worlds().end()};
    selected_world_ = std::clamp(
        selected_world_, 0, std::max(static_cast<int>(worlds_.size()) - 1, 0));
  }
  characters_ = {reply.characters().begin(), reply.characters().end()};
  // The one just made, by its name, or else the one picked, while it's
  // still there, or else the first.
  const std::vector<const protocol::CharacterListing*> here = Here();
  const auto named = std::ranges::find_if(
      here, [&](const auto* c) { return c->name() == new_name_.data(); });
  if (reply.ok() && named != here.end() && new_name_[0] != '\0') {
    picked_ = (*named)->id();
    new_name_.fill('\0');
    // Made: back to the characters, with them picked.
    if (step_ == Step::kCreate) {
      step_ = Step::kCharacters;
    }
  } else if (std::ranges::none_of(
                 here, [&](const auto* c) { return c->id() == picked_; })) {
    picked_ = here.empty() ? 0 : here.front()->id();
  }
}

void LoginScreen::set_server(const std::string& address, std::string hint) {
  const std::size_t length = std::min(address.size(), server_.size() - 1);
  std::copy_n(address.begin(), length, server_.begin());
  server_[length] = '\0';
  server_hint_ = std::move(hint);
}

void LoginScreen::AskTrust(const std::string& address,
                           const std::string& fingerprint) {
  question_ = Question{.address = address, .fingerprint = fingerprint};
  error_.clear();
}

void LoginScreen::ShowChanged(const std::string& address,
                              const std::string& day,
                              const std::string& trusted,
                              const std::string& fingerprint) {
  question_ = Question{.changed = true,
                       .address = address,
                       .fingerprint = fingerprint,
                       .day = day,
                       .trusted = trusted};
  error_.clear();
}

std::string LoginScreen::character_name() const {
  const auto found = std::ranges::find_if(
      characters_, [&](const auto& c) { return c.id() == picked_; });
  return found != characters_.end() ? found->name() : "";
}

protocol::LoginRequest LoginScreen::WithSession() const {
  protocol::LoginRequest request;
  request.set_session(session_);
  return request;
}

std::vector<const protocol::CharacterListing*> LoginScreen::Here() const {
  std::vector<const protocol::CharacterListing*> here;
  for (const protocol::CharacterListing& character : characters_) {
    if (world_ && character.world() == world_->name()) {
      here.push_back(&character);
    }
  }
  return here;
}

int LoginScreen::CountIn(const std::string& world) const {
  return static_cast<int>(std::ranges::count_if(
      characters_, [&](const auto& c) { return c.world() == world; }));
}

std::optional<protocol::LoginRequest> LoginScreen::BuildAccount() {
  PlaceMiddlePanel(400.0f);
  // The form stands on the embers alone, under the game's logo, its fields
  // and buttons framed enough by themselves.
  ImGui::Begin("##account", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoBackground |
                   ImGuiWindowFlags_NoSavedSettings);
  DrawCrest(ImGui::GetWindowPos().y);
  const char* username = Tr("Username");
  const char* password = Tr("Password");
  const ImGuiStyle& style = ImGui::GetStyle();
  const ImVec2 padding{style.FramePadding.x, Ui(kLoginFieldPadding)};
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, padding);
  if (ImGui::IsWindowAppearing()) {
    ImGui::SetKeyboardFocusHere();
  }
  WellField("##name", username, username_);
  ImGui::Dummy({1.0f, Ui(4.0f)});
  const bool enter = WellField(
      "##password", password, password_,
      ImGuiInputTextFlags_Password | ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::PopStyleVar();
  ImGui::Spacing();
  ImGui::Spacing();
  // Side by side, halves of the fields' width.
  const float half =
      (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) /
      2.0f;
  const bool log_in = GameButton("Log in", half, true) || enter;
  ImGui::SameLine();
  const bool create = GameButton("Register", half);
  ImGui::Spacing();
  // What's done less often, as links in a line under them, in the middle, the
  // one that opens the Server row, where there's a row to open, and a world
  // of the client's own, for a download without a server.
  const float gap = Ui(30.0f);
  const float links =
      (server_hint_ ? LinkWidth(N_("Server host")) + gap : 0.0f) +
      LinkWidth(N_("Play offline"));
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() +
                       (ImGui::GetContentRegionAvail().x - links) / 2.0f);
  bool opened = false;
  if (server_hint_) {
    if (Link(N_("Server host"))) {
      server_open_ = !server_open_;
      opened = server_open_;
    }
    ImGui::SameLine(0.0f, gap);
  }
  offline_ = Link(N_("Play offline"));
  if (server_hint_ && server_open_) {
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, padding);
    // The address takes the keys as the row opens, which a player opens it
    // for.
    if (opened) {
      ImGui::SetKeyboardFocusHere();
    }
    WellField("##server", server_hint_->c_str(), server_);
    ImGui::PopStyleVar();
    if (!server_note_.empty()) {
      Notice(server_note_.c_str(), colors::kFlame);
    }
  }
  ShowStatus(error_, connecting_);
  ImGui::End();
  ImGui::PopStyleVar();

  if (!log_in && !create) {
    return std::nullopt;
  }
  protocol::LoginRequest request;
  request.set_username(username_.data());
  request.set_password(password_.data());
  request.set_new_account(create);
  request.set_version(kVersion);
  // We don't keep the password once it's on its way: the session the reply
  // brings stands in for it.
  password_.fill('\0');
  error_.clear();
  return request;
}

void LoginScreen::BuildQuestion() {
  if (!question_) {
    return;
  }
  const Question question = *question_;
  PlaceMiddlePanel(420.0f);
  const bool changed = question.changed;
  if (changed) {
    BeginPanel("Another authority###question", nullptr, kWindowFlags);
  } else {
    BeginPanel("A new server###question", nullptr, kWindowFlags);
  }
  ImGui::PushTextWrapPos(0.0f);
  if (changed) {
    // Remade certificates bring a new authority, as would someone in between,
    // and the player tells the two apart by asking the server's owner. The
    // trusted one stays until the player trusts the new one.
    ImGui::TextUnformatted(
        (question.day.empty()
             ? absl::Substitute(Tr("The server at $0 sent a certificate from "
                                   "an authority other than the one trusted "
                                   "for it."),
                                question.address)
             : absl::Substitute(Tr("The server at $0 sent a certificate from "
                                   "an authority other than the one trusted "
                                   "for it on $1."),
                                question.address, question.day))
            .c_str());
    ImGui::TextDisabled("%s", Tr("Trusted"));
    if (question.trusted.empty()) {
      ImGui::TextUnformatted(Tr("Its file holds no certificate."));
    } else {
      FourLines(question.trusted);
    }
    ImGui::TextDisabled("%s", Tr("Sent now"));
    FourLines(question.fingerprint);
    ImGui::TextDisabled(
        "%s", Tr("New certificates on the server bring a new authority, and "
                 "so would someone between this client and the server. Trust "
                 "the new one if its fingerprint is the one the server's "
                 "owner gave you."));
  } else {
    ImGui::TextUnformatted(
        absl::Substitute(Tr("This client hasn't met the server at $0 before."),
                         question.address)
            .c_str());
    ImGui::TextDisabled("%s", Tr("SHA-256 fingerprint"));
    FourLines(question.fingerprint);
    ImGui::TextDisabled("%s", Tr("Trust it if the fingerprint is the one the "
                                 "server's owner gave you."));
  }
  ImGui::PopTextWrapPos();
  ImGui::Spacing();
  // Cancel comes first, which a keyboard reaches before Trust.
  const float half =
      (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) /
      2.0f;
  const bool cancel = GameButton("Cancel", half);
  ImGui::SameLine();
  // A changed authority stopped the login, which is what its panel is for, so
  // its Trust is a plain button.
  const bool trust = GameButton("Trust", half, !changed);
  EndPanel();
  ImGui::PopStyleVar();

  if (cancel || trust) {
    answer_ = cancel ? Answer::kCancel : Answer::kTrust;
    question_.reset();
  }
}

void LoginScreen::BuildLost() {
  PlaceMiddlePanel(420.0f);
  BeginPanel("##lost", nullptr, kWindowFlags);
  ImGui::TextWrapped(ICON_FA_LINK_SLASH " %s", lost_.c_str());
  ImGui::Spacing();
  const bool on = GameButton("Continue", -1.0f, true);
  EndPanel();
  ImGui::PopStyleVar();
  if (on) {
    lost_.clear();
  }
}

std::optional<protocol::LoginRequest> LoginScreen::BuildWorlds() {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  ImGui::SetNextWindowPos({screen.x / 2.0f, screen.y * 0.5f}, ImGuiCond_Always,
                          {0.5f, 0.5f});
  ImGui::SetNextWindowSize({Ui(480.0f), 0.0f});
  // The arrow keys and Enter pick a world, so ImGui's own keyboard navigation
  // stays out of this window.
  BeginPanel("Choose a world", nullptr, kWindowFlags | ImGuiWindowFlags_NoNav);
  // The list asks again as it opens, on F5, and every few seconds while it's
  // open, so that a world that comes up shows by itself.
  const double now = ImGui::GetTime();
  bool refresh = ImGui::IsWindowAppearing() ||
                 ImGui::IsKeyPressed(ImGuiKey_F5) ||
                 (!connecting_ && now - listed_at_ >= kRelist);
  if (refresh) {
    listed_at_ = now;
  }
  const int count = static_cast<int>(worlds_.size());
  if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) && selected_world_ + 1 < count) {
    ++selected_world_;
  }
  if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) && selected_world_ > 0) {
    --selected_world_;
  }
  bool pick = ImGui::IsKeyPressed(ImGuiKey_Enter);

  for (int i = 0; i < count; ++i) {
    const protocol::WorldListing& world = worlds_[i];
    // Translators: How many are playing in the world.
    std::vector<std::string> line = {absl::Substitute(
        TrN("$0 playing", "$0 playing", world.players()), world.players())};
    if (const int yours = CountIn(world.name()); yours > 0) {
      line.push_back(absl::Substitute(Tr("$0 of your characters"), yours));
    }
    if (world.content() != content_) {
      line.push_back(Tr("other content"));
    }
    ImGui::PushID(i);
    bool twice = false;
    if (Row("##world", world.name(), absl::StrJoin(line, ", "),
            i == selected_world_, &twice)) {
      selected_world_ = i;
    }
    pick = pick || twice;
    ImGui::PopID();
  }
  if (count == 0) {
    // A world is a nanommo_server, which Consul lists once it's started.
    ImGui::TextDisabled("%s", Tr("No worlds are up."));
    ImGui::TextDisabled("%s", Tr("Start nanommo_server, and it shows here."));
  }
  ImGui::Spacing();
  const float half =
      (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) /
      2.0f;
  const bool log_out = GameButton("Log out", half);
  ImGui::SameLine();
  pick = GameButton("Continue", half, true) || pick;
  ShowStatus(error_, connecting_);
  EndPanel();

  if (log_out) {
    session_.clear();
    characters_.clear();
    error_.clear();
    step_ = Step::kAccount;
    return std::nullopt;
  }
  if (pick && count > 0) {
    const protocol::WorldListing& picked = worlds_[selected_world_];
    // A client draws what the world sends from its own content, so with
    // other content, it would draw the wrong things, or nothing.
    if (picked.content() != content_) {
      error_ = absl::Substitute(Tr("$0 has other content than this client, so "
                                   "they can't play together."),
                                picked.name());
    } else {
      world_ = picked;
      error_.clear();
      deleting_ = false;
      step_ = Step::kCharacters;
      const std::vector<const protocol::CharacterListing*> here = Here();
      picked_ = here.empty() ? 0 : here.front()->id();
      // Nobody here yet: straight to making someone.
      if (here.empty()) {
        StartCreating();
      }
      return std::nullopt;
    }
  }
  if (!refresh) {
    return std::nullopt;
  }
  return WithSession();
}

std::optional<protocol::LoginRequest> LoginScreen::BuildCharacters() {
  if (!world_) {
    return std::nullopt;
  }
  const protocol::WorldListing& world = *world_;
  const std::vector<const protocol::CharacterListing*> here = Here();
  const auto picked = std::ranges::find_if(
      here, [&](const auto* c) { return c->id() == picked_; });
  const protocol::CharacterListing* character =
      picked != here.end() ? *picked : nullptr;
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const bool typing = ImGui::GetIO().WantTextInput;
  if (!typing && !here.empty() && picked != here.end()) {
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) && picked + 1 != here.end()) {
      picked_ = (*(picked + 1))->id();
      deleting_ = false;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) && picked != here.begin()) {
      picked_ = (*(picked - 1))->id();
      deleting_ = false;
    }
  }

  // Back to the worlds, in the top left.
  ImGui::SetNextWindowPos({ScreenSafeArea().left + Ui(24.0f), Ui(24.0f)});
  ImGui::Begin("##back", nullptr, kBare | ImGuiWindowFlags_AlwaysAutoResize);
  const bool back = GameButton("«  Worlds");
  ImGui::End();

  // Its buttons to enter the world, at the bottom, under the stage.
  const float buttons = screen.y - ScreenSafeArea().bottom -
                        Ui(36.0f + kButtonHeight) -
                        2.0f * ImGui::GetStyle().WindowPadding.y;
  if (character != nullptr) {
    DrawStage(buttons);
  }

  // The characters, and a way to make a new one, on the right.
  PlaceRightPanel(360.0f);
  BeginPanel((world.name() + "###characters").c_str(), nullptr,
             kWindowFlags | ImGuiWindowFlags_NoNav);
  // Back from the world, or in from the worlds: the list as it is now.
  const bool refresh = ImGui::IsWindowAppearing();
  for (const protocol::CharacterListing* each : here) {
    ImGui::PushID(static_cast<int>(each->id()));
    // Translators: $0 is their level, and $1 the land they're in.
    if (Row("##character", each->name(),
            absl::Substitute(Tr("Level $0, $1"), each->level(),
                             LandName(each->land())),
            each->id() == picked_)) {
      picked_ = each->id();
      deleting_ = false;
    }
    // A right click on a character offers to delete them, which the buttons
    // at the bottom then ask about.
    if (ImGui::BeginPopupContextItem("##more")) {
      ImGui::PushStyleColor(ImGuiCol_Text, colors::kEmber);
      if (ImGui::Selectable(Tr("Delete"))) {
        picked_ = each->id();
        deleting_ = true;
      }
      ImGui::PopStyleColor();
      ImGui::EndPopup();
    }
    ImGui::PopID();
  }
  if (here.empty()) {
    ImGui::TextDisabled("%s", Tr("Nobody yet."));
  }
  // The login server would turn a fifth away, so we don't ask it to.
  const bool room = static_cast<int>(here.size()) < kCharactersPerWorld;
  if (!room) {
    ImGui::Spacing();
    ImGui::TextDisabled(
        "%s", absl::Substitute(Tr("$0 is the most a world has room for."),
                               kCharactersPerWorld)
                  .c_str());
  }
  ShowStatus(error_, connecting_);
  const ImVec2 list_min = ImGui::GetWindowPos();
  const ImVec2 list_size = ImGui::GetWindowSize();
  EndPanel();
  ImGui::PopStyleVar();

  // A new one, under the list, as wide as it.
  bool create = false;
  if (room) {
    ImGui::SetNextWindowPos({list_min.x, list_min.y + list_size.y + Ui(6.0f)});
    ImGui::SetNextWindowSize({list_size.x, 0.0f});
    ImGui::Begin("##create", nullptr, kBare);
    create = GameButton("Create adventurer", -1.0f, here.empty());
    ImGui::End();
  }

  // Into the world, at the bottom, or whether to delete the one picked, once
  // a right click on them has asked to.
  bool enter = false;
  bool delete_it = false;
  if (character != nullptr) {
    ImGui::SetNextWindowPos(
        {screen.x * 0.42f, screen.y - ScreenSafeArea().bottom - Ui(36.0f)},
        ImGuiCond_Always, {0.5f, 1.0f});
    ImGui::Begin("##enter", nullptr, kBare | ImGuiWindowFlags_AlwaysAutoResize);
    if (!deleting_) {
      enter = GameButton("Enter the world", Ui(kActionWidth), true) ||
              (!typing && ImGui::IsKeyPressed(ImGuiKey_Enter));
    } else {
      ImGui::TextColored(
          {1.0f, 0.7f, 0.4f, 1.0f}, "%s",
          absl::Substitute(Tr("Delete $0 for good?"), character->name())
              .c_str());
      delete_it = GameButton("Delete", Ui(kActionWidth), true);
      ImGui::SameLine();
      if (GameButton("Keep", Ui(kActionWidth))) {
        deleting_ = false;
      }
    }
    ImGui::End();
  }

  if (back) {
    step_ = Step::kWorlds;
    error_.clear();
    deleting_ = false;
    return std::nullopt;
  }
  if (create) {
    StartCreating();
    return std::nullopt;
  }
  protocol::LoginRequest request = WithSession();
  if (enter && character != nullptr) {
    request.set_enter(true);
    request.set_character(character->id());
  } else if (delete_it && character != nullptr) {
    request.set_delete_character(true);
    request.set_character(character->id());
    deleting_ = false;
  } else if (!refresh) {
    return std::nullopt;
  }
  error_.clear();
  return request;
}

std::optional<protocol::LoginRequest> LoginScreen::BuildCreate() {
  if (!world_) {
    return std::nullopt;
  }

  // Back to the characters, in the top left.
  ImGui::SetNextWindowPos({ScreenSafeArea().left + Ui(24.0f), Ui(24.0f)});
  ImGui::Begin("##back", nullptr, kBare | ImGuiWindowFlags_AlwaysAutoResize);
  const bool back = GameButton("«  Characters");
  ImGui::End();

  DrawStage(ImGui::GetIO().DisplaySize.y - ScreenSafeArea().bottom);

  // Their name, and how they look, on the right. Each change shows on the
  // stage straight away.
  PlaceRightPanel(380.0f);
  BeginPanel("Create adventurer###create", nullptr,
             kWindowFlags | ImGuiWindowFlags_NoNav);
  ImGui::TextDisabled("%s", Tr("Name"));
  if (ImGui::IsWindowAppearing()) {
    ImGui::SetKeyboardFocusHere();
  }
  ImGui::SetNextItemWidth(-FLT_MIN);
  const bool named = TextField("##name", Tr("Their name"), new_name_,
                               ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::Spacing();
  uint32_t build = looks_.build();
  uint32_t skin = looks_.skin();
  uint32_t hair = looks_.hair();
  uint32_t hair_color = looks_.hair_color();
  uint32_t shirt = looks_.shirt();
  Stepper("Build", NamesOf(rig_.builds()), &build);
  Swatches("Skin", figures_.skins(), &skin, true);
  Stepper("Hair", NamesOf(figures_.hairs()), &hair);
  Swatches("Hair colour", figures_.hair_colors(), &hair_color);
  Swatches("Shirt", Shirts(), &shirt);
  looks_.set_build(build);
  looks_.set_skin(skin);
  looks_.set_hair(hair);
  looks_.set_hair_color(hair_color);
  looks_.set_shirt(shirt);
  ImGui::Spacing();
  ImGui::Spacing();
  const float half =
      (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) /
      2.0f;
  // Side by side, and as big as each other, though only Create's lit.
  if (GameButton("Random", half)) {
    PickAnyLooks();
  }
  ImGui::SameLine();
  const bool create = GameButton("Create", half, true) || named;
  ShowStatus(error_, connecting_);
  EndPanel();
  ImGui::PopStyleVar();

  if (back) {
    step_ = Step::kCharacters;
    error_.clear();
    return std::nullopt;
  }
  if (!create || !world_) {
    return std::nullopt;
  }
  // The reply lists them, and Show picks them and goes back to the
  // characters; or it says what's wrong, such as a name that's taken, and we
  // stay, with all that was chosen.
  protocol::LoginRequest request = WithSession();
  request.set_create_character(true);
  request.set_world(world_->name());
  request.set_name(new_name_.data());
  *request.mutable_looks() = looks_;
  error_.clear();
  return request;
}

void LoginScreen::DrawStage(float bottom) {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  // As tall as it can be, so a phone on its side has a smaller one, higher
  // up, and as wide, for the sword as the character turns.
  const float tall = std::min(Ui(600.0f), bottom - Ui(kCornerMargin));
  const ImVec2 stage{tall, tall};
  const ImVec2 stage_min{
      screen.x * 0.42f - stage.x / 2.0f,
      std::min(screen.y * 0.5f - stage.y / 2.0f, bottom - stage.y)};
  const ImVec2 stage_max{stage_min.x + stage.x, stage_min.y + stage.y};
  ImGui::SetNextWindowPos(stage_min);
  ImGui::SetNextWindowSize(stage);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0f, 0.0f});
  ImGui::Begin("##stage", nullptr, kBare);
  ImGui::PopStyleVar();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  // The fire's glow behind, and nothing on the floor.
  const ImVec2 middle{(stage_min.x + stage_max.x) / 2.0f,
                      (stage_min.y + stage_max.y) / 2.0f};
  for (int ring = 8; ring >= 1; --ring) {
    const float share = static_cast<float>(ring) / 8.0f;
    draw->AddEllipseFilled(middle,
                           {stage.x * 0.55f * share, stage.y * 0.55f * share},
                           Faded(colors::kCrimson, 0.035f));
  }
  ImGui::SetCursorScreenPos(stage_min);
  ImGui::InvisibleButton("##preview", stage);
  // OpenGL keeps the rows bottom up, so the UVs turn the picture over.
  draw->AddImage(static_cast<ImTextureID>(preview_.texture().id), stage_min,
                 stage_max, {0.0f, 1.0f}, {1.0f, 0.0f});
  const ImGuiIO& io = ImGui::GetIO();
  if (ImGui::IsItemActive()) {
    turn_ += io.MouseDelta.x * kTurnPerPixel / UiScale();
  }
  if (ImGui::IsItemHovered()) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
  }
  ImGui::End();
}

void LoginScreen::StartCreating() {
  step_ = Step::kCreate;
  new_name_.fill('\0');
  error_.clear();
  deleting_ = false;
  turn_ = 0.0f;
  PickAnyLooks();
}

void LoginScreen::PickAnyLooks() {
  const auto any = [](int count) {
    return count > 0 ? static_cast<uint32_t>(GetRandomValue(0, count - 1)) : 0u;
  };
  looks_.set_build(any(rig_.builds_size()));
  looks_.set_skin(any(figures_.skins_size()));
  looks_.set_hair_color(any(figures_.hair_colors_size()));
  looks_.set_hair(any(figures_.hairs_size()));
  looks_.set_shirt(any(kShirtColors));
}

protocol::CharacterListing LoginScreen::Draft() const {
  protocol::CharacterListing draft;
  draft.set_name(new_name_.data());
  draft.set_level(1);
  draft.set_fresh(true);
  *draft.mutable_looks() = looks_;
  return draft;
}

void LoginScreen::Render(const Renderer& renderer) {
  // The one being made, or the one picked.
  std::optional<protocol::CharacterListing> shown;
  if (step_ == Step::kCreate) {
    shown = Draft();
  } else if (step_ == Step::kCharacters && world_) {
    const auto found = std::ranges::find_if(
        characters_, [&](const auto& c) { return c.id() == picked_; });
    if (found != characters_.end()) {
      shown = *found;
    }
  }
  if (!shown) {
    return;
  }
  Figure figure = FigureOf(*shown, items_, figures_);
  figure.yaw = turn_;
  // Its idle, from when the client started: it breathes, and looks round.
  figure.to_time = static_cast<float>(GetTime());
  // Five metres in front of the character and a little above its middle, the
  // camera shows all of it from the feet to above the head, the sword
  // included, however it's turned.
  const Camera3D camera{
      .position = {0.0f, 1.05f, 5.0f},
      .target = {0.0f, 0.95f, 0.0f},
      .up = {0.0f, 1.0f, 0.0f},
      .fovy = 30.0f,
      .projection = CAMERA_PERSPECTIVE,
  };
  preview_.RenderPreview(renderer, figure, camera);
}

}  // namespace nanommo
