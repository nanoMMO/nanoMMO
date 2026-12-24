// The settings tab, Menu::BuildTab().

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <span>
#include <string>
#include <vector>

#include <imgui.h>
#include "absl/strings/str_cat.h"

#include "client/i18n/translations.h"
#include "client/platform/device.h"
#include "client/ui/game_menu.h"
#include "client/ui/help.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/hand.h"
#include "client/ui/menu.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

class Rows {
 public:
  Rows(ImVec2 at, float wide, bool small)
      : at_(at), wide_(wide), tall_(Ui(small ? 42.0f : 46.0f)) {}

  float bottom() const { return at_.y; }

  void Head(const char* text) {
    at_.y += Ui(6.0f);
    at_.y += looks::Say(ImGui::GetWindowDrawList(), GetFonts().bold, Ui(24.0f),
                        at_, looks::kChalk, Tr(text)) +
             Ui(8.0f);
  }

  void Note(const char* text) {
    at_.y += Ui(8.0f);
    at_.y += looks::Say(ImGui::GetWindowDrawList(), GetFonts().text, Ui(16.0f),
                        at_, looks::kAsh, Tr(text), wide_) +
             Ui(12.0f);
  }

  void Switch(const char* name, bool& on) {
    if (Take(name)) {
      on = !on;
    }
    const char* word = on ? Tr("switch", "On") : Tr("switch", "Off");
    looks::SayRight(ImGui::GetWindowDrawList(),
                    on ? GetFonts().bold : GetFonts().text, Ui(19.0f),
                    {right(), at_.y + tall_ / 2.0f - Ui(12.0f)},
                    on ? looks::kChalk : looks::kDust, word);
    Next();
  }

  int Choose(const char* name, std::span<const char* const> choices,
             int chosen) {
    std::vector<std::string> words;
    words.reserve(choices.size());
    for (const char* choice : choices) {
      words.emplace_back(Tr(choice));
    }
    return Choose(name, words, chosen);
  }

  int Choose(const char* name, std::span<const std::string> choices,
             int chosen) {
    const auto count = static_cast<int>(choices.size());
    if (Take(name)) {
      const bool back =
          ImGui::GetMousePos().x <
          right() -
              looks::Extent(GetFonts().bold, Ui(19.0f),
                            choices[static_cast<std::size_t>(chosen)])
                  .x -
              Ui(26.0f);
      const bool left = back && ImGui::GetMousePos().x > at_.x + wide_ * 0.5f;
      chosen = (chosen + (left ? count - 1 : 1)) % count;
    }
    ImDrawList* draw = ImGui::GetWindowDrawList();
    const std::string& word = choices[static_cast<std::size_t>(chosen)];
    const float middle = at_.y + tall_ / 2.0f;
    const ImU32 arrows = hovered_ ? looks::kVermilion : looks::kDust;
    looks::SayRight(draw, GetFonts().bold, Ui(19.0f),
                    {right() - Ui(20.0f), middle - Ui(12.0f)}, looks::kChalk,
                    word);
    const float from =
        right() - Ui(20.0f) - looks::Extent(GetFonts().bold, Ui(19.0f), word).x;
    Arrow({right() - Ui(4.0f), middle}, 1.0f, arrows);
    Arrow({from - Ui(16.0f), middle}, -1.0f, arrows);
    Next();
    return chosen;
  }

