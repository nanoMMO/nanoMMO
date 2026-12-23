#include "server/world/drops.h"

#include <chrono>
#include <cstdint>
#include <iterator>
#include <map>
#include <utility>
#include <vector>

namespace nanommo {

uint32_t Drops::Add(Dropped dropped) {
  while (drops_.size() >= kMost) {
    Erase(drops_.begin());
  }
  const uint32_t id = next_++;
  if (dropped.unsaved != 0) {
    unsaved_.emplace(dropped.unsaved, id);
  }
  Changed(id, dropped);
  drops_.emplace(id, std::move(dropped));
  return id;
}

const Dropped* Drops::Find(uint32_t id) const {
  const auto drop = drops_.find(id);
  return drop != drops_.end() ? &drop->second : nullptr;
}

void Drops::Take(uint32_t id, uint32_t taker) {
  if (const auto drop = drops_.find(id); drop != drops_.end()) {
    Erase(drop, taker);
  }
}

void Drops::Leave(uint32_t id, uint32_t count) {
  if (const auto drop = drops_.find(id); drop != drops_.end()) {
    drop->second.stack.set_count(count);
    Changed(id, drop->second);
  }
}

void Drops::LeaveGold(uint32_t id, uint32_t gold) {
  if (const auto drop = drops_.find(id); drop != drops_.end()) {
    drop->second.gold = gold;
    Changed(id, drop->second);
  }
}

void Drops::Step(std::chrono::nanoseconds clock) {
  for (auto drop = drops_.begin(); drop != drops_.end();) {
    const auto next = std::next(drop);
    if (drop->second.expires <= clock) {
      Erase(drop);
    }
    drop = next;
  }
}

void Drops::Saved(uint32_t thrower) {
  const auto [first, last] = unsaved_.equal_range(thrower);
  for (auto it = first; it != last; ++it) {
    if (const auto drop = drops_.find(it->second); drop != drops_.end()) {
      drop->second.unsaved = 0;
    }
  }
  unsaved_.erase(first, last);
}

void Drops::Lost(uint32_t thrower) {
  const auto [first, last] = unsaved_.equal_range(thrower);
  for (auto it = first; it != last; ++it) {
    if (const auto drop = drops_.find(it->second); drop != drops_.end()) {
      Erase(drop);
    }
  }
  unsaved_.erase(first, last);
}

std::vector<DropChange> Drops::TakeChanges() {
  std::vector<DropChange> changes;
  changes.reserve(changes_.size());
  for (const auto& [id, change] : changes_) {
    changes.push_back(change);
  }
  changes_.clear();
  return changes;
}

void Drops::Erase(std::map<uint32_t, Dropped>::iterator drop, uint32_t taker) {
  Changed(drop->first, drop->second, taker);
  drops_.erase(drop);
}

void Drops::Changed(uint32_t id, const Dropped& dropped, uint32_t taker) {
  changes_[id] = {.id = id, .at = dropped.at, .taker = taker};
}

}  // namespace nanommo
