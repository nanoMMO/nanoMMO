#include "client/ui/proclamation.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr float kTitleSize = 200.0f;

float EaseOut(float t) {
  const float clamped = std::clamp(t, 0.0f, 1.0f);
  return 1.0f - (1.0f - clamped) * (1.0f - clamped) * (1.0f - clamped);
}

float Clamped(double from, double takes, double since) {
  return static_cast<float>(std::clamp((since - from) / takes, 0.0, 1.0));
}

constexpr ImU32 kTop = IM_COL32(255, 120, 100, 255);

int CountLetters(const std::string& text) {
  return static_cast<int>(std::ranges::count_if(text, [](char byte) {
    return (static_cast<unsigned char>(byte) & 0xC0u) != 0x80u;
  }));
}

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

}  // namespace

void Proclamation::Proclaim(std::string title, double now) {
  title_ = std::move(title);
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
  DrawAt(since, left, height_share);
}

void Proclamation::DrawAt(double since, float left, float height_share) const {
  if (since < 0.0 || left <= 0.0f) {
    return;
  }
  ImFont* font = GetFonts().title;
  const std::vector<std::pair<std::string, float>> letters =
      LettersOf(font, Ui(kTitleSize), title_, Ui(2.0f));
  const int count = static_cast<int>(letters.size());
  const float size = Ui(kTitleSize);
  const ImVec2 screen = ImGui::GetIO().DisplaySize;
  const ImVec2 extent =
      font->CalcTextSizeA(size, FLT_MAX, 0.0f, title_.c_str());
  const float width =
      letters.empty() ? 0.0f
                      : letters.back().second +
                            font->CalcTextSizeA(size, FLT_MAX, 0.0f,
                                                letters.back().first.c_str())
                                .x;
  const float middle = screen.y * height_share - (1.0f - left) * Ui(22.0f);
  const float top = middle - extent.y / 2.0f;
  const float x0 = (screen.x - width) / 2.0f;
  ImDrawList* draw = ImGui::GetForegroundDrawList();

  const float band = EaseOut(Clamped(0.0, 0.4, since)) * left;
  const float reach = size * 1.15f;
  const ImU32 dark = Faded(IM_COL32(8, 3, 5, 255), 0.5f * band);
  const ImU32 clear = Faded(IM_COL32(8, 3, 5, 255), 0.0f);
  draw->AddRectFilledMultiColor({0.0f, middle - reach}, {screen.x, middle},
                                clear, clear, dark, dark);
  draw->AddRectFilledMultiColor({0.0f, middle}, {screen.x, middle + reach},
                                dark, dark, clear, clear);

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
                    Faded(colors::kWine, 0.22f * shown), letter.c_str());
    }
    DrawGradientText(draw, font, size, at, Faded(kTop, shown),
                     Faded(colors::kCrimson, shown), letter.c_str());
  }
  const float gleam =
      Clamped(kStagger * count + kRise * 0.6, kGleamTakes, since);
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
}

}  // namespace nanommo
