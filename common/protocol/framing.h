#ifndef NANOMMO_COMMON_PROTOCOL_FRAMING_H_
#define NANOMMO_COMMON_PROTOCOL_FRAMING_H_

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "absl/status/status.h"
#include "google/protobuf/message_lite.h"

namespace nanommo {

constexpr std::size_t kHeaderSize = 4;

/// Limits what a corrupt or hostile length can make the reader buffer.
constexpr std::size_t kMaxMessageSize = 64 * 1024;

std::string Header(std::size_t size);

/// Length-prefixed message for the TLS and WebSocket streams.
///
/// ```
///   0        4                        4 + size
///   +--------+------------------------+
///   | size   | protobuf message       |
///   +--------+------------------------+
///   uint32, big-endian, up to kMaxMessageSize
/// ```
std::string Frame(const google::protobuf::MessageLite& message);

class FrameReader {
 public:
  void Append(std::string_view bytes);

  /// nullopt until a message is complete. status() reports an oversized one.
  std::optional<std::string> Next();

  const absl::Status& status() const { return status_; }

 private:
  std::string buffer_;
  absl::Status status_;
};

}  // namespace nanommo

#endif  // NANOMMO_COMMON_PROTOCOL_FRAMING_H_
