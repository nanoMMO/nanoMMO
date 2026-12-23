#ifndef NANOMMO_SERVER_WORLD_STORYTELLER_H_
#define NANOMMO_SERVER_WORLD_STORYTELLER_H_

#include <cstdint>
#include <functional>
#include <string>

#include "absl/status/statusor.h"
#include "asio/io_context.hpp"
#include "asio/thread_pool.hpp"

namespace nanommo {

/// Client of the storyteller service. Requests block, so they run on a pool of
/// threads.
///
/// ```
///  io_context thread              pool, 16 threads         storyteller
///   Input.talk
///     |--Tell(prompt, told)-------->|                          |
///     |                             |--POST /v1/completions--->|
///     |                             |  {prompt, max_tokens}    | batches the
///     |                             |                          | waiting ones
///     |                             |<--/choices/0/text--------|
///     |<--asio::post, told(story)---|
///   chat lines to the client
/// ```
class Storyteller {
 public:
  static constexpr uint16_t kPort = 8000;

  using Told = std::function<void(absl::StatusOr<std::string>)>;

  Storyteller(asio::io_context& io, std::string host);

  /// Calls told on the io_context thread.
  void Tell(std::string prompt, Told told);

 private:
  absl::StatusOr<std::string> Complete(const std::string& prompt) const;

  asio::io_context& io_;
  std::string host_;
  asio::thread_pool threads_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_STORYTELLER_H_
