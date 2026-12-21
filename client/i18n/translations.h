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

/// A PO file's Plural-Forms, a C expression of n (see client/assets/po/ro.po).
class PluralRule {
 public:
  /// English's, with one form for 1 and the other for the rest.
  PluralRule() = default;

  /// Refuses a rule that can't be read, or that picks a form past its last.
  static absl::StatusOr<PluralRule> Parse(std::string_view forms);

  int forms() const { return forms_; }

  /// From 0.
  int Form(uint64_t n) const;

 private:
  int forms_ = 2;
  std::string plural_ = "n != 1";
};

/// A language's translations, from a gettext PO file.
class Catalog {
 public:
  /// Leaves out fuzzy entries, and those with a placeholder the English lacks.
  static absl::StatusOr<Catalog> Parse(std::string_view po);

  /// Marks and lengthens the strings, to show what's missed or cut off.
  static absl::StatusOr<Catalog> PseudoFrom(std::string_view pot);

  /// Null for one there isn't.
  const char* Find(std::string_view context, std::string_view text) const;

  /// The form for the count, or null.
  const char* Find(std::string_view context, std::string_view one,
                   uint64_t n) const;

 private:
  // Keyed as gettext does, by the context, an EOT and the English.
  std::map<std::string, std::vector<std::string>, std::less<>> translations_;
  PluralRule plurals_;
};

/// Such as "[Șéțțîñgș ~~~]".
std::string Pseudo(std::string_view english);

/// The code names its PO file, and the name is in that language.
struct Language {
  const char* code;
  const char* name;
};

/// Made from the template, nanommo.pot.
inline constexpr std::string_view kPseudo = "pseudo";

inline constexpr std::array<Language, 3> kLanguages = {{
    {"", "English"},
    {"ro", "Română"},
    {"pseudo", "Pseudo"},
}};

/// Next to the client.
std::string LanguageFolder();

/// From its PO file in the folder. An empty code or an error gives English.
absl::Status UseLanguage(std::string_view code, const std::string& folder);

/// The pointer lasts until the language changes, or as long as text.
const char* Tr(const char* text);

/// The context tells apart two meanings, or names content, such as "item 8".
const char* Tr(std::string_view context, const char* text);

const char* TrN(const char* one, const char* many, uint64_t n);
const char* TrN(std::string_view context, const char* one, const char* many,
                uint64_t n);

/// With the English as its ImGui ID, which keeps a widget the same.
const char* TrLabel(const char* label);

/// Marks a string for the template, as gettext's N_ does.
constexpr const char* N_(const char* text) { return text; }
constexpr const char* N_(const char* /*context*/, const char* text) {
  return text;
}

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_I18N_TRANSLATIONS_H_
