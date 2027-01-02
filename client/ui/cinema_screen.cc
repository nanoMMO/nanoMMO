#include "client/ui/cinema_screen.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "client/i18n/translations.h"
#include "client/platform/gamepad.h"
#include "client/ui/looks/carve.h"
#include "client/ui/looks/dark.h"
#include "client/ui/looks/fight.h"
#include "client/ui/looks/hand.h"
#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr float kTextPoints = 38.0f;
constexpr float kSpeakerPoints = 40.0f;
constexpr float kTitlePoints = 94.0f;
constexpr float kHintPoints = 16.0f;

// Between the rows, as a share of the size.
constexpr float kLeading = 1.32f;

// Widest row, in points and as a share of the screen.
constexpr float kWidest = 1080.0f;
constexpr float kWidestShare = 0.86f;

// Height of the shade behind the words, as a share of the screen.
constexpr float kShade = 0.38f;
constexpr float kShadeDark = 0.82f;

ImU32 Black(float alpha) {
  return IM_COL32(0, 0, 0,
                  static_cast<int>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f));
}

// The rows are those of the whole text, which keeps a word that is being typed
// from jumping to the next one.
std::vector<std::string_view> Rows(ImFont* font, float size,
                                   std::string_view text, float widest) {
  std::vector<std::string_view> rows;
  const char* at = text.data();
  const char* end = text.data() + text.size();
  while (at < end) {
    const char* stop = font->CalcWordWrapPosition(size, at, end, widest);
    stop = stop == at ? end : stop;
    rows.emplace_back(at, stop);
    at = stop;
    while (at < end && *at == ' ') {
      ++at;
    }
  }
  return rows;
}

void WriteOver(ImDrawList* draw, ImFont* font, float size, ImVec2 at,
               ImU32 color, float shown, std::string_view text) {
  const std::string words(text);
  const float drop = std::max(1.0f, Ui(1.5f));
  looks::Write(draw, font, size, {at.x + drop, at.y + drop},
               Faded(looks::kInk, 0.9f * shown), words);
  looks::Write(draw, font, size, at, Faded(color, shown), words);
}

// Darkens the picture toward `to`, for the words that stand there.
void Shade(ImDrawList* draw, float from, float to, float wide, float shown) {
  constexpr int kSteps = 6;
  for (int k = 0; k < kSteps; ++k) {
    const auto dark = [&](int step) {
      const float share = static_cast<float>(step) / kSteps;
      return Black(kShadeDark * shown * share * share * (3.0f - 2.0f * share));
    };
    const float top = from + (to - from) * static_cast<float>(k) / kSteps;
    const float under = from + (to - from) * static_cast<float>(k + 1) / kSteps;
    draw->AddRectFilledMultiColor({0.0f, top}, {wide, under}, dark(k), dark(k),
                                  dark(k + 1), dark(k + 1));
  }
}

void DrawTitleLine(ImDrawList* draw, const cinema::Line& line, int typed,
                   float shown, ImVec2 screen, float floor) {
  ImFont* font = GetFonts().title;
  float size = Ui(kTitlePoints);
  const float wide = looks::Extent(font, size, line.text()).x;
  size *= std::min(1.0f, kWidestShare * screen.x / std::max(wide, 1.0f));
  const float left = std::max(Ui(64.0f), 0.05f * screen.x);
  WriteOver(draw, font, size, {left, floor - 1.5f * size}, looks::kChalk, shown,
            Letters(line.text(), typed));
}

void DrawLine(ImDrawList* draw, const cinema::Line& line, int typed,
              float shown, ImVec2 screen, float floor) {
  ImFont* font = GetFonts().speech;
  const float size = Ui(kTextPoints);
  const float widest = std::min(Ui(kWidest), kWidestShare * screen.x);
  const std::vector<std::string_view> rows =
      Rows(font, size, line.text(), widest);
  const float left = std::round((screen.x - widest) / 2.0f);
  const float leading = std::round(kLeading * size);
  float y = floor - Ui(26.0f) - leading * static_cast<float>(rows.size());
  if (!line.who().empty()) {
    WriteOver(draw, GetFonts().title, Ui(kSpeakerPoints),
              {left, y - Ui(kSpeakerPoints) - Ui(9.0f)}, looks::kOchre, shown,
              line.who());
  }
  const char* until = line.text().data() + Letters(line.text(), typed).size();
  for (const std::string_view row : rows) {
    if (row.data() >= until) {
      break;
    }
    const auto count =
        std::min(row.size(), static_cast<size_t>(until - row.data()));
    WriteOver(draw, font, size, {left, y}, looks::kChalk, shown,
              row.substr(0, count));
    y += leading;
  }
}

struct Hint {
  const char* key;
  std::string does;
  CinemaScreen::Choice choice;
};

