#include "common/content/npcs.h"

#include <cstdint>
#include <map>
#include <string_view>
#include <utility>

#include "absl/status/status.h"
#include "absl/strings/str_cat.h"

#include "common/content/checks.h"
#include "common/content/text.h"

namespace nanommo {

absl::StatusOr<NpcTable> ParseNpcs(std::string_view text) {
  npcs::Npcs file;
  const absl::Status parsed = ParseText(text, file);
  if (!parsed.ok()) {
    return parsed;
  }
  absl::StatusOr<std::map<uint32_t, npcs::Kind>> kinds = ById(file.kinds());
  if (!kinds.ok()) {
    return kinds.status();
  }
  NpcTable table{.kinds = *std::move(kinds),
                 .spawns = {file.spawns().begin(), file.spawns().end()}};
  for (const auto& [id, kind] : table.kinds) {
    const npcs::Look& look = kind.look();
    if (look.body().empty() && look.skin() == 0) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", kind.name(), " has no skin"));
    }
    if (!look.body().empty() && look.height() <= 0.0f) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", kind.name(), " has a body without a height"));
    }
  }
  for (const npcs::Spawn& spawn : table.spawns) {
    const absl::Status checked = CheckSpawn(table.kinds, spawn);
    if (!checked.ok()) {
      return checked;
    }
  }
  return table;
}

}  // namespace nanommo
