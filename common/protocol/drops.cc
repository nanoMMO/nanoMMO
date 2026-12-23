#include "common/protocol/drops.h"

#include <chrono>
#include <cstdint>
#include <utility>
#include <vector>

namespace nanommo {

namespace {

// For a client that doesn't take them, such as a hidden browser tab.
constexpr std::size_t kMostTaken = 100;

}  // namespace

void SeenDrops::Take(const protocol::Drops& news, Clock::time_point now) {
  if (news.fresh()) {
    drops_.clear();
  }
  for (const protocol::GroundItem& item : news.items()) {
    const auto fell = now - std::chrono::milliseconds(100) * item.age();
    drops_.insert_or_assign(item.id(), SeenDrop{.item = item, .fell = fell});
  }
  for (int i = 0; i < news.taken_size() && i < news.takers_size(); ++i) {
    const auto drop = drops_.find(news.taken(i));
    if (drop == drops_.end()) {
      continue;
    }
    if (taken_.size() < kMostTaken) {
      taken_.push_back(
          {.drop = std::move(drop->second), .taker = news.takers(i)});
    }
    drops_.erase(drop);
  }
  for (const uint32_t id : news.gone()) {
    drops_.erase(id);
  }
}

std::vector<SeenDrops::Taken> SeenDrops::TakeTaken() {
  return std::exchange(taken_, {});
}

bool MayTake(const SeenDrop& drop, uint32_t player,
             SeenDrops::Clock::time_point now) {
  return drop.item.owner() == 0 || drop.item.owner() == player ||
         now - drop.fell >= kOwnersTime;
}

}  // namespace nanommo
