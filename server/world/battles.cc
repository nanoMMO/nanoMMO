#include "server/world/battles.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/str_split.h"

namespace nanommo {

namespace {

std::string KeyOf(const std::string& world) {
  return absl::StrCat("campus:", world);
}

}  // namespace

absl::StatusOr<int64_t> Battles::Called(const std::string& world,
                                        int64_t* fights) {
  const absl::StatusOr<std::string> closes =
      redis_.Command({"GET", KeyOf(world)});
  if (absl::IsNotFound(closes.status())) {
    return 0;
  }
  if (!closes.ok()) {
    return closes.status();
  }
  const std::vector<std::string_view> times = absl::StrSplit(*closes, ' ');
  int64_t until = 0;
  int64_t lobbies = 0;
  if (times.size() > 2 || !absl::SimpleAtoi(times[0], &until) ||
      (times.size() == 2 && !absl::SimpleAtoi(times[1], &lobbies))) {
    return absl::DataLossError(
        absl::StrCat(KeyOf(world), " is ", *closes, ", which isn't a time"));
  }
  if (fights != nullptr) {
    *fights = lobbies;
  }
  return until;
}

absl::Status Battles::Call(const std::string& world, int64_t closes,
                           int64_t fights) {
  // Redis drops the key as the call ends, so nothing's left to clear up.
  const std::string times =
      fights != 0 ? absl::StrCat(closes, " ", fights) : absl::StrCat(closes);
  return redis_
      .Command({"SET", KeyOf(world), times, "EXAT", absl::StrCat(closes)})
      .status();
}

}  // namespace nanommo