  bool Slide(const char* name, float& share, const std::string& word) {
    const float line = wide_ * 0.42f;
    const float from = right() - line - Ui(66.0f);
    const float middle = at_.y + tall_ / 2.0f;
    ImGui::SetCursorScreenPos({from - Ui(10.0f), at_.y});
    ImGui::InvisibleButton(name, {line + Ui(20.0f), tall_});
    hovered_ = ImGui::IsItemHovered() || ImGui::IsItemActive();
    if (ImGui::IsItemActive()) {
      share = std::clamp((ImGui::GetMousePos().x - from) / line, 0.0f, 1.0f);
    }
    const bool done = ImGui::IsItemDeactivated();
    if (hovered_) {
      ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    ImDrawList* draw = ImGui::GetWindowDrawList();
    Name(name);
    looks::Level(draw, {from, middle - Ui(1.5f)},
                 {from + line, middle + Ui(1.5f)}, share, looks::kChalk);
    const float x = std::round(from + share * line);
    draw->AddRectFilled({x - Ui(2.0f), middle - Ui(9.0f)},
                        {x + Ui(2.0f), middle + Ui(9.0f)},
                        hovered_ ? looks::kVermilion : looks::kChalk);
    looks::SayRight(draw, GetFonts().bold, Ui(19.0f),
                    {right(), middle - Ui(12.0f)}, looks::kChalk, word);
    Next();
    return done;
  }

  void Share(const char* name, float& share) {
    Slide(name, share,
          absl::StrCat(static_cast<int>(std::lround(share * 100.0f)), "%"));
  }

  bool Button(const char* name) {
    at_.y += Ui(14.0f);
    ImGui::SetCursorScreenPos(at_);
    const bool clicked = GameButton(name);
    at_.y += Ui(kButtonHeight);
    return clicked;
  }

 private:
  float right() const { return at_.x + wide_; }

  bool Take(const char* name) {
    ImGui::SetCursorScreenPos(at_);
    const bool clicked = ImGui::InvisibleButton(name, {wide_, tall_});
    hovered_ = ImGui::IsItemHovered();
    if (hovered_) {
      ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    }
    Name(name);
    return clicked;
  }

  void Name(const char* name) const {
    looks::Say(ImGui::GetWindowDrawList(), GetFonts().text, Ui(19.0f),
               {at_.x, at_.y + tall_ / 2.0f - Ui(12.0f)}, looks::kChalk,
               Tr(name));
  }

  static void Arrow(ImVec2 at, float way, ImU32 color) {
    const float reach = Ui(5.0f);
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->PathLineTo({at.x - way * reach * 0.5f, at.y - reach});
    draw->PathLineTo({at.x + way * reach * 0.5f, at.y});
    draw->PathLineTo({at.x - way * reach * 0.5f, at.y + reach});
    draw->PathStroke(color, 0, Ui(2.0f));
  }

  void Next() {
    looks::Hairline(ImGui::GetWindowDrawList(),
                    {at_.x, at_.y + tall_ - Ui(1.0f)},
                    {right(), at_.y + tall_ - Ui(1.0f)},
                    Faded(hovered_ ? looks::kVermilion : looks::kChalk,
                          hovered_ ? 0.8f : 0.14f));
    at_.y += tall_;
  }

  ImVec2 at_;
  float wide_;
  float tall_;
  bool hovered_ = false;
};

void BuildInterface(Rows& rows, Settings& settings, bool* reset_hotbar,
                    float& scale) {
  InterfaceSettings& ui = settings.ui;
  std::vector<std::string> languages;
  int language = 0;
  for (const Language& each : kLanguages) {
    if (ui.language == each.code) {
      language = static_cast<int>(languages.size());
    }
    languages.emplace_back(each.name);
  }
  language = rows.Choose(N_("Language"), languages, language);
  ui.language = kLanguages[static_cast<std::size_t>(language)].code;
  constexpr float kLeast = 0.75f;
  constexpr float kRange = 0.75f;
  if (!ImGui::IsAnyItemActive() || scale == 0.0f) {
    scale = ui.scale;
  }
  float share = (scale - kLeast) / kRange;
  const std::string word =
      absl::StrCat(static_cast<int>(std::lround(scale * 100.0f)), "%");
  const bool done = rows.Slide(N_("Size"), share, word);
  scale = std::round((kLeast + share * kRange) * 100.0f) / 100.0f;
  if (done) {
    ui.scale = scale;
  }
  constexpr std::array<const char*, 3> kMinimap = {N_("Off"), N_("North up"),
                                                   N_("Turns with the camera")};
  const int minimap = rows.Choose(N_("Minimap"), kMinimap,
                                  !ui.minimap        ? 0
                                  : ui.minimap_turns ? 2
                                                     : 1);
  ui.minimap = minimap != 0;
  ui.minimap_turns = minimap == 2;
  if (!TouchScreen()) {
    rows.Switch(N_("Events window"), ui.events);
  }
  rows.Switch(N_("Speech bubbles"), ui.bubbles);
  rows.Switch(N_("Times in the chat"), ui.chat_times);
  if (rows.Button(N_("Put the hotbar back in order"))) {
    ui.hotbar.clear();
    *reset_hotbar = true;
  }
}

void BuildNames(Rows& rows, NameplateSettings& plates) {
  rows.Head(N_("Names over heads"));
  rows.Note(
      N_("Someone's name shows while you point at them or they're picked. "
         "These show all the time."));
  rows.Switch(N_("Monsters"), plates.monsters);
  rows.Switch(N_("Other players"), plates.players);
  rows.Switch(N_("NPCs"), plates.npcs);
  rows.Switch(N_("You"), plates.yours);
}

void BuildGraphics(Rows& rows, GraphicsSettings& graphics) {
  constexpr std::array<const char*, 3> kQuality = {N_("Low"), N_("Medium"),
                                                   N_("High")};
  graphics.quality = static_cast<Quality>(
      rows.Choose(N_("Quality"), kQuality, static_cast<int>(graphics.quality)));
  rows.Share(N_("Screen shake"), graphics.heavy_blows);
}

void BuildKeyRows(ImVec2 at, float wide, bool small) {
  ImDrawList* draw = ImGui::GetWindowDrawList();
  const Fonts& fonts = GetFonts();
  const std::span<const KeyLine> keys = KeyLines();
  const std::size_t columns = small ? 1 : 2;
  const std::size_t each = (keys.size() + columns - 1) / columns;
  const float gap = Ui(56.0f);
  const float column = (wide - gap * static_cast<float>(columns - 1)) /
                       static_cast<float>(columns);
  float bottom = at.y;
  for (std::size_t i = 0; i < columns; ++i) {
    const float x = at.x + static_cast<float>(i) * (column + gap);
    float y = at.y;
    for (std::size_t k = i * each; k < std::min((i + 1) * each, keys.size());
         ++k) {
      const float key =
          looks::Say(draw, fonts.bold, Ui(18.0f), {x, y}, looks::kChalk,
                     Tr(keys[k].first), column * 0.44f);
      const float does =
          looks::Say(draw, fonts.text, Ui(18.0f), {x + column * 0.48f, y},
                     looks::kAsh, Tr(keys[k].second), column * 0.52f);
      y += std::max(key, does) + Ui(16.0f);
      looks::Hairline(draw, {x, y - Ui(8.0f)}, {x + column, y - Ui(8.0f)},
                      Faded(looks::kChalk, 0.14f));
    }
    bottom = std::max(bottom, y);
  }
  ImGui::SetCursorScreenPos({at.x, bottom});
  ImGui::Dummy({1.0f, 1.0f});
}

}  // namespace

