#include "client/i18n/thai.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>

namespace nanommo {

namespace {

constexpr int kYoYing = 0x0E0D;
constexpr int kThoThan = 0x0E10;
constexpr int kLastConsonant = 0x0E2E;
constexpr int kSaraAa = 0x0E32;
constexpr int kSaraAm = 0x0E33;
constexpr int kFirstTone = 0x0E48;
constexpr int kLastTone = 0x0E4C;
constexpr int kNikhahit = 0x0E4D;
constexpr std::array<int, 3> kTall = {0x0E1B, 0x0E1D, 0x0E1F};
constexpr std::array<int, 7> kUpperVowels = {0x0E31, 0x0E34, 0x0E35,   0x0E36,
                                             0x0E37, 0x0E47, kNikhahit};

// The code points that scripts/thai_fonts.py adds, in the same order.
constexpr int kRaisedTones = 0x0E5C;
constexpr int kTallTones = 0x0E61;
constexpr int kRaisedTallTones = 0x0E66;
constexpr int kTallVowels = 0x0E6B;
constexpr int kYoYingCut = 0x0E72;
constexpr int kThoThanCut = 0x0E73;

// The Thai letter at the start of text, or 0. All take three bytes in UTF-8.
int ThaiAt(std::string_view text) {
  if (text.size() < 3 || text[0] != '\xE0' ||
      (text[1] != '\xB8' && text[1] != '\xB9')) {
    return 0;
  }
  return 0x0E00 | ((text[1] & 0x01) << 6) | (text[2] & 0x3F);
}

void Append(std::string& to, int letter) {
  to += '\xE0';
  to += static_cast<char>(0x80 | ((letter >> 6) & 0x3F));
  to += static_cast<char>(0x80 | (letter & 0x3F));
}

bool IsTone(int letter) { return letter >= kFirstTone && letter <= kLastTone; }

bool IsLowerVowel(int letter) { return letter >= 0x0E38 && letter <= 0x0E3A; }

int UpperVowel(int letter, bool tall) {
  if (!tall) {
    return letter;
  }
  return kTallVowels +
         static_cast<int>(std::ranges::find(kUpperVowels, letter) -
                          kUpperVowels.begin());
}

int Tone(int letter, bool tall, bool raised) {
  if (!tall && !raised) {
    return letter;
  }
  const int first = !tall    ? kRaisedTones
                    : raised ? kRaisedTallTones
                             : kTallTones;
  return first + letter - kFirstTone;
}

}  // namespace

std::string StackThai(std::string_view text) {
  std::string stacked;
  stacked.reserve(text.size());
  bool tall = false;
  bool vowel_above = false;
  for (std::size_t i = 0; i < text.size();) {
    const int letter = ThaiAt(text.substr(i));
    if (letter == 0) {
      stacked += text[i++];
      tall = vowel_above = false;
      continue;
    }
    i += 3;
    const int next = ThaiAt(text.substr(i));
    if (IsTone(letter) && next == kSaraAm) {
      Append(stacked, UpperVowel(kNikhahit, tall));
      Append(stacked, Tone(letter, tall, true));
      Append(stacked, kSaraAa);
      i += 3;
    } else if (IsTone(letter)) {
      Append(stacked, Tone(letter, tall, vowel_above));
    } else if (letter == kSaraAm && tall) {
      Append(stacked, UpperVowel(kNikhahit, tall));
      Append(stacked, kSaraAa);
    } else if (std::ranges::contains(kUpperVowels, letter)) {
      Append(stacked, UpperVowel(letter, tall));
      vowel_above = true;
    } else if (IsLowerVowel(next) && letter == kYoYing) {
      Append(stacked, kYoYingCut);
    } else if (IsLowerVowel(next) && letter == kThoThan) {
      Append(stacked, kThoThanCut);
    } else {
      Append(stacked, letter);
    }
    if (letter <= kLastConsonant) {
      tall = std::ranges::contains(kTall, letter);
      vowel_above = false;
    }
  }
  return stacked;
}

}  // namespace nanommo
