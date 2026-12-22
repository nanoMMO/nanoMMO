#include "client/ui/login_screen.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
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
#include "client/render/login_scene.h"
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

constexpr ImGuiWindowFlags kBare =
    ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
    ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings |
    ImGuiWindowFlags_NoNav;

// As wide as the screen, and behind the other windows.
constexpr ImGuiWindowFlags kBehind =
    kBare | ImGuiWindowFlags_NoBringToFrontOnFocus;

// In radians.
constexpr float kTurnPerPixel = 0.012f;

// In seconds, how often the list of worlds is asked for again.
constexpr double kRelist = 5.0;

// In points.
constexpr float kCornerMargin = 14.0f;

// Under this height in points, the panels' rows are closer together.
constexpr float kShortScreen = 560.0f;

// PopStyleVar after its EndPanel.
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

// Stands on the bottom of the screen, as tall as what's in it.
void PlaceAtBottom(float width) {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const SafeArea safe = ScreenSafeArea();
  ImGui::SetNextWindowPos(
      {screen.x / 2.0f,
       screen.y - safe.bottom - Ui(screen.y < Ui(kShortScreen) ? 6.0f : 26.0f)},
      ImGuiCond_Always, {0.5f, 1.0f});
  ImGui::SetNextWindowSize({std::min(Ui(width), screen.x), 0.0f});
}

// In four lines of eight bytes, as scripts/certificates.sh prints it.
void FourLines(const std::string& fingerprint) {
  const std::vector<std::string_view> pairs = absl::StrSplit(fingerprint, ':');
  for (std::size_t i = 0; i < pairs.size(); i += 8) {
    const std::size_t end = std::min(pairs.size(), i + 8);
    ImGui::TextUnformatted(
        absl::StrJoin(pairs.begin() + i, pairs.begin() + end, ":").c_str());
  }
}

// In points.
constexpr float kLoginFieldPadding = 11.0f;

