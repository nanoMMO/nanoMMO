#include "client/ui/proclamation.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "client/ui/theme.h"

namespace nanommo {

namespace {

// In seconds after the start, when the rule starts to draw itself out and how
// long it takes, and how long the gleam takes to cross the title.
constexpr double kRuleFrom = 0.15;
constexpr double kRuleTakes = 0.8;
constexpr double kGleamTakes = Proclamation::kGleamTakes;

// In points, the sizes of the title and of the line under it.
constexpr float kTitleSize = 84.0f;
constexpr float kUnderSize = 22.0f;

// Eases from 0 to 1, fast at first and slow at the end.
float EaseOut(float t) {
  const float clamped = std::clamp(t, 0.0f, 1.0f);
  return 1.0f - (1.0f - clamped) * (1.0f - clamped) * (1.0f - clamped);
}

float Clamped(double from, double takes, double since) {
  return static_cast<float>(std::clamp((since - from) / takes, 0.0, 1.0));
}

ImU32 Mixed(ImU32 from, ImU32 to, float share) {
  const auto channel = [&](int shift) {
    const float a = static_cast<float>((from >> shift) & 0xFFu);
    const float b = static_cast<float>((to >> shift) & 0xFFu);
    return static_cast<ImU32>(std::lround(a + (b - a) * share)) << shift;
  };
  return channel(IM_COL32_R_SHIFT) | channel(IM_COL32_G_SHIFT) |
         channel(IM_COL32_B_SHIFT) | (from & IM_COL32_A_MASK);
}

// The colours of a tone: the top and bottom of its letters, the glow round
// them, and its rule.
struct Colors {
  ImU32 top;
  ImU32 bottom;
  ImU32 glow;
  ImU32 rule;
};

// How many letters a line has, counting a letter of several bytes once.
int CountLetters(const std::string& text) {
  return static_cast<int>(std::ranges::count_if(text, [](char byte) {
    return (static_cast<unsigned char>(byte) & 0xC0u) != 0x80u;
  }));
}

Colors ColorsOf(Proclamation::Tone tone) {
  switch (tone) {
    case Proclamation::Tone::kLevel:
      return {IM_COL32(255, 248, 214, 255), IM_COL32(236, 160, 34, 255),
              IM_COL32(255, 196, 70, 255), colors::kGold};
    case Proclamation::Tone::kDeath:
      return {IM_COL32(255, 120, 100, 255), colors::kCrimson, colors::kWine,
              IM_COL32(196, 60, 56, 255)};
    case Proclamation::Tone::kPlace:
      break;
  }
  return {colors::kGoldLight, colors::kGoldDark, IM_COL32(226, 120, 36, 255),
          colors::kGold};
}

// The letters of a line, each as its text and where it starts across.
std::vector<std::pair<std::string, float>> LettersOf(ImFont* font, float size,
                                                     const std::string& text,
                                                     float spacing) {
  std::vector<std::pair<std::string, float>> letters;
  const char* at = text.c_str();
  const char* end = at + text.size();
  float x = 0.0f;
  while (at < end) {
    unsigned int codepoint = 0;
    const int length = ImTextCharFromUtf8(&codepoint, at, end);
    if (length <= 0) {
      break;
    }
    std::string letter(at, static_cast<std::size_t>(length));
    const float width =
        font->CalcTextSizeA(size, FLT_MAX, 0.0f, letter.c_str()).x;
    letters.emplace_back(std::move(letter), x);
    x += width + spacing;
    at += length;
  }
  return letters;
}

// A curl at the end of the rule, turning up and back in towards the middle,
// `way` 1 at the right end and -1 at the left.
void DrawCurl(ImDrawList* draw, ImVec2 end, float way, float size, ImU32 color,
              float thickness) {
  const float r = size * 0.11f;
  draw->AddBezierCubic(end, {end.x + way * r * 1.2f, end.y},
                       {end.x + way * r * 1.3f, end.y - r * 1.4f},
                       {end.x + way * r * 0.4f, end.y - r * 1.3f}, color,
                       thickness);
  draw->AddBezierCubic({end.x + way * r * 0.4f, end.y - r * 1.3f},
                       {end.x - way * r * 0.2f, end.y - r * 1.25f},
                       {end.x - way * r * 0.1f, end.y - r * 0.6f},
                       {end.x + way * r * 0.35f, end.y - r * 0.7f}, color,
                       thickness);
  draw->AddCircleFilled({end.x - way * r * 0.9f, end.y}, thickness * 1.3f,
                        color);
}

}  // namespace

void Proclamation::Proclaim(std::string title, std::string under, Tone tone,
                            double now) {
  title_ = std::move(title);
  under_ = std::move(under);
  tone_ = tone;
  started_ = now;
  held_ = false;
  let_go_ = -1e9;
}

void Proclamation::Hold(bool held, double now) {
  if (held_ && !held) {
    let_go_ = now;
  }
  held_ = held;
}

float Proclamation::LetterIn(double since, int letter) {
  return Clamped(kStagger * letter, kRise, since);
}

float Proclamation::Left(double since, int letters) {
  const double gone = kStagger * letters + kRise + kHold;
  return 1.0f - Clamped(gone, kFade, since);
}

bool Proclamation::Showing(double now) const {
  if (title_.empty() || now < started_) {
    return false;
  }
  if (held_) {
    return true;
  }
  if (let_go_ > started_) {
    return now - let_go_ < kFade;
  }
  return Left(now - started_, CountLetters(title_)) > 0.0f;
}

void Proclamation::Draw(double now, float height_share) const {
  if (!Showing(now)) {
    return;
  }
  const double since = now - started_;
  float left = 1.0f;
  if (let_go_ > started_ && !held_) {
    left = 1.0f - Clamped(let_go_, kFade, now);
  } else if (!held_) {
    left = Left(since, CountLetters(title_));
  }
  DrawAt(title_, under_, tone_, since, left, height_share, 0.0);
}

void Proclamation::DrawAt(const std::string& title, const std::string& under,
                          Tone tone, double since, float left,
                          float height_share, double gleam_every) {
  if (title.empty() || since < 0.0 || left <= 0.0f) {
    return;
  }
  const Fonts& fonts = GetFonts();
  ImFont* font = fonts.proclamation;
  const std::vector<std::pair<std::string, float>> letters =
      LettersOf(font, Ui(kTitleSize), title, Ui(2.0f));
  const int count = static_cast<int>(letters.size());
  const Colors colors = ColorsOf(tone);
  const float size = Ui(kTitleSize);
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, title.c_str());
  const float width =
      letters.empty() ? 0.0f
                      : letters.back().second +
                            font->CalcTextSizeA(size, FLT_MAX, 0.0f,
                                                letters.back().first.c_str())
                                .x;
  // Drifting up as it fades.
  const float middle = screen.y * height_share - (1.0f - left) * Ui(22.0f);
  const float top = middle - extent.y / 2.0f;
  const float x0 = (screen.x - width) / 2.0f;
  ImDrawList* draw = ImGui::GetForegroundDrawList();

