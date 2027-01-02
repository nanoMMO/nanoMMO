#ifndef NANOMMO_SERVER_STORAGE_STORAGE_THREAD_H_
#define NANOMMO_SERVER_STORAGE_STORAGE_THREAD_H_

#include <chrono>
#include <utility>

#include "asio/io_context.hpp"
#include "asio/post.hpp"
#include "asio/thread_pool.hpp"

#include "server/login/tokens.h"
#include "server/storage/database.h"
#include "server/storage/friends.h"
#include "server/storage/guilds.h"
#include "server/storage/players.h"
#include "server/storage/redis.h"
#include "server/telemetry/metrics.h"

namespace nanommo {

/// What a job on the storage thread can use.
struct Stores {
  Tokens tokens;
  PlayerCache cache;
  Players players;
  Guilds guilds;
  Friends friends;
};

/// Runs the calls to MySQL, and the logins, so that the tick waits for neither.
/// One thread runs the jobs in order, over connections of which it is the only
/// user.
///
/// ```
///  io_context thread                 storage thread          MySQL, Redis
///    |--Run(job, done)------------------>|                        |
///    |  ticks go on                      |--job(Stores&)--------->|
///    |                                   |<-----------------------|
///    |<--asio::post, done(result)--------|
/// ```
///
/// Players may leave between a job and the answer.
class StorageThread {
 public:
  StorageThread(asio::io_context& io, Database& database, Redis& redis,
                Metrics& metrics);

  /// Finishes the jobs that wait.
  ~StorageThread();

  StorageThread(const StorageThread&) = delete;
  StorageThread& operator=(const StorageThread&) = delete;

  /// Calls job(Stores&) on the thread, then done(result) on the io_context.
  template <typename Job, typename Done>
  void Run(Job job, Done done) {
    asio::post(thread_, [this, asked = std::chrono::steady_clock::now(),
                         job = std::move(job),
                         done = std::move(done)]() mutable {
      auto result = job(stores_);
      metrics_.ObserveStorage(std::chrono::steady_clock::now() - asked);
      asio::post(
          io_, [done = std::move(done), result = std::move(result)]() mutable {
            done(std::move(result));
          });
    });
  }

 private:
  asio::io_context& io_;
  Metrics& metrics_;
  Stores stores_;
  asio::thread_pool thread_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_STORAGE_STORAGE_THREAD_H_
