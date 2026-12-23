#ifndef NANOMMO_SERVER_NET_TOKEN_BUCKET_H_
#define NANOMMO_SERVER_NET_TOKEN_BUCKET_H_

#include <chrono>
#include <cstddef>
#include <map>
#include <string>

namespace nanommo {

/// Rate limiter with a burst of `size` and one token back per `refill`.
class TokenBucket {
 public:
  TokenBucket(int size, std::chrono::steady_clock::duration refill);

  bool Take(std::chrono::steady_clock::time_point now);

  bool Full(std::chrono::steady_clock::time_point now) const;

 private:
  int size_;
  std::chrono::steady_clock::duration refill_;
  double tokens_;
  std::chrono::steady_clock::time_point last_;
};

class TokenBuckets {
 public:
  TokenBuckets(int size, std::chrono::steady_clock::duration refill);

  bool Take(const std::string& key, std::chrono::steady_clock::time_point now);

  std::size_t size() const { return buckets_.size(); }

 private:
  int size_;
  std::chrono::steady_clock::duration refill_;
  std::map<std::string, TokenBucket> buckets_;
  std::chrono::steady_clock::time_point swept_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_TOKEN_BUCKET_H_
