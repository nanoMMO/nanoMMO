#ifndef NANOMMO_COMMON_CONTENT_FACTIONS_H_
#define NANOMMO_COMMON_CONTENT_FACTIONS_H_

#include <cstdint>
#include <map>
#include <string_view>

#include "absl/status/statusor.h"

#include "common/content/factions.pb.h"

namespace nanommo {

/// The factions by id.
absl::StatusOr<std::map<uint32_t, factions::Faction>> ParseFactions(
    std::string_view text);

/// The faction whose herald this kind of NPC is, or nullptr.
const factions::Faction* HeraldOf(
    const std::map<uint32_t, factions::Faction>& factions, uint32_t kind);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_FACTIONS_H_
