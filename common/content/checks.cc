#include "common/content/checks.h"

#include "absl/strings/str_cat.h"

namespace nanommo {

absl::Status CountBetween(std::string_view what, std::string_view field,
                          uint32_t count, uint32_t least, uint32_t most) {
  if (count < least || count > most) {
    return absl::InvalidArgumentError(
        absl::StrCat(what, " has ", count, " ", field, ", where the kind has ",
                     least, " to ", most));
  }
  return absl::OkStatus();
}

}  // namespace nanommo
