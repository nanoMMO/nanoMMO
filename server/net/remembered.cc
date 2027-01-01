#include "server/net/remembered.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>
#include <vector>

namespace nanommo {

namespace {

// Units that stay in view next to each other.
struct Run {
  std::size_t from = 0;
  std::size_t to = 0;
  std::size_t size = 0;
};

// Moves the values of the runs and starts the others from zero. `spare` saves
// an allocation.
template <typename Value>
void Reorder(std::span<const Run> runs, std::size_t size,
             std::vector<Value>& spare, std::vector<Value>& values) {
  spare.resize(size);
  std::size_t end = 0;
  for (const Run& run : runs) {
    std::fill(&spare[end], &spare[run.to], Value{});
    std::copy_n(&values[run.from], run.size, &spare[run.to]);
    end = run.to + run.size;
  }
  std::fill(spare.begin() + static_cast<std::ptrdiff_t>(end), spare.end(),
            Value{});
  values.swap(spare);
}

void Compare(std::span<const uint32_t> now, uint32_t heard,
             Remembered::Part& part) {
  for (std::size_t i = 0; i < now.size(); ++i) {
    constexpr uint32_t kHas = Remembered::kHas;
    const Mask same = MaskOf(part.hash[i] == now[i]);
    const uint32_t sent =
        ((part.sent[i] << 1 & ~kHas) | (part.sent[i] & kHas)) & same;
    part.sent[i] = sent | (MaskOf((sent & heard) != 0) & kHas);
    part.hash[i] = now[i];
  }
}

}  // namespace

void HashedUnits::Add(uint64_t key, const Hashes& hashes) {
  keys.push_back(key);
  rest.push_back(hashes.rest);
  name.push_back(hashes.name);
  place.push_back(hashes.place);
}

void Remembered::Heard(int64_t sent) {
  const auto world = std::ranges::find(worlds_, sent, &World::sent);
  if (world != worlds_.end()) {
    world->heard = true;
  }
}

void Remembered::Start(int64_t sent, uint32_t copy) {
  if (copy != copy_ || (!worlds_.empty() && sent <= worlds_.back().sent)) {
    worlds_.clear();
    units_ = {};
    gone_.clear();
  }
  copy_ = copy;
  sent_ = sent;
  worlds_.push_back({.sent = sent});
  if (worlds_.size() > kMostWorlds) {
    worlds_.pop_front();
  }
  heard_ = 0;
  coming_ = 0;
  int64_t newest_heard = 0;
  uint32_t bit = 1;
  for (auto world = worlds_.rbegin(); world != worlds_.rend(); ++world) {
    if (world->heard) {
      newest_heard = std::max(newest_heard, world->sent);
      heard_ |= bit;
    } else if (heard_ == 0) {
      coming_ |= bit;
    }
    bit <<= 1;
  }
  // A later ack, or the end of the history, proves that the client dropped it.
  std::erase_if(gone_, [&](const auto& unit) {
    return unit.second <= newest_heard || unit.second < worlds_.front().sent;
  });
}

void Remembered::Follow(std::span<const uint64_t> keys) {
  const std::vector<uint64_t> before = std::move(units_.keys);
  units_.keys.assign(keys.begin(), keys.end());
  std::vector<Run> runs;
  std::vector<std::size_t> fresh;
  auto old = before.begin();
  for (auto now = keys.begin(); now != keys.end() || old != before.end();) {
    if (now == keys.end() || (old != before.end() && *old < *now)) {
      const std::size_t left = old++ - before.begin();
      if (units_.went[left] != 0) {
        gone_.emplace(before[left], sent_);
      }
    } else if (old == before.end() || *now < *old) {
      fresh.push_back(now++ - keys.begin());
    } else {
      const auto [old_end, now_end] =
          std::mismatch(old, before.end(), now, keys.end());
      runs.push_back({.from = static_cast<std::size_t>(old - before.begin()),
                      .to = static_cast<std::size_t>(now - keys.begin()),
                      .size = static_cast<std::size_t>(now_end - now)});
      old = old_end;
      now = now_end;
    }
  }
  if (fresh.empty() && keys.size() == before.size()) {
    return;
  }
  std::vector<uint32_t> spare;
  std::vector<float> spare_floats;
  for (Part* part : {&units_.rest, &units_.name, &units_.place}) {
    Reorder(runs, keys.size(), spare, part->hash);
    Reorder(runs, keys.size(), spare, part->sent);
  }
  Reorder(runs, keys.size(), spare, units_.went);
  Reorder(runs, keys.size(), spare_floats, units_.priority);
  Reorder(runs, keys.size(), spare_floats, units_.place_priority);
  for (const std::size_t unit : fresh) {
    // The client may still hold one that comes back.
    units_.went[unit] = MaskOf(gone_.erase(keys[unit]) > 0);
  }
}

Remembered::Units& Remembered::Note(const HashedUnits& now) {
  Follow(now.keys);
  Compare(now.rest, heard_, units_.rest);
  Compare(now.name, heard_, units_.name);
  Compare(now.place, heard_, units_.place);
  return units_;
}

}  // namespace nanommo
