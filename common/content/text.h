#ifndef NANOMMO_COMMON_CONTENT_TEXT_H_
#define NANOMMO_COMMON_CONTENT_TEXT_H_

#include <string>
#include <string_view>

#include "absl/status/status.h"
#include "absl/status/statusor.h"
#include "google/protobuf/message.h"

namespace nanommo {

/// Parses protobuf text format. The error has the line number.
absl::Status ParseText(std::string_view text,
                       google::protobuf::Message& message);

absl::StatusOr<std::string> ReadFile(const std::string& path);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_TEXT_H_
