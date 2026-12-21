#ifndef NANOMMO_SERVER_WORLD_STORYTELLER_H_
#define NANOMMO_SERVER_WORLD_STORYTELLER_H_

#include <cstdint>
#include <functional>
#include <string>

#include "absl/status/statusor.h"
#include "asio/io_context.hpp"
#include "asio/thread_pool.hpp"

namespace nanommo {

/// Asks mvGPT for stories on its own threads, as a tick mustn't wait on it.
class Storyteller {
 public:
  static constexpr uint16_t kPort = 8000;

  using Told = std::function<void(absl::StatusOr<std::string>)>;

  Storyteller(asio::io_context& io, std::string host);

  /// Calls told on the io_context's thread.
  void Tell(std::string prompt, Told told);

 private:
  absl::StatusOr<std::string> Complete(const std::string& prompt) const;

  asio::io_context& io_;
  std::string host_;
  asio::thread_pool threads_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_STORYTELLER_H_
