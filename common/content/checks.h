#ifndef NANOMMO_COMMON_CONTENT_CHECKS_H_
#define NANOMMO_COMMON_CONTENT_CHECKS_H_

#include <cstdint>
#include <map>
#include <string_view>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "absl/strings/str_cat.h"
#include "google/protobuf/repeated_ptr_field.h"

namespace nanommo {

/// Indexes entries by id. Fails if an id is 0 or used twice.
template <typename Entry>
absl::StatusOr<std::map<uint32_t, Entry>> ById(
    const google::protobuf::RepeatedPtrField<Entry>& entries) {
  std::map<uint32_t, Entry> by_id;
  for (const Entry& entry : entries) {
    if (entry.id() == 0) {
      return absl::InvalidArgumentError(
          absl::StrCat("the ", entry.name(), " has no id"));
    }
    if (!by_id.emplace(entry.id(), entry).second) {
      return absl::InvalidArgumentError(
          absl::StrCat("two of them have the id ", entry.id()));
    }
  }
  return by_id;
}

/// Checks a count of the entry `what`, both ends included.
absl::Status CountBetween(std::string_view what, std::string_view field,
                          uint32_t count, uint32_t least, uint32_t most);

/// The land is checked by CheckContent(), which has the world file.
template <typename Kind, typename Spawn>
absl::Status CheckSpawn(const std::map<uint32_t, Kind>& kinds,
                        const Spawn& spawn) {
  if (!kinds.contains(spawn.kind())) {
    return absl::InvalidArgumentError(
        absl::StrCat("there's no kind ", spawn.kind()));
  }
  return absl::OkStatus();
}

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_CHECKS_H_
