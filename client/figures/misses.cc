#include "client/figures/misses.h"

#include <algorithm>
#include <vector>

namespace nanommo {

namespace {

// Seconds that a miss waits for the hit frame of the blow.
constexpr float kWaits = 0.5f;

}  // namespace

void Misses::Add(uint32_t player, uint32_t target, bool monster) {
  missed_.push_back({.player = player, .target = target, .monster = monster});
}

void Misses::Update(float seconds) {
  for (Missed& missed : missed_) {
    missed.age += seconds;
  }
  std::erase_if(missed_,
                [](const Missed& missed) { return missed.age > kWaits; });
}

void Misses::TakeFrom(Contact& contact) {
  std::erase_if(contact.struck,
                [&](uint32_t id) { return Take(contact.player, id, true); });
  std::erase_if(contact.rivals,
                [&](uint32_t id) { return Take(contact.player, id, false); });
}

bool Misses::Take(uint32_t player, uint32_t target, bool monster) {
  const auto found = std::ranges::find_if(missed_, [&](const Missed& missed) {
    return missed.player == player && missed.target == target &&
           missed.monster == monster;
  });
  if (found == missed_.end()) {
    return false;
  }
  missed_.erase(found);
  return true;
}

}  // namespace nanommo
