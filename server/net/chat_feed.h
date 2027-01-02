#ifndef NANOMMO_SERVER_NET_CHAT_FEED_H_
#define NANOMMO_SERVER_NET_CHAT_FEED_H_

#include <atomic>
#include <chrono>
#include <functional>
#include <string>

#include "asio/io_context.hpp"
#include "asio/thread_pool.hpp"

#include "server/storage/chat_log.h"
#include "server/storage/redis.h"
#include "server/telemetry/metrics.h"

namespace nanommo {

/// Brings the chat of the world's other instances, on a thread that waits in
/// XREAD over a Redis connection of which it is the only user.
///
/// ```
///  instance A              Redis                      instance B
///  ChatLog::Keep, Wait     chat:<world>:live          thread "chat"
///    |--XADD------------------>|                         |
///    |                         |<--XREAD BLOCK, last id--|
///    |                         |--entries--------------->|
///    |                                                   |--asio::post-->
///    |                                       ChatService::Hear() on the
///    |                                       io_context, then the clients
/// ```
///
/// After a lost connection it goes on from the last id it read. The stream
/// holds about ChatLog::kLive entries.
class ChatFeed {
 public:
  using Hear = std::function<void(const ChatNews&)>;

  /// Longest wait of a read, which bounds the time to stop.
  static constexpr std::chrono::milliseconds kWait{500};

  /// Calls hear on the io_context. What it refers to has to outlive the
  /// handlers left there.
  ChatFeed(asio::io_context& io, Redis& redis, const std::string& world,
           std::string instance, Metrics& metrics, Hear hear);
  ~ChatFeed();

  ChatFeed(const ChatFeed&) = delete;
  ChatFeed& operator=(const ChatFeed&) = delete;

 private:
  void Run();

  asio::io_context& io_;
  Metrics& metrics_;
  ChatNewsReader reader_;
  Hear hear_;
  std::atomic<bool> stopping_ = false;
  /// Last, so the thread ends before the data it uses.
  asio::thread_pool thread_{1};
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_CHAT_FEED_H_