  // A dark band across the screen behind it, darkest along the middle.
  const float band = EaseOut(Clamped(0.0, 0.4, since)) * left;
  const float reach = size * 1.15f;
  const ImU32 dark = Faded(IM_COL32(8, 3, 5, 255), 0.5f * band);
  const ImU32 clear = Faded(IM_COL32(8, 3, 5, 255), 0.0f);
  draw->AddRectFilledMultiColor({0.0f, middle - reach}, {screen.x, middle},
                                clear, clear, dark, dark);
  draw->AddRectFilledMultiColor({0.0f, middle}, {screen.x, middle + reach},
                                dark, dark, clear, clear);

  // The letters, each rising into place as it comes in, in a soft glow.
  const int first = draw->VtxBuffer.Size;
  for (int k = 0; k < count; ++k) {
    const float in = EaseOut(LetterIn(since, k));
    if (in <= 0.0f) {
      continue;
    }
    const auto& [letter, offset] = letters[static_cast<std::size_t>(k)];
    const ImVec2 at{x0 + offset, top + (1.0f - in) * size * 0.35f};
    const float shown = in * left;
    const float glow = size * 0.035f;
    for (const ImVec2 nudge : {ImVec2{-glow, 0.0f}, ImVec2{glow, 0.0f},
                               ImVec2{0.0f, -glow}, ImVec2{0.0f, glow}}) {
      draw->AddText(font, size, {at.x + nudge.x, at.y + nudge.y},
                    Faded(colors.glow, 0.22f * shown), letter.c_str());
    }
    DrawGradientText(draw, font, size, at, Faded(colors.top, shown),
                     Faded(colors.bottom, shown), letter.c_str());
  }
  // A gleam across the letters once they're all in, which whitens them in a
  // band that moves left to right, and comes round again when it repeats.
  double gleaming = since - (kStagger * count + kRise * 0.6);
  if (gleam_every > 0.0 && gleaming > 0.0) {
    gleaming = std::fmod(gleaming, gleam_every);
  }
  const float gleam = Clamped(0.0, kGleamTakes, gleaming);
  if (gleam > 0.0f && gleam < 1.0f) {
    const float wide = size * 0.9f;
    const float across = x0 - wide + (width + 2.0f * wide) * gleam;
    for (int v = first; v < draw->VtxBuffer.Size; ++v) {
      ImDrawVert& vertex = draw->VtxBuffer[v];
      const float near = std::max(
          0.0f,
          1.0f - std::abs(vertex.pos.x + (vertex.pos.y - top) * 0.3f - across) /
                     wide);
      vertex.col = Mixed(vertex.col, IM_COL32_WHITE, 0.75f * near * near);
    }
  }

