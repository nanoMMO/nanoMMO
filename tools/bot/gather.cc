#include "tools/bot/gather.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>

#include "common/protocol/positions.h"

namespace nanommo {

namespace {

constexpr std::chrono::seconds kAskAgain{1};

// Meters.
constexpr float kFarthest = 12.0f;

float Away(Position at, const SeenDrop& drop) {
  const Position lies = PositionOf(drop.item);
  return lies.storey == at.storey ? std::hypot(lies.x - at.x, lies.z - at.z)
                                  : 2.0f * kFarthest;
}

}  // namespace

void Gathering::Take(const protocol::Drops& news, Clock::time_point now) {
  drops_.Take(news, now);
  drops_.TakeTaken();
  std::erase_if(visited_,
                [&](uint32_t id) { return !drops_.all().contains(id); });
}

bool Gathering::Reaches(uint32_t you, Position at, Clock::time_point now) {
  if (asked_ && now - *asked_ < kAskAgain) {
    return false;
  }
  for (const auto& [id, drop] : drops_.all()) {
    if (drop.item.owner() == you && Away(at, drop) <= kPromptReach) {
      asked_ = now;
      return true;
    }
  }
  return false;
}

std::optional<Place> Gathering::Next(uint32_t you, Position at) {
  float nearest = kFarthest;
  uint32_t next = 0;
  std::optional<Place> place;
  for (const auto& [id, drop] : drops_.all()) {
    const float away = Away(at, drop);
    if (drop.item.owner() == you && away > kPromptReach && away < nearest &&
        !visited_.contains(id)) {
      const Position lies = PositionOf(drop.item);
      nearest = away;
      next = id;
      place = {.x = lies.x.metres(), .z = lies.z.metres()};
    }
  }
  if (place) {
    visited_.insert(next);
  }
  return place;
}

uint32_t Gathering::Lying(uint32_t item, Position at) const {
  for (const auto& [id, drop] : drops_.all()) {
    if (drop.item.stack().item() == item && Away(at, drop) <= kPromptReach) {
      return id;
    }
  }
  return 0;
}

}  // namespace nanommo
