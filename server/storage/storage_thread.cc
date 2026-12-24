#include "server/storage/storage_thread.h"

#include "server/net/threads.h"

namespace nanommo {

StorageThread::StorageThread(asio::io_context& io, Database& database,
                             Redis& redis, Metrics& metrics)
    : io_(io),
      metrics_(metrics),
      stores_{.tokens = Tokens(redis),
              .cache = PlayerCache(redis),
              .players = Players(database, redis),
              .guilds = Guilds(database, redis)},
      thread_(1) {
  asio::post(thread_, [] { NameThisThread("storage"); });
}

StorageThread::~StorageThread() { thread_.join(); }

}  // namespace nanommo
