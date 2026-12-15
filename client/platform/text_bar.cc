#include "client/platform/text_bar.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>

#include "client/ui/theme.h"

namespace nanommo {

namespace {

constexpr char32_t kBackspace = U'\b';
constexpr char32_t kEnter = U'\n';
constexpr char32_t kReturn = U'\r';
constexpr char32_t kEscape = U'\x1b';

// In points, at a scale of one.
constexpr float kMargin = 12.0f;
constexpr float kHeight = 44.0f;
constexpr float kPadding = 14.0f;

// The character's bytes in UTF-8, on the end of the text.
void Append(std::string& text, char32_t character) {
  const auto byte = [](char32_t bits) { return static_cast<char>(bits); };
  if (character < 0x80) {
    text += byte(character);
  } else if (character < 0x800) {
    text += byte(0xC0 | (character >> 6));
    text += byte(0x80 | (character & 0x3F));
  } else if (character < 0x10000) {
    text += byte(0xE0 | (character >> 12));
    text += byte(0x80 | ((character >> 6) & 0x3F));
    text += byte(0x80 | (character & 0x3F));
  } else {
    text += byte(0xF0 | (character >> 18));
    text += byte(0x80 | ((character >> 12) & 0x3F));
    text += byte(0x80 | ((character >> 6) & 0x3F));
    text += byte(0x80 | (character & 0x3F));
  }
}

}  // namespace

TextBar::Keyboard TextBar::Update(TextFields& fields,
                                  std::optional<Vector2> lifted, Box box,
                                  std::u32string_view typed) {
  Keyboard keyboard = Keyboard::kStay;
  // A field that's gone, with its window, takes the bar with it.
  if (field_ && std::ranges::find(fields.shown(), *field_, &ShownField::id) ==
                    fields.shown().end()) {
    Close();
    keyboard = Keyboard::kHide;
  }
  if (lifted) {
    const auto field = std::ranges::find_if(
        fields.shown(),
        [&](const ShownField& shown) { return shown.box.Contains(*lifted); });
    if (field != fields.shown().end()) {
      // The same field again keeps what's typed, which it may not show yet.
      if (field_ != field->id) {
        Open(*field);
      }
      keyboard = Keyboard::kShow;
    } else if (open() && box.Contains(*lifted)) {
      // A tap on the bar brings back a keyboard the player put away.
      keyboard = Keyboard::kShow;
    } else if (open()) {
      Close();
      keyboard = Keyboard::kHide;
    }
  }
  for (const char32_t character : typed) {
    if (!field_) {
      break;
    }
    const ImGuiID id = *field_;
    if (character == kEnter || character == kReturn) {
      fields.Typed(id, text_);
      fields.Entered(id);
      Close();
      keyboard = Keyboard::kHide;
    } else if (character == kEscape) {
      Close();
      keyboard = Keyboard::kHide;
    } else if (character == kBackspace) {
      Erase();
      fields.Typed(id, text_);
    } else if (character >= U' ') {
      Append(text_, character);
      fields.Typed(id, text_);
    }
  }
  fields.set_editing(field_);
  return keyboard;
}

void TextBar::Open(const ShownField& field) {
  field_ = field.id;
  text_ = field.text;
  hint_ = field.hint;
  password_ = field.password;
}

void TextBar::Close() {
  field_.reset();
  text_.clear();
  hint_.clear();
  password_ = false;
}

void TextBar::Erase() {
  // The bytes after a character's first all start with the bits 10.
  while (!text_.empty() &&
         (static_cast<unsigned char>(text_.back()) & 0xC0) == 0x80) {
    text_.pop_back();
  }
  if (!text_.empty()) {
    text_.pop_back();
  }
}

Box TextBarBox(Vector2 display, SafeArea safe, float scale) {
  const float margin = kMargin * scale;
  return {.min = {safe.left + margin, safe.top + margin},
          .max = {display.x - safe.right - margin,
                  safe.top + margin + kHeight * scale}};
}

void DrawTextBar(const TextBar& bar, Box box, float time) {
  if (!bar.open()) {
    return;
  }
  ImDrawList* draw = ImGui::GetForegroundDrawList();
  const ImVec2 min{box.min.x, box.min.y};
  const ImVec2 max{box.max.x, box.max.y};
  draw->AddRectFilled(min, max, Faded(colors::kNight, 0.96f), Ui(2.0f));
  draw->AddRect(min, max, Faded(colors::kBrass, 0.9f), Ui(2.0f), 0, Ui(1.5f));

  // A password shows as a star for each of its characters.
  std::string shown = bar.text();
  if (bar.password()) {
    const auto characters = std::ranges::count_if(
        shown, [](unsigned char byte) { return (byte & 0xC0) != 0x80; });
    shown.assign(static_cast<std::size_t>(characters), '*');
  }
  const bool hint = shown.empty();
  const std::string& words = hint ? bar.hint() : shown;
  const ImVec2 size = ImGui::CalcTextSize(words.c_str());
  const float left = min.x + Ui(kPadding);
  const float right = max.x - Ui(kPadding);
  // A line longer than the bar shows its end, where the typing is.
  const float x = hint ? left : std::min(left, right - size.x);
  const float y = (min.y + max.y - size.y) / 2.0f;
  draw->PushClipRect({left - Ui(4.0f), min.y}, {right + Ui(3.0f), max.y}, true);
  draw->AddText({x, y}, hint ? colors::kMuted : colors::kPaper, words.c_str());
  // The caret, after the text, and before a hint.
  const float caret = hint ? left - Ui(3.0f) : x + size.x + Ui(1.0f);
  if (std::fmod(time, 1.0f) < 0.5f) {
    draw->AddLine({caret, y}, {caret, y + size.y}, colors::kPaper, Ui(1.5f));
  }
  draw->PopClipRect();
}

}  // namespace nanommo