Menu::Choice Menu::BuildTab(const MenuPage& page, Settings& settings,
                            bool* helps, bool* reset_hotbar) {
  constexpr std::array<const char*, 4> kPages = {N_("Interface"), N_("Sound"),
                                                 N_("Graphics"), N_("Keys")};
  Choice choice = Choice::kNothing;
  const Fonts& fonts = GetFonts();
  const float wide = page.wide() * (page.small ? 0.3f : 0.24f);
  const float nick = Ui(24.0f);
  const float row = Ui(page.small ? 34.0f : 40.0f);
  ImGui::SetCursorScreenPos({page.min.x - nick, page.min.y});
  ImGui::BeginChild("##list", {wide + nick, page.tall()}, ImGuiChildFlags_None,
                    ImGuiWindowFlags_NoScrollbar);
  ImVec2 at = ImGui::GetCursorScreenPos();
  at.x += nick;
  const auto listed = [&](const char* name, bool picked) {
    const looks::PageRow here = looks::Row(name, at, {wide, row}, picked);
    looks::Say(ImGui::GetWindowDrawList(), picked ? fonts.bold : fonts.text,
               Ui(21.0f), {at.x, at.y + row / 2.0f - Ui(13.0f)},
               picked || here.hovered ? looks::kChalk : looks::kAsh, Tr(name));
    at.y += row;
    return here.clicked;
  };
  for (std::size_t i = 0; i < kPages.size(); ++i) {
    const auto each = static_cast<Page>(i);
    if (listed(kPages[i], !*helps && page_ == each)) {
      page_ = each;
      *helps = false;
    }
  }
  at.y += Ui(page.small ? 14.0f : 26.0f);
  looks::Say(ImGui::GetWindowDrawList(), fonts.text, Ui(16.0f), at,
             looks::kDust, Tr("Help"));
  at.y += Ui(28.0f);
  for (std::size_t i = 0; i < kHelpPages.size(); ++i) {
    ImGui::PushID("help");
    const auto each = static_cast<HelpPage>(i);
    if (listed(kHelpPages[i], *helps && help_ == each)) {
      help_ = each;
      *helps = true;
    }
    ImGui::PopID();
  }
  at.y += Ui(page.small ? 14.0f : 26.0f);
  if (listed(N_("Log out"), false)) {
    choice = Choice::kLogOut;
  }
  if (!TouchScreen() && listed(N_("Quit"), false)) {
    choice = Choice::kQuit;
  }
  ImGui::SetCursorScreenPos(at);
  ImGui::Dummy({1.0f, 1.0f});
  looks::ShowMore();
  ImGui::EndChild();

  const float left = page.min.x + page.wide() * (page.small ? 0.36f : 0.32f);
  const char* title = *helps ? kHelpPages[static_cast<std::size_t>(help_)]
                             : kPages[static_cast<std::size_t>(page_)];
  float y = page.min.y;
  if (!page.small) {
    y += looks::Say(ImGui::GetWindowDrawList(), fonts.title, Ui(60.0f),
                    {left, y}, looks::kChalk, Tr(title)) +
         Ui(20.0f);
  }
  const float across = page.max.x - left;
  ImGui::PushID(title);
  ImGui::SetCursorScreenPos({left, y});
  ImGui::BeginChild("##page", {across, page.max.y - y}, ImGuiChildFlags_None,
                    ImGuiWindowFlags_NoScrollbar);
  const ImVec2 from = ImGui::GetCursorScreenPos();
  const float gap = Ui(72.0f);
  const float column =
      page.small ? across - Ui(16.0f) : (across - gap) / 2.0f - Ui(8.0f);
  if (*helps) {
    ImGui::PushFont(fonts.text, Ui(page.small ? 18.0f : 21.0f));
    for (const std::string& line : HelpLines(help_)) {
      const ImVec2 here = ImGui::GetCursorScreenPos();
      ImGui::SetCursorScreenPos(
          {here.x,
           here.y +
               looks::Say(ImGui::GetWindowDrawList(), fonts.text,
                          Ui(page.small ? 18.0f : 21.0f), here, looks::kChalk,
                          line, std::min(across, Ui(760.0f))) +
               Ui(page.small ? 10.0f : 18.0f)});
    }
    ImGui::Dummy({1.0f, 1.0f});
    ImGui::PopFont();
  } else if (page_ == Page::kKeys) {
    BuildKeyRows(from, across - Ui(16.0f), page.small);
  } else {
    Rows rows(from, column, page.small);
    float bottom = 0.0f;
    if (page_ == Page::kInterface) {
      BuildInterface(rows, settings, reset_hotbar, scale_);
      Rows names(page.small ? ImVec2{from.x, rows.bottom() + Ui(24.0f)}
                            : ImVec2{from.x + column + gap, from.y - Ui(6.0f)},
                 column, page.small);
      BuildNames(names, settings.ui.nameplates);
      bottom = names.bottom();
    } else if (page_ == Page::kSound) {
      rows.Share(N_("Volume"), settings.sound.master);
      rows.Share(N_("Music"), settings.sound.music);
      rows.Share(N_("Effects"), settings.sound.effects);
      rows.Switch(N_("Mute"), settings.sound.muted);
    } else {
      BuildGraphics(rows, settings.graphics);
    }
    ImGui::SetCursorScreenPos({from.x, std::max(bottom, rows.bottom())});
    ImGui::Dummy({1.0f, 1.0f});
  }
  looks::ShowMore();
  ImGui::EndChild();
  ImGui::PopID();
  return choice;
}

}  // namespace nanommo
