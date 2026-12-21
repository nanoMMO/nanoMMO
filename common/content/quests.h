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

/// The quests by id.
absl::StatusOr<std::map<uint32_t, quests::Quest>> ParseQuests(
    std::string_view text);

/// Whether the flags have all of `needs` and none of `unless`.
bool Meets(const std::set<std::string>& flags,
           const google::protobuf::RepeatedPtrField<std::string>& needs,
           const google::protobuf::RepeatedPtrField<std::string>& unless);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_QUESTS_H_
