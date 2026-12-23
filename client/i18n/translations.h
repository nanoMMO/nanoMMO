#ifndef NANOMMO_CLIENT_I18N_TRANSLATIONS_H_
#define NANOMMO_CLIENT_I18N_TRANSLATIONS_H_

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

namespace nanommo {

/// Plural-Forms of a PO file, a C expression in n. See client/assets/po/ro.po.
class PluralRule {
 public:
  /// The English rule, n != 1.
  PluralRule() = default;

  /// InvalidArgument for a syntax error or a form outside nplurals.
  static absl::StatusOr<PluralRule> Parse(std::string_view forms);

  int forms() const { return forms_; }

  /// Index of the plural form for n, from 0.
  int Form(uint64_t n) const;

 private:
  int forms_ = 2;
  std::string plural_ = "n != 1";
};

/// Translations of one language, read from a gettext PO file.
class Catalog {
 public:
  /// Skips fuzzy entries and entries with placeholders missing in the English.
  static absl::StatusOr<Catalog> Parse(std::string_view po);

  /// Pseudolocalization from the POT template, to find
  /// untranslated or clipped text.
  static absl::StatusOr<Catalog> PseudoFrom(std::string_view pot);

  /// nullptr if there's no translation.
  const char* Find(std::string_view context, std::string_view text) const;

  /// The plural form for n, nullptr if there's no translation.
  const char* Find(std::string_view context, std::string_view one,
                   uint64_t n) const;

 private:
  // Keyed by context, EOT (\x04) and the English text, like gettext's MO files.
  std::map<std::string, std::vector<std::string>, std::less<>> translations_;
  PluralRule plurals_;
};

/// "[Șéțțîñgș ~~~]" for "Settings".
std::string Pseudo(std::string_view english);

/// code names the PO file, name is the language's name in that language.
struct Language {
  const char* code;
  const char* name;
};

/// Generated from nanommo.pot.
inline constexpr std::string_view kPseudo = "pseudo";

inline constexpr std::array<Language, 3> kLanguages = {{
    {"", "English"},
    {"ro", "Română"},
    {"pseudo", "Pseudo"},
}};

/// The po/ folder next to the binary.
std::string LanguageFolder();

/// Loads CODE.po from folder. Falls back to English if
/// code is empty or on error.
absl::Status UseLanguage(std::string_view code, const std::string& folder);

/// The result is valid until the next UseLanguage(), or as long as text.
const char* Tr(const char* text);

/// context disambiguates, or names a content entry, such as "item 8".
const char* Tr(std::string_view context, const char* text);

const char* TrN(const char* one, const char* many, uint64_t n);
const char* TrN(std::string_view context, const char* one, const char* many,
                uint64_t n);

/// Appends the English label as the ImGui id, which keeps the id
/// stable across languages.
const char* TrLabel(const char* label);

/// Marks a string for extraction without translating it, like gettext's N_.
constexpr const char* N_(const char* text) { return text; }
constexpr const char* N_(const char* /*context*/, const char* text) {
  return text;
}

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_I18N_TRANSLATIONS_H_
