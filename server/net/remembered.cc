#include "server/net/remembered.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace nanommo {

void Remembered::Heard(int64_t sent) {
  const auto world = std::ranges::find(worlds_, sent, &World::sent);
  if (world != worlds_.end()) {
    world->heard = true;
  }
}

void Remembered::Start(int64_t sent, uint32_t copy) {
  passed_ = 0;
  if (copy != copy_ || (!worlds_.empty() && sent <= worlds_.back().sent)) {
    worlds_.clear();
    units_.clear();
    new_.clear();
  }
  copy_ = copy;
  sent_ = sent;
  worlds_.push_back({.sent = sent});
  if (worlds_.size() > kMostWorlds) {
    worlds_.pop_front();
  }
  heard_ = 0;
  coming_ = 0;
  newest_heard_ = 0;
  uint32_t bit = 1;
  for (auto world = worlds_.rbegin(); world != worlds_.rend(); ++world) {
    if (world->heard) {
      newest_heard_ = std::max(newest_heard_, world->sent);
      heard_ |= bit;
    } else if (heard_ == 0) {
      coming_ |= bit;
    }
    bit <<= 1;
  }
  std::erase_if(units_, [this](const Unit& unit) {
    return unit.gone != 0 && !Lingers(unit);
  });
  const auto old = static_cast<std::ptrdiff_t>(units_.size());
  units_.insert(units_.end(), new_.begin(), new_.end());
  new_.clear();
  std::ranges::inplace_merge(units_, units_.begin() + old, {}, &Unit::key);
}

bool Remembered::Lingers(const Unit& unit) const {
  // A later ack, or the end of the history, proves that the client dropped it.
  return unit.went && newest_heard_ < unit.gone &&
         worlds_.front().sent <= unit.gone;
}

void Remembered::PassUntil(uint64_t key) {
  for (; passed_ < units_.size() && units_[passed_].key < key; ++passed_) {
    if (units_[passed_].gone == 0) {
      units_[passed_].gone = sent_;
    }
  }
}

Remembered::Unit& Remembered::Note(uint64_t key, const Hashes& hashes) {
  PassUntil(key);
  const bool known = passed_ < units_.size() && units_[passed_].key == key;
  Unit& unit = known ? units_[passed_++] : new_.emplace_back();
  if (unit.gone != 0) {
    unit = {.went = unit.went};
  }
  unit.key = key;
  const auto note = [this](Part& part, std::size_t hash) {
    if (part.hash != hash) {
      part = {.hash = hash};
    } else if (!part.has) {
      part.sent <<= 1;
      part.has = (part.sent & heard_) != 0;
    }
  };
  note(unit.rest, hashes.rest);
  note(unit.name, hashes.name);
  note(unit.place, hashes.place);
  return unit;
}

const std::vector<uint64_t>& Remembered::Gone() {
  PassUntil(std::numeric_limits<uint64_t>::max());
  gone_.clear();
  for (const Unit& unit : units_) {
    if (unit.gone != 0 && Lingers(unit)) {
      gone_.push_back(unit.key);
    }
  }
  return gone_;
}

}  // namespace nanommo
