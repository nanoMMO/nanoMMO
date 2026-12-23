#ifndef NANOMMO_COMMON_CONTENT_QUESTS_H_
#define NANOMMO_COMMON_CONTENT_QUESTS_H_

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "absl/status/statusor.h"
#include "google/protobuf/repeated_ptr_field.h"

#include "common/content/quests.pb.h"

namespace nanommo {

/// Keyed by id.
absl::StatusOr<std::map<uint32_t, quests::Quest>> ParseQuests(
    std::string_view text);

/// Bytes of a page of Meet.text, which fits in the talk window of a phone.
inline constexpr std::size_t kMostPage = 300;

/// Kills or people that the goal asks for.
uint32_t GoalOf(const quests::Quest& quest);

/// Progress towards GoalOf(). `saved` is the value in Player.quests, a number
/// of kills or a mask with a bit per entry of `meet`.
uint32_t ReachedOf(const quests::Quest& quest, uint32_t saved);

bool Finished(const quests::Quest& quest, uint32_t saved);

/// Indexes into `meet` of the people left in the lowest unfinished stage.
std::vector<int> Waiting(const quests::Quest& quest, uint32_t saved);

/// Whether the giver and the people to meet are in this land.
bool TakesPlaceIn(const quests::Quest& quest, std::string_view land);

/// Whether the flags include all of `needs` and none of `unless`.
bool Meets(const std::set<std::string>& flags,
           const google::protobuf::RepeatedPtrField<std::string>& needs,
           const google::protobuf::RepeatedPtrField<std::string>& unless);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_QUESTS_H_
