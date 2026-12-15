#include "server/net/token_bucket.h"

#include <algorithm>
#include <chrono>
#include <map>
#include <string>

namespace nanommo {

TokenBucket::TokenBucket(int size, std::chrono::steady_clock::duration refill)
    : size_(size), refill_(refill), tokens_(size) {}

bool TokenBucket::Take(std::chrono::steady_clock::time_point now) {
  const double refilled =
      (now - last_) / std::chrono::duration<double>(refill_);
  tokens_ = std::min(tokens_ + refilled, static_cast<double>(size_));
  last_ = now;
  if (tokens_ < 1.0) {
    return false;
  }
  tokens_ -= 1.0;
  return true;
}

bool TokenBucket::Full(std::chrono::steady_clock::time_point now) const {
  return tokens_ + (now - last_) / std::chrono::duration<double>(refill_) >=
         size_;
}

TokenBuckets::TokenBuckets(int size, std::chrono::steady_clock::duration refill)
    : size_(size), refill_(refill) {}

bool TokenBuckets::Take(const std::string& key,
                        std::chrono::steady_clock::time_point now) {
  if (now - swept_ >= size_ * refill_) {
    std::erase_if(buckets_, [now](const auto& bucket) {
      return bucket.second.Full(now);
    });
    swept_ = now;
  }
  return buckets_.try_emplace(key, size_, refill_).first->second.Take(now);
}

}  // namespace nanommo