  // The rule under the title, drawing itself out from a diamond in the
  // middle, with a curl at each end.
  const float drawn = EaseOut(Clamped(kRuleFrom, kRuleTakes, since)) * left;
  const float rule_y = top + extent.y + Ui(6.0f);
  const float half = (width / 2.0f + size * 0.5f) * drawn;
  const float centre = screen.x / 2.0f;
  const ImU32 rule = Faded(colors.rule, 0.9f * left);
  const float thin = std::max(1.0f, Ui(1.6f));
  if (drawn > 0.0f) {
    draw->AddLine({centre - half, rule_y}, {centre + half, rule_y}, rule, thin);
    draw->AddLine({centre - half * 0.6f, rule_y + Ui(4.0f)},
                  {centre + half * 0.6f, rule_y + Ui(4.0f)},
                  Faded(colors.rule, 0.45f * left), std::max(1.0f, Ui(1.0f)));
    const float d = Ui(7.0f) * std::min(1.0f, drawn * 3.0f);
    draw->AddQuadFilled({centre, rule_y - d}, {centre + d, rule_y},
                        {centre, rule_y + d}, {centre - d, rule_y},
                        Faded(colors.top, left));
    draw->AddQuad({centre, rule_y - d}, {centre + d, rule_y},
                  {centre, rule_y + d}, {centre - d, rule_y}, rule, thin);
    if (drawn > 0.6f) {
      const ImU32 curl =
          Faded(colors.rule, 0.9f * left * (drawn - 0.6f) / 0.4f);
      DrawCurl(draw, {centre + half, rule_y}, 1.0f, size, curl, thin);
      DrawCurl(draw, {centre - half, rule_y}, -1.0f, size, curl, thin);
    }
  }

  // The line under the rule, in spaced capitals, last.
  if (!under.empty()) {
    const float under_in =
        EaseOut(Clamped(kStagger * count + kRise * 0.5, 0.6, since)) * left;
    const float under_size = Ui(kUnderSize);
    const std::vector<std::pair<std::string, float>> spaced =
        LettersOf(fonts.title, under_size, under, Ui(3.0f));
    const float under_width =
        spaced.back().second + fonts.title
                                   ->CalcTextSizeA(under_size, FLT_MAX, 0.0f,
                                                   spaced.back().first.c_str())
                                   .x;
    const float under_x = (screen.x - under_width) / 2.0f;
    const float under_y = rule_y + Ui(14.0f) + (1.0f - under_in) * Ui(8.0f);
    for (const auto& [letter, offset] : spaced) {
      draw->AddText(fonts.title, under_size,
                    {under_x + offset + 1.0f, under_y + 1.0f},
                    Faded(IM_COL32_BLACK, 0.8f * under_in), letter.c_str());
      draw->AddText(fonts.title, under_size, {under_x + offset, under_y},
                    Faded(colors::kPaper, under_in), letter.c_str());
    }
  }
}

}  // namespace nanommo