bool WellField(const char* id, const char* hint, std::span<char> text,
               ImGuiInputTextFlags flags = 0) {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  // Its gold rim stands in for ImGui's focus box.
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

float LinkWidth(const char* label) {
  return GetFonts().title->CalcTextSizeA(Ui(14.0f), FLT_MAX, 0.0f, Tr(label)).x;
}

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

void ShowStatus(const std::string& error, bool connecting) {
  if (connecting) {
    Notice(Tr("Connecting…"), colors::kGoldDark);
  } else if (!error.empty()) {
    Notice(error.c_str(), colors::kEmber);
  }
}

void DrawCrest(float form_top) {
  constexpr float kWidest = 780.0f;
  constexpr float kNarrowest = 200.0f;
  const float across = ImGui::GetIO().DisplaySize.x;
  const float top = ScreenSafeArea().top + Ui(12.0f);
  const float bottom = form_top - Ui(20.0f);
  const float width = std::min(
      {Ui(kWidest), across - Ui(48.0f), (bottom - top) / LogoHeight(1.0f)});
  if (width < Ui(kNarrowest)) {
    return;
  }
  // Up in the sky, clear of the crater where there's room.
  const float middle =
      std::max(top + LogoHeight(width) / 2.0f, top + 0.4f * (bottom - top));
  DrawLogo(ImGui::GetBackgroundDrawList(), {across / 2.0f, middle}, width);
}

float Eased(float share) {
  const float clamped = std::clamp(share, 0.0f, 1.0f);
  return clamped * clamped * (3.0f - 2.0f * clamped);
}

// Its own from frame to frame, by the last item's id.
float Grown(ImGuiID id, float to) {
  float* grown = ImGui::GetStateStorage()->GetFloatRef(id, to);
  *grown += (to - *grown) * (1.0f - std::exp(-9.0f * ImGui::GetIO().DeltaTime));
  return *grown;
}

// Smaller where it would be wider than its room. Returns its width.
float DrawCentred(ImDrawList* draw, ImFont* font, float size, ImVec2 top,
                  float room, ImU32 light, ImU32 dark, const char* text) {
  ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
  if (extent.x > room) {
    size *= room / extent.x;
    extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
  }
  DrawGradientText(draw, font, size, {top.x - extent.x / 2.0f, top.y}, light,
                   dark, text);
  return extent.x;
}

// Soft and dark, for what's written over the lava on the slopes.
void DrawPatch(ImDrawList* draw, ImVec2 middle, ImVec2 reach, float alpha) {
  constexpr int kAround = 40;
  // From the middle out, as shares of the reach and of the darkness.
  constexpr std::array<ImVec2, 4> kRings = {
      {{0.0f, 1.0f}, {0.35f, 0.8f}, {0.7f, 0.25f}, {1.0f, 0.0f}}};
  constexpr float kDarkest = 0.32f;
  const ImVec2 white = ImGui::GetFontTexUvWhitePixel();
  const auto at = [&](int ring, int k) {
    const float turn =
        2.0f * std::numbers::pi_v<float> * static_cast<float>(k) / kAround;
    return ImVec2{middle.x + reach.x * kRings[ring].x * std::cos(turn),
                  middle.y + reach.y * kRings[ring].x * std::sin(turn)};
  };
  const auto dark = [&](int ring) {
    return Faded(IM_COL32(8, 5, 10, 255), kDarkest * alpha * kRings[ring].y);
  };
  constexpr int kLast = static_cast<int>(kRings.size()) - 1;
  draw->PrimReserve(6 * kAround * kLast, 4 * kAround * kLast);
  for (int ring = 0; ring < kLast; ++ring) {
    for (int k = 0; k < kAround; ++k) {
      const auto first = static_cast<ImDrawIdx>(draw->_VtxCurrentIdx);
      for (const int corner : {0, 1, 2, 0, 2, 3}) {
        draw->PrimWriteIdx(static_cast<ImDrawIdx>(first + corner));
      }
      draw->PrimWriteVtx(at(ring, k), white, dark(ring));
      draw->PrimWriteVtx(at(ring + 1, k), white, dark(ring + 1));
      draw->PrimWriteVtx(at(ring + 1, k + 1), white, dark(ring + 1));
      draw->PrimWriteVtx(at(ring, k + 1), white, dark(ring));
    }
  }
}

// Dark from the bottom up, for what's written over the lava there.
void DrawShade(float from, float alpha) {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const ImU32 dark = Faded(IM_COL32(8, 5, 10, 255), alpha);
  const ImU32 clear = Faded(dark, 0.0f);
  ImGui::GetBackgroundDrawList()->AddRectFilledMultiColor(
      {0.0f, screen.y * from}, screen, clear, clear, dark, dark);
}

void DrawHeading(const char* text, float alpha) {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const bool tight = screen.y < Ui(kShortScreen);
  const float size = Ui(tight ? 22.0f : 34.0f);
  const float top = ScreenSafeArea().top + Ui(tight ? 8.0f : 32.0f);
  // Between the back button and its like on the other side.
  const float room = screen.x - Ui(tight ? 280.0f : 360.0f);
  const float wide = std::min(
      GetFonts().title->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x, room);
  ImDrawList* draw = ImGui::GetBackgroundDrawList();
  DrawPatch(draw, {screen.x / 2.0f, top + 0.6f * size},
            {0.5f * wide + Ui(90.0f), 1.5f * size}, alpha);
  DrawCentred(draw, GetFonts().title, size, {screen.x / 2.0f, top}, room,
              Faded(colors::kGoldLight, alpha), Faded(colors::kGold, alpha),
              text);
}

// Points left for a way below zero, or right.
bool Arrow(const char* id, float width, float way) {
  const bool clicked = GameButton(id, width);
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();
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

// 0xRRGGBBAA.
google::protobuf::RepeatedField<uint32_t> Shirts() {
  google::protobuf::RepeatedField<uint32_t> colors;
  for (int shirt = 0; shirt < kShirtColors; ++shirt) {
    colors.Add(static_cast<uint32_t>(
        ColorToInt(ShirtColor(static_cast<uint32_t>(shirt)))));
  }
  return colors;
}

// The palette is 0xRRGGBBAA. Hidden with one color.
void Swatches(const char* label,
              const google::protobuf::RepeatedField<uint32_t>& palette,
              uint32_t* at, bool by_lightness = false) {
  if (palette.size() < 2) {
    return;
  }
  ImGui::TextDisabled("%s", Tr(label));
  *at %= static_cast<uint32_t>(palette.size());
  ImGui::PushID(label);
  const float size = Ui(32.0f);
  ImDrawList* draw = ImGui::GetWindowDrawList();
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
  if (scene_ < 1.0f) {
    DrawBackdrop(back, screen, static_cast<float>(ImGui::GetTime()),
                 1.0f - scene_);
  }
  if (shown_step_ != step_ || shown_since_ == 0.0) {
    shown_step_ = step_;
    shown_since_ = ImGui::GetTime();
    pointed_world_ = -1;
  }

  const SafeArea safe = ScreenSafeArea();
  const std::string version = absl::StrCat("nanoMMO ", kVersion);
  ImFont* font = GetFonts().text;
  const float size = Ui(14.0f);
  const ImVec2 extent =
      font->CalcTextSizeA(size, FLT_MAX, 0.0f, version.c_str());
  back->AddText(font, size,
                {screen.x - safe.right - extent.x - Ui(kCornerMargin),
                 screen.y - safe.bottom - extent.y - Ui(kCornerMargin)},
                Faded(colors::kMuted, 0.8f), version.c_str());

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
  // A login server before 0.96.0 sends the English alone.
  error_ = reply.ok()        ? ""
           : reply.has_why() ? Translated(reply.why())
                             : reply.error();
  if (reply.session().empty()) {
    session_.clear();
    step_ = Step::kAccount;
    return;
  }
  if (session_.empty()) {
    step_ = Step::kWorlds;
  }
  session_ = reply.session();
  const std::vector<Entry> were = Entries();
  const std::string selected = selected_world_ < static_cast<int>(were.size())
                                   ? were[selected_world_].name
                                   : "";
  if (reply.ok()) {
    worlds_ = {reply.worlds().begin(), reply.worlds().end()};
  }
  characters_ = {reply.characters().begin(), reply.characters().end()};
  const std::vector<Entry> entries = Entries();
  const auto same = std::ranges::find(entries, selected, &Entry::name);
  selected_world_ =
      same != entries.end()
          ? static_cast<int>(same - entries.begin())
          : std::clamp(selected_world_, 0,
                       std::max(static_cast<int>(entries.size()) - 1, 0));
  const std::vector<const protocol::CharacterListing*> here = Here();
  const auto named = std::ranges::find_if(
      here, [&](const auto* c) { return c->name() == new_name_.data(); });
  if (reply.ok() && named != here.end() && new_name_[0] != '\0') {
    picked_ = (*named)->id();
    turn_ = 0.0f;
    new_name_.fill('\0');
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
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const SafeArea safe = ScreenSafeArea();
  ImGui::SetNextWindowPos(
      {screen.x / 2.0f, safe.top + (screen.y - safe.top - safe.bottom) * 0.61f},
      ImGuiCond_Always, {0.5f, 0.5f});
  ImGui::SetNextWindowSize({std::min(Ui(400.0f), screen.x), 0.0f});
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
  const float half =
      (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) /
      2.0f;
  const bool log_in = GameButton("Log in", half, true) || enter;
  ImGui::SameLine();
  const bool create = GameButton("Register", half);
  ImGui::Spacing();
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
  FadeWindow(Appeared());
  ImGui::End();

  if (!log_in && !create) {
    return std::nullopt;
  }
  protocol::LoginRequest request;
  request.set_username(username_.data());
  request.set_password(password_.data());
  request.set_new_account(create);
  request.set_version(kVersion);
  // The session stands in for the password from here.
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
    // Remade certificates and someone in between look the same here.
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
  const float half =
      (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) /
      2.0f;
  const bool cancel = GameButton("Cancel", half);
  ImGui::SameLine();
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

float LoginScreen::Appeared() const {
  constexpr double kAppear = 0.5;
  return Eased(static_cast<float>((ImGui::GetTime() - shown_since_) / kAppear));
}

std::vector<LoginScreen::Entry> LoginScreen::Entries() const {
  std::vector<Entry> entries;
  for (const protocol::WorldListing& world : worlds_) {
    entries.push_back({.name = world.name(),
                       .players = static_cast<int>(world.players()),
                       .listed = true,
                       .matches = world.content() == content_});
  }
  for (const protocol::CharacterListing& character : characters_) {
    if (std::ranges::find(entries, character.world(), &Entry::name) ==
        entries.end()) {
      entries.push_back({.name = character.world()});
    }
  }
  return entries;
}

LoginSpot LoginScreen::SpotOf(const std::vector<LoginSpot>& spots, int i,
                              int count) const {
  if (i < static_cast<int>(spots.size()) && scene_ > 0.0f) {
    return spots[i];
  }
  // Until there's a scene to say where, side by side.
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float apart =
      std::min(Ui(300.0f), screen.x / static_cast<float>(std::max(count, 1)));
  const float x =
      screen.x / 2.0f +
      (static_cast<float>(i) - 0.5f * static_cast<float>(count - 1)) * apart;
  return {.top = {x, screen.y * 0.4f},
          .foot = {x, screen.y * 0.7f},
          .half = 0.42f * apart,
          .shown = 1.0f};
}

int LoginScreen::SideArrows(const std::vector<LoginSpot>& spots, int at,
                            int count) const {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const SafeArea safe = ScreenSafeArea();
  int way = 0;
  for (const int side : {-1, 1}) {
    const int next = at + side;
    if (next < 0 || next >= count) {
      continue;
    }
    const float x = SpotOf(spots, next, count).top.x;
    if (x >= 0.0f && x <= screen.x) {
      continue;
    }
    const bool left = side < 0;
    ImGui::SetNextWindowPos(
        {left ? safe.left : screen.x - safe.right, screen.y * 0.5f},
        ImGuiCond_Always, {left ? 0.0f : 1.0f, 0.5f});
    ImGui::Begin(left ? "##before" : "##after", nullptr,
                 kBare | ImGuiWindowFlags_AlwaysAutoResize);
    if (Arrow("##way", Ui(40.0f), static_cast<float>(side))) {
      way = side;
    }
    FadeWindow(Appeared());
    ImGui::End();
  }
  return way;
}

std::optional<int> LoginScreen::BuildGates(const std::vector<Entry>& entries) {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const int count = static_cast<int>(entries.size());
  std::optional<int> picked;
  pointed_world_ = -1;
  ImGui::SetNextWindowPos({0.0f, 0.0f});
  ImGui::SetNextWindowSize(screen);
  ImGui::Begin("##gates", nullptr, kBehind);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  for (int i = 0; i < count; ++i) {
    const Entry& world = entries[i];
    const LoginSpot spot = SpotOf(spots_.worlds, i, count);
    const float left = std::max(spot.top.x - spot.half, 0.0f);
    const float right = std::min(spot.top.x + spot.half, screen.x);
    if (right - left < Ui(8.0f) || spot.shown <= 0.0f) {
      continue;
    }
    // With the name over it, which takes a click as well.
    const float top = spot.top.y - Ui(100.0f);
    ImGui::PushID(i);
    ImGui::SetCursorScreenPos({left, std::max(top, 0.0f)});
    if (ImGui::InvisibleButton(
            (world.name + "##world").c_str(),
            {right - left,
             std::max(spot.foot.y - std::max(top, 0.0f), Ui(40.0f))})) {
      selected_world_ = i;
    }
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) {
      pointed_world_ = i;
      ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
      if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        picked = i;
      }
    }
    const bool lit = i == selected_world_;
    const float grown =
        Grown(ImGui::GetItemID(), lit ? 1.0f : (hovered ? 0.35f : 0.0f));
    ImGui::PopID();

    const bool open = world.listed && world.matches;
    std::vector<std::string> lines;
    if (!world.listed) {
      lines.emplace_back(Tr("Offline"));
    } else {
      // Translators: How many are playing in the world.
      lines.push_back(absl::Substitute(
          TrN("$0 playing", "$0 playing", world.players), world.players));
      if (!world.matches) {
        lines.back() += absl::StrCat(", ", Tr("other content"));
      }
    }
    if (const int yours = CountIn(world.name); yours > 0) {
      lines.push_back(absl::Substitute(Tr("$0 of your characters"), yours));
    }
    float alpha =
        spot.shown * (0.72f + 0.28f * grown) * (open || lit ? 1.0f : 0.75f);
    const float name = Ui(27.0f + 13.0f * grown);
    const float line = Ui(17.0f);
    const float room = std::max(2.4f * spot.half, Ui(120.0f));
    float y = spot.top.y - Ui(12.0f) -
              1.25f * line * static_cast<float>(lines.size());
    const float half_name =
        0.5f *
        std::min(
            GetFonts()
                .title->CalcTextSizeA(name, FLT_MAX, 0.0f, world.name.c_str())
                .x,
            room);
    // Whole on the screen, for a gate that's half off it.
    const float x =
        lit ? std::clamp(spot.top.x, std::min(half_name + Ui(10.0f), screen.x),
                         std::max(screen.x - half_name - Ui(10.0f), 0.0f))
            : spot.top.x;
    // Out over the edge, half a name says less than none.
    const float over = std::max(x + half_name - screen.x, half_name - x) /
                       std::max(half_name, 1.0f);
    alpha *= 1.0f - Eased(1.5f * over);
    const float deep = spot.top.y - y + 1.1f * name;
    DrawPatch(draw, {x, spot.top.y - 0.5f * deep},
              {half_name + Ui(56.0f), 0.72f * deep}, alpha);
    DrawCentred(
        draw, GetFonts().title, name, {x, y - 1.2f * name}, room,
        Faded(grown > 0.5f ? colors::kGoldLight : colors::kPaper, alpha),
        Faded(grown > 0.5f ? colors::kGold : colors::kMuted, alpha),
        world.name.c_str());
    for (const std::string& each : lines) {
      DrawCentred(draw, GetFonts().text, line, {x, y}, room,
                  Faded(colors::kPaper, 0.9f * alpha),
                  Faded(colors::kPaper, 0.9f * alpha), each.c_str());
      y += 1.25f * line;
    }
  }
  ImGui::End();
  return picked;
}

std::optional<protocol::LoginRequest> LoginScreen::BuildWorlds() {
  const float appeared = Appeared();
  const std::vector<Entry> entries = Entries();
  const int count = static_cast<int>(entries.size());
  DrawShade(count == 0 ? 0.5f : 0.7f, (count == 0 ? 0.95f : 0.8f) * appeared);
  DrawHeading(Tr("Choose a world"), appeared);
  selected_world_ = std::clamp(selected_world_, 0, std::max(count - 1, 0));
  if ((ImGui::IsKeyPressed(ImGuiKey_RightArrow) ||
       ImGui::IsKeyPressed(ImGuiKey_DownArrow)) &&
      selected_world_ + 1 < count) {
    ++selected_world_;
  }
  if ((ImGui::IsKeyPressed(ImGuiKey_LeftArrow) ||
       ImGui::IsKeyPressed(ImGuiKey_UpArrow)) &&
      selected_world_ > 0) {
    --selected_world_;
  }
  const std::optional<int> twice = BuildGates(entries);
  selected_world_ += SideArrows(spots_.worlds, selected_world_, count);
  bool pick = twice.has_value() || ImGui::IsKeyPressed(ImGuiKey_Enter);

  PlaceAtBottom(460.0f);
  // The arrow keys and Enter pick a world, which ImGui's navigation would take.
  ImGui::Begin("##worlds", nullptr, kBare);
  const double now = ImGui::GetTime();
  const bool refresh = ImGui::IsWindowAppearing() ||
                       ImGui::IsKeyPressed(ImGuiKey_F5) ||
                       (!connecting_ && now - listed_at_ >= kRelist);
  if (refresh) {
    listed_at_ = now;
  }
  if (count == 0) {
    // Consul lists a nanommo_server once it's started.
    for (const char* line : {Tr("No worlds are up."),
                             Tr("Start nanommo_server, and it shows here.")}) {
      const float width = ImGui::GetContentRegionAvail().x;
      const ImVec2 at = ImGui::GetCursorScreenPos();
      DrawCentred(ImGui::GetWindowDrawList(), GetFonts().text, Ui(18.0f),
                  {at.x + width / 2.0f, at.y}, width, colors::kPaper,
                  colors::kPaper, line);
      ImGui::Dummy({width, Ui(24.0f)});
    }
    ImGui::Spacing();
  }
  ShowStatus(error_, connecting_ && listed_at_ != now);
  const float half =
      (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) /
      2.0f;
  const bool log_out = GameButton("Log out", half);
  ImGui::SameLine();
  pick = GameButton("Continue", half, true, count > 0) || pick;
  FadeWindow(appeared);
  ImGui::End();

  if (log_out) {
    session_.clear();
    characters_.clear();
    worlds_.clear();
    error_.clear();
    step_ = Step::kAccount;
    return std::nullopt;
  }
  if (pick && count > 0) {
    const Entry& picked = entries[selected_world_];
    const auto listed = std::ranges::find_if(
        worlds_, [&](const auto& w) { return w.name() == picked.name; });
    if (listed == worlds_.end()) {
      error_ = absl::Substitute(Tr("$0 is offline."), picked.name);
    } else if (!picked.matches) {
      error_ = absl::Substitute(Tr("$0 has other content than this client, so "
                                   "they can't play together."),
                                picked.name);
    } else {
      world_ = *listed;
      error_.clear();
      deleting_ = false;
      turn_ = 0.0f;
      step_ = Step::kCharacters;
      const std::vector<const protocol::CharacterListing*> here = Here();
      picked_ = here.empty() ? 0 : here.front()->id();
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

bool LoginScreen::BuildBack(const char* label) {
  const SafeArea safe = ScreenSafeArea();
  const bool tight = ImGui::GetIO().DisplaySize.y < Ui(kShortScreen);
  ImGui::SetNextWindowPos({safe.left + Ui(tight ? 6.0f : 24.0f),
                           safe.top + Ui(tight ? 0.0f : 20.0f)});
  ImGui::Begin("##back", nullptr, kBare | ImGuiWindowFlags_AlwaysAutoResize);
  const bool back = GameButton(label);
  FadeWindow(Appeared());
  ImGui::End();
  return back;
}

bool LoginScreen::BuildCamp(
    const std::vector<const protocol::CharacterListing*>& here) {
  const int count = static_cast<int>(here.size());
  bool twice = false;
  ImGui::SetNextWindowPos({0.0f, 0.0f});
  ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
  ImGui::Begin("##camp", nullptr, kBehind);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  for (int i = 0; i < count; ++i) {
    const protocol::CharacterListing& character = *here[i];
    const LoginSpot spot = SpotOf(spots_.characters, i, count);
    if (spot.shown <= 0.0f || spot.half <= 1.0f) {
      continue;
    }
    ImGui::PushID(static_cast<int>(character.id()));
    ImGui::SetCursorScreenPos({spot.top.x - spot.half, spot.top.y - Ui(30.0f)});
    if (ImGui::InvisibleButton(
            (character.name() + "##character").c_str(),
            {2.0f * spot.half,
             std::max(spot.foot.y - spot.top.y + Ui(30.0f), Ui(40.0f))}) &&
        picked_ != character.id()) {
      picked_ = character.id();
      deleting_ = false;
      turn_ = 0.0f;
    }
    const bool hovered = ImGui::IsItemHovered();
    const bool lit = character.id() == picked_;
    if (hovered) {
      ImGui::SetMouseCursor(lit ? ImGuiMouseCursor_ResizeEW
                                : ImGuiMouseCursor_Hand);
      twice =
          twice || (lit && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left));
    }
    if (lit && ImGui::IsItemActive()) {
      turn_ += ImGui::GetIO().MouseDelta.x * kTurnPerPixel / UiScale();
    }
    const float grown =
        Grown(ImGui::GetItemID(), lit ? 0.0f : (hovered ? 1.0f : 0.6f));
    if (ImGui::BeginPopupContextItem("##more")) {
      ImGui::PushStyleColor(ImGuiCol_Text, colors::kEmber);
      if (ImGui::Selectable(Tr("Delete"))) {
        picked_ = character.id();
        deleting_ = true;
      }
      ImGui::PopStyleColor();
      ImGui::EndPopup();
    }
    ImGui::PopID();
    // The one who's picked has theirs at the bottom.
    DrawCentred(
        draw, GetFonts().title, Ui(18.0f),
        {spot.top.x,
         std::max(spot.top.y - Ui(26.0f), ScreenSafeArea().top + Ui(6.0f))},
        std::max(2.9f * spot.half, Ui(90.0f)),
        Faded(colors::kPaper, grown * spot.shown),
        Faded(colors::kPaper, grown * spot.shown), character.name().c_str());
  }
  ImGui::End();
  return twice;
}

std::optional<protocol::LoginRequest> LoginScreen::BuildCharacters() {
  if (!world_) {
    return std::nullopt;
  }
  const float appeared = Appeared();
  const std::vector<const protocol::CharacterListing*> here = Here();
  const auto picked = std::ranges::find_if(
      here, [&](const auto* c) { return c->id() == picked_; });
  const protocol::CharacterListing* character =
      picked != here.end() ? *picked : nullptr;
  const bool typing = ImGui::GetIO().WantTextInput;
  if (!typing && character != nullptr) {
    const auto pick = [&](const protocol::CharacterListing* next) {
      picked_ = next->id();
      deleting_ = false;
      turn_ = 0.0f;
    };
    if ((ImGui::IsKeyPressed(ImGuiKey_RightArrow) ||
         ImGui::IsKeyPressed(ImGuiKey_DownArrow)) &&
        picked + 1 != here.end()) {
      pick(*(picked + 1));
    }
    if ((ImGui::IsKeyPressed(ImGuiKey_LeftArrow) ||
         ImGui::IsKeyPressed(ImGuiKey_UpArrow)) &&
        picked != here.begin()) {
      pick(*(picked - 1));
    }
  }
  DrawShade(0.62f, 0.85f * appeared);
  DrawHeading(world_->name().c_str(), appeared);
  const bool twice = BuildCamp(here);
  if (character != nullptr) {
    const int at = static_cast<int>(picked - here.begin());
    const int count = static_cast<int>(here.size());
    if (const int way = SideArrows(spots_.characters, at, count); way != 0) {
      picked_ = here[at + way]->id();
      deleting_ = false;
      turn_ = 0.0f;
    }
  }
  const bool back = BuildBack(N_("«  Worlds"));

  PlaceAtBottom(560.0f);
  ImGui::Begin("##enter", nullptr, kBare);
  const bool refresh = ImGui::IsWindowAppearing();
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const float width = ImGui::GetContentRegionAvail().x;
  const float middle = ImGui::GetCursorScreenPos().x + width / 2.0f;
  const bool tight = ImGui::GetIO().DisplaySize.y < Ui(kShortScreen);
  if (character != nullptr) {
    const float size = Ui(tight ? 28.0f : 44.0f);
    const float bin = Ui(30.0f);
    const float y = ImGui::GetCursorScreenPos().y;
    const float wide =
        DrawCentred(draw, GetFonts().title, size, {middle, y},
                    width - 2.0f * (bin + Ui(10.0f)), colors::kGoldLight,
                    colors::kGold, character->name().c_str());
    ImGui::SetCursorScreenPos(
        {middle + wide / 2.0f + Ui(8.0f), y + (1.12f * size - bin) / 2.0f});
    if (ImGui::InvisibleButton("Delete##ask", {bin, bin})) {
      deleting_ = true;
    }
    if (ImGui::IsItemHovered()) {
      ImGui::SetTooltip("%s", Tr("Delete"));
    }
    const ImVec2 corner = ImGui::GetItemRectMin();
    const float icon = Ui(18.0f);
    const ImVec2 extent =
        GetFonts().text->CalcTextSizeA(icon, FLT_MAX, 0.0f, ICON_FA_TRASH);
    draw->AddText(GetFonts().text, icon,
                  {corner.x + (bin - extent.x) / 2.0f,
                   corner.y + (bin - extent.y) / 2.0f},
                  ImGui::IsItemHovered() ? colors::kEmber : colors::kMuted,
                  ICON_FA_TRASH);
    const float under = y + 1.2f * size;
    // Translators: $0 is their level, and $1 the land they're in.
    const std::string level = absl::Substitute(
        Tr("Level $0, $1"), character->level(), LandName(character->land()));
    DrawCentred(draw, GetFonts().text, Ui(18.0f), {middle, under}, width,
                colors::kPaper, colors::kPaper, level.c_str());
    ImGui::SetCursorScreenPos(
        {middle - width / 2.0f, under + Ui(tight ? 26.0f : 36.0f)});
  } else {
    DrawCentred(draw, GetFonts().title, Ui(26.0f),
                {middle, ImGui::GetCursorScreenPos().y}, width, colors::kPaper,
                colors::kMuted, Tr("Nobody yet."));
    ImGui::Dummy({width, Ui(40.0f)});
  }
  ShowStatus(error_, connecting_);
  // The login server would turn a fifth away.
  const bool room = static_cast<int>(here.size()) < kCharactersPerWorld;
  const float gap = ImGui::GetStyle().ItemSpacing.x;
  const float half = (width - gap) / 2.0f;
  bool create = false;
  bool enter = false;
  bool delete_it = false;
  if (character == nullptr) {
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (width - half) / 2.0f);
    create = GameButton("Create adventurer", half, true);
  } else if (deleting_) {
    DrawCentred(
        draw, GetFonts().text, Ui(18.0f),
        {middle, ImGui::GetCursorScreenPos().y}, width, colors::kFlame,
        colors::kFlame,
        absl::Substitute(Tr("Delete $0 for good?"), character->name()).c_str());
    ImGui::Dummy({width, Ui(26.0f)});
    delete_it = GameButton("Delete", half, true);
    ImGui::SameLine();
    if (GameButton("Keep", half)) {
      deleting_ = false;
    }
  } else {
    if (room) {
      create = GameButton("Create adventurer", half);
      ImGui::SameLine();
    } else {
      ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (width - half) / 2.0f);
    }
    enter = GameButton("Enter the world", half, true) || twice ||
            (!typing && ImGui::IsKeyPressed(ImGuiKey_Enter));
    if (!room) {
      DrawCentred(draw, GetFonts().text, Ui(16.0f),
                  {middle, ImGui::GetCursorScreenPos().y}, width,
                  colors::kMuted, colors::kMuted,
                  absl::Substitute(Tr("$0 is the most a world has room for."),
                                   kCharactersPerWorld)
                      .c_str());
      ImGui::Dummy({width, Ui(16.0f)});
    }
  }
  FadeWindow(appeared);
  ImGui::End();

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
  const float appeared = Appeared();
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const SafeArea safe = ScreenSafeArea();
  const bool upright = screen.x < screen.y;
  const bool back = BuildBack(N_("«  Characters"));

  // Under the rest, for a drag to turn them.
  ImGui::SetNextWindowPos({0.0f, 0.0f});
  ImGui::SetNextWindowSize(screen);
  ImGui::Begin("##stage", nullptr, kBehind);
  const ImU32 dark = Faded(IM_COL32(8, 5, 10, 255), 0.88f);
  const ImU32 clear = Faded(dark, 0.0f);
  ImDrawList* draw = ImGui::GetWindowDrawList();
  if (upright) {
    draw->AddRectFilledMultiColor({0.0f, screen.y * 0.36f},
                                  {screen.x, screen.y * 0.56f}, clear, clear,
                                  dark, dark);
    draw->AddRectFilled({0.0f, screen.y * 0.56f}, screen, dark);
  } else {
    draw->AddRectFilledMultiColor({screen.x * 0.46f, 0.0f}, screen, clear, dark,
                                  dark, clear);
  }
  ImGui::SetCursorScreenPos({0.0f, 0.0f});
  ImGui::InvisibleButton("##turn", {screen.x, screen.y});
  if (ImGui::IsItemActive()) {
    turn_ += ImGui::GetIO().MouseDelta.x * kTurnPerPixel / UiScale();
  }
  if (ImGui::IsItemHovered()) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
  }
  FadeWindow(appeared);
  ImGui::End();

  const bool tight = screen.y < Ui(kShortScreen + 60.0f) || upright;
  const float width = std::min(Ui(436.0f), screen.x - Ui(16.0f));
  if (upright) {
    ImGui::SetNextWindowPos(
        {screen.x / 2.0f, screen.y - safe.bottom - Ui(6.0f)}, ImGuiCond_Always,
        {0.5f, 1.0f});
  } else {
    ImGui::SetNextWindowPos(
        {screen.x - safe.right - std::max(Ui(16.0f), 0.055f * screen.x),
         safe.top + (screen.y - safe.top - safe.bottom) * 0.49f},
        ImGuiCond_Always, {1.0f, 0.5f});
  }
  ImGui::SetNextWindowSize({width, 0.0f});
  const ImVec2 spacing = ImGui::GetStyle().ItemSpacing;
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,
                      {spacing.x, tight ? spacing.y * 0.35f : spacing.y});
  ImGui::Begin("##create", nullptr, kBare);
  const float room = ImGui::GetContentRegionAvail().x;
  if (!tight) {
    const ImVec2 at = ImGui::GetCursorScreenPos();
    DrawTitle(ImGui::GetWindowDrawList(), {at.x + room / 2.0f, at.y}, Ui(28.0f),
              Tr("Create adventurer"));
    ImGui::Dummy({room, Ui(44.0f)});
  }
  if (ImGui::IsWindowAppearing()) {
    ImGui::SetKeyboardFocusHere();
  }
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
                      {ImGui::GetStyle().FramePadding.x,
                       Ui(tight ? 6.0f : kLoginFieldPadding)});
  const bool named = WellField("##name", Tr("Their name"), new_name_,
                               ImGuiInputTextFlags_EnterReturnsTrue);
  ImGui::PopStyleVar();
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
  ShowStatus(error_, connecting_);
  const float half = (room - ImGui::GetStyle().ItemSpacing.x) / 2.0f;
  if (GameButton("Random", half)) {
    PickAnyLooks();
  }
  ImGui::SameLine();
  const bool create = GameButton("Create", half, true) || named;
  FadeWindow(appeared);
  ImGui::End();
  ImGui::PopStyleVar();

  if (back) {
    step_ = Step::kCharacters;
    error_.clear();
    turn_ = 0.0f;
    return std::nullopt;
  }
  if (!create || !world_) {
    return std::nullopt;
  }
  protocol::LoginRequest request = WithSession();
  request.set_create_character(true);
  request.set_world(world_->name());
  request.set_name(new_name_.data());
  *request.mutable_looks() = looks_;
  error_.clear();
  return request;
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

LoginView LoginScreen::View() const {
  // In players, for a gate as bright as it gets.
  constexpr float kBusy = 300.0f;
  LoginView view;
  switch (step_) {
    case Step::kAccount:
      view.place = LoginView::Place::kShore;
      break;
    case Step::kWorlds:
      view.place = LoginView::Place::kGates;
      break;
    case Step::kCharacters:
      view.place = LoginView::Place::kCamp;
      break;
    case Step::kCreate:
      view.place = LoginView::Place::kNew;
      break;
  }
  for (const Entry& entry : Entries()) {
    view.worlds.push_back(
        {.name = entry.name,
         .busy = std::min(static_cast<float>(entry.players) / kBusy, 1.0f),
         .open = entry.listed && entry.matches});
  }
  view.world = selected_world_;
  view.pointed = pointed_world_;
  for (const protocol::CharacterListing* character : Here()) {
    view.characters.push_back(FigureOf(*character, items_, figures_));
  }
  view.picked = picked_;
  if (step_ == Step::kCreate) {
    view.draft = FigureOf(Draft(), items_, figures_);
  }
  view.turn = turn_;
  return view;
}

}  // namespace nanommo
