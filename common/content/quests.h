#ifndef NANOMMO_COMMON_CONTENT_QUESTS_H_
#define NANOMMO_COMMON_CONTENT_QUESTS_H_

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>

#include "absl/status/statusor.h"
#include "google/protobuf/repeated_ptr_field.h"

#include "common/content/quests.pb.h"

namespace nanommo {

/// The quests in text format, by id, or what's wrong with them: a field
/// quests.proto doesn't have, a quest with no id or with another's, one with
/// no giver, one that asks for no kills, or a prize of none of an item.
absl::StatusOr<std::map<uint32_t, quests::Quest>> ParseQuests(
    std::string_view text);

/// Whether a player with these flags has all of those in needs and none of
/// those in unless, as a quest or an NPC's line asks.
bool Meets(const std::set<std::string>& flags,
           const google::protobuf::RepeatedPtrField<std::string>& needs,
           const google::protobuf::RepeatedPtrField<std::string>& unless);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_QUESTS_H_