// Ends at `right`, and returns where it starts.
float DrawHint(ImDrawList* draw, const Hint& hint, float right, float middle,
               float shown, bool touch, bool* clicked) {
  ImFont* font = GetFonts().bold;
  const float size = Ui(kHintPoints);
  const ImVec2 words = looks::Extent(font, size, hint.does);
  const ImVec2 letter = looks::Extent(font, Ui(15.0f), hint.key);
  const float cap = touch ? 0.0f : letter.x + Ui(18.0f);
  const float left = right - words.x - cap;
  const float reach = Ui(touch ? 22.0f : 8.0f);
  ImGui::SetCursorScreenPos({left - reach, middle - words.y / 2.0f - reach});
  *clicked = ImGui::InvisibleButton(
      hint.key, {right - left + 2.0f * reach, words.y + 2.0f * reach});
  const bool hovered = ImGui::IsItemHovered();
  if (hovered) {
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  }
  const float alpha = hovered ? 1.0f : shown;
  if (!touch) {
    const int first = draw->VtxBuffer.Size;
    looks::DrawKeyCap(draw, {left, middle - letter.y / 2.0f}, hint.key, 533);
    looks::FadeSince(draw, first, alpha);
  }
  looks::Write(draw, font, size, {left + cap, middle - words.y / 2.0f},
               Faded(hovered ? looks::kVermilion : looks::kAsh, alpha),
               hint.does);
  return left;
}

void DrawScreen(ImDrawList* draw, const Reel& reel) {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float bar = std::round(CinemaScreen::kBar * screen.y * reel.framed());
  const float floor = screen.y - bar;
  const cinema::Line* line = reel.line();
  const float shown = reel.line_shown();
  if (line != nullptr) {
    Shade(draw, floor - kShade * screen.y, floor, screen.x, shown);
  }
  draw->AddRectFilled({0.0f, 0.0f}, screen, Black(reel.black()));
  draw->AddRectFilled({0.0f, 0.0f}, {screen.x, bar}, Black(1.0f));
  draw->AddRectFilled({0.0f, floor}, screen, Black(1.0f));
  if (line != nullptr && line->title()) {
    DrawTitleLine(draw, *line, reel.typed(), shown, screen, floor);
  } else if (line != nullptr) {
    DrawLine(draw, *line, reel.typed(), shown, screen, floor);
  }
}

}  // namespace

std::string_view Letters(std::string_view text, int count) {
  size_t at = 0;
  while (at < text.size()) {
    // The first byte of a letter has other top bits than those that follow.
    if ((text[at] & 0xC0) != 0x80 && count-- <= 0) {
      break;
    }
    ++at;
  }
  return text.substr(0, at);
}

CinemaScreen::Choice CinemaScreen::BuildControls(float shown, bool touch) {
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const float middle =
      std::max(kBar * screen.y / 2.0f, Ui(touch ? 26.0f : 18.0f));
  // Translators: Next to the Enter key while a cinematic plays, for the next
  // line of the text.
  const bool pad = PlayersPad().in_use();
  const Hint next{pad ? "A" : "Enter", Tr("Next"), Choice::kNext};
  // Translators: Next to the Escape key while a cinematic plays, to end it.
  const Hint skip{pad ? "Start" : "Esc", Tr("Skip"), Choice::kSkip};
  constexpr float kLeast = 0.45f;
  const float alpha =
      shown *
      (touch ? 0.9f : std::clamp(1.0f - (still_ - kFaint), kLeast, 0.95f));
  ImDrawList* draw = ImGui::GetForegroundDrawList();
  Choice choice = Choice::kNothing;
  bool clicked = false;
  float right = screen.x - Ui(28.0f);
  right = DrawHint(draw, skip, right, middle, alpha, touch, &clicked);
  choice = clicked ? skip.choice : choice;
  if (!touch) {
    DrawHint(draw, next, right - Ui(26.0f), middle, alpha, touch, &clicked);
    choice = clicked ? next.choice : choice;
  }
  return choice;
}

CinemaScreen::Choice CinemaScreen::Build(const Reel& reel, float seconds,
                                         bool touch) {
  if (reel.idle()) {
    still_ = 0.0f;
    return Choice::kNothing;
  }
  DrawScreen(ImGui::GetForegroundDrawList(), reel);
  if (reel.phase() == Reel::Phase::kReturning) {
    return Choice::kNothing;
  }
  const ImGuiIO& io = ImGui::GetIO();
  const bool moved = io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f;
  still_ = moved ? 0.0f : still_ + seconds;
  ImGui::SetNextWindowPos({0.0f, 0.0f});
  ImGui::SetNextWindowSize(io.DisplaySize);
  ImGui::Begin("Cinematic", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNav |
                   ImGuiWindowFlags_NoSavedSettings);
  ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
  Choice choice = BuildControls(reel.framed(), touch);
  if (choice == Choice::kNothing &&
      ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
      !ImGui::IsAnyItemHovered()) {
    choice = Choice::kNext;
  }
  ImGui::End();
  return choice;
}

void CinemaScreen::DrawUnder(const Reel& reel) {
  if (!reel.idle()) {
    DrawScreen(ImGui::GetBackgroundDrawList(), reel);
  }
}

}  // namespace nanommo
