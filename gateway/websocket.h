#ifndef NANOMMO_GATEWAY_WEBSOCKET_H_
#define NANOMMO_GATEWAY_WEBSOCKET_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "absl/status/status.h"
#include "absl/status/statusor.h"

namespace nanommo {

// Server side of the WebSocket protocol, RFC 6455.

struct Handshake {
  std::string path;
  std::string key;
  /// Last address of X-Forwarded-For, which the nearest proxy adds.
  std::string forwarded_for;
};

/// request ends with the blank line.
absl::StatusOr<Handshake> ParseHandshake(std::string_view request);

std::string AcceptKey(std::string_view key);

std::string Accept(std::string_view key);

std::string Refuse(int status, std::string_view why);

enum class Opcode : uint8_t {
  kContinuation = 0x0,
  kText = 0x1,
  kBinary = 0x2,
  kClose = 0x8,
  kPing = 0x9,
  kPong = 0xA,
};

struct Message {
  Opcode opcode;
  std::string payload;
};

/// Unmasked, as servers send them.
std::string ServerFrame(Opcode opcode, std::string_view payload);

/// Masked, as clients have to. Used by the tests.
std::string ClientFrame(Opcode opcode, std::string_view payload, uint32_t mask,
                        bool fin = true);

/// Assembles messages from masked frames. Control frames are returned as they
/// arrive, even between the fragments of a message.
class FrameDecoder {
 public:
  /// max_message limits the sum of a message's fragments.
  explicit FrameDecoder(std::size_t max_message) : max_(max_message) {}

  void Append(std::string_view bytes);

  /// nullopt until more bytes arrive, and permanently after an error in
  /// status().
  std::optional<Message> Next();

  const absl::Status& status() const { return status_; }

 private:
  std::optional<Message> Fail(std::string_view why);

  std::size_t max_;
  std::string buffer_;
  std::optional<Opcode> fragmented_;
  std::string fragments_;
  absl::Status status_;
};

}  // namespace nanommo

#endif  // NANOMMO_GATEWAY_WEBSOCKET_H_
