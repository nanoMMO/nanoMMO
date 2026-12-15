#include "server/world/battles.h"

#include <cstdint>
#include <string>

#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"

namespace nanommo {

namespace {

std::string KeyOf(const std::string& world) {
  return absl::StrCat("campus:", world);
}

}  // namespace

absl::StatusOr<int64_t> Battles::Called(const std::string& world) {
  const absl::StatusOr<std::string> closes =
      redis_.Command({"GET", KeyOf(world)});
  if (absl::IsNotFound(closes.status())) {
    return 0;
  }
  if (!closes.ok()) {
    return closes.status();
  }
  int64_t until = 0;
  if (!absl::SimpleAtoi(*closes, &until)) {
    return absl::DataLossError(
        absl::StrCat(KeyOf(world), " is ", *closes, ", which isn't a time"));
  }
  return until;
}

absl::Status Battles::Call(const std::string& world, int64_t closes) {
  // Redis drops the key as the call ends, so nothing's left to clear up.
  return redis_
      .Command({"SET", KeyOf(world), absl::StrCat(closes), "EXAT",
                absl::StrCat(closes)})
      .status();
}

}  // namespace nanommo
