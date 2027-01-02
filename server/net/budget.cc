#include "server/net/budget.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "tracy/Tracy.hpp"

#include "common/protocol/nanommo.pb.h"

namespace nanommo {

namespace {

// Null if the unit isn't in view.
Mask* Find(const InView& view, uint64_t key, std::vector<Mask>& units) {
  const std::vector<uint64_t>& keys = view.hashed.keys;
  const auto unit = std::ranges::lower_bound(keys, key);
  return unit != keys.end() && *unit == key ? &units[unit - keys.begin()]
                                            : nullptr;
}

// Takes both values, where `if_so ? a[i] : b[i]` would choose between two
// addresses, which isn't vectorized.
template <typename Value>
Value Select(bool if_so, Value yes, Value no) {
  return if_so ? yes : no;
}

// The value, or 0 outside of the mask.
float Masked(float value, Mask mask) {
  return std::bit_cast<float>(std::bit_cast<uint32_t>(value) & mask);
}

uint32_t Count(std::span<const Mask> units) {
  uint32_t count = 0;
  for (const Mask unit : units) {
    count += unit & 1;
  }
  return count;
}

void KeepThoseIn(std::span<const Mask> those, std::vector<Mask>& units) {
  for (std::size_t i = 0; i < units.size(); ++i) {
    units[i] &= those[i];
  }
}

// Indices of the units in the mask. Without a branch, which a crowd would make
// a coin toss for each unit.
void Gather(std::span<const Mask> units, std::vector<uint32_t>& found) {
  found.resize(units.size());
  std::size_t count = 0;
  for (uint32_t i = 0; i < units.size(); ++i) {
    found[count] = i;
    count += units[i] & 1;
  }
  found.resize(count);
}

// Units that the client lacks this part of. One in flight waits for the ack,
// but for those in `now`.
void FindLacking(const Remembered::Part& part, uint32_t coming,
                 std::span<const Mask> now, std::vector<Mask>& lacking) {
  lacking.resize(now.size());
  for (std::size_t i = 0; i < now.size(); ++i) {
    lacking[i] = ~part.Has(i) & (now[i] | MaskOf((part.sent[i] & coming) == 0));
  }
}

// Raises the priorities of the units that are owed something outside of the
// fight. The queue has them, and 0 for the others.
void Wait(std::span<const Mask> owed, std::span<const Mask> fight,
          std::span<const float> growth, std::vector<float>& priorities,
          std::vector<float>& queue) {
  queue.resize(owed.size());
  for (std::size_t i = 0; i < queue.size(); ++i) {
    queue[i] = Masked(priorities[i] + growth[i], owed[i] & ~fight[i]);
  }
  for (std::size_t i = 0; i < queue.size(); ++i) {
    priorities[i] = Select(queue[i] > 0.0f, queue[i], priorities[i]);
  }
}

uint32_t CountAbove(std::span<const float> queue, float bar) {
  uint32_t count = 0;
  for (const float priority : queue) {
    count += priority > bar ? 1 : 0;
  }
  return count;
}

// How high a priority has to be for a unit to go.
struct Bar {
  // Those above it go.
  float priority = 0.0f;
  // How many of those equal to it go too.
  std::size_t ties = 0;
};

// Lets the `room` highest pass. Searches over the bits of a float, which sort
// as the numbers do, with about ten counts of those above, where nth_element
// mispredicts a branch for about half of the units.
Bar BarFor(std::span<const float> queue, std::size_t room) {
  const std::size_t waiting = CountAbove(queue, 0.0f);
  if (waiting <= room) {
    return {};
  }
  // A queue has zeros, which wrap around to the highest number here.
  uint32_t below = std::numeric_limits<uint32_t>::max();
  uint32_t most = 0;
  for (const float priority : queue) {
    const auto bits = std::bit_cast<uint32_t>(priority);
    below = std::min(below, bits - 1);
    most = std::max(most, bits);
  }
  // More than `room` are above `low`, and `passing` are above `high`.
  auto low = static_cast<int32_t>(below);
  auto high = static_cast<int32_t>(most);
  std::size_t over = waiting;
  std::size_t passing = 0;
  for (bool bisect = false; high - low > 1 && passing < room;
       bisect = !bisect) {
    // Every other guess takes the counts to fall evenly between the two, and
    // the others bound the number of steps.
    const double share = bisect ? 0.5
                                : static_cast<double>(over - room) /
                                      static_cast<double>(over - passing);
    const int32_t guess = std::clamp(
        low + static_cast<int32_t>(share * (high - low)), low + 1, high - 1);
    const std::size_t count = CountAbove(queue, std::bit_cast<float>(guess));
    if (count > room) {
      low = guess;
      over = count;
    } else {
      high = guess;
      passing = count;
    }
  }
  return {.priority = std::bit_cast<float>(high), .ties = room - passing};
}

constexpr Chooser::ListFields kStill = {
    protocol::World::kStillPlayersFieldNumber,
    protocol::World::kStillMonstersFieldNumber};
constexpr Chooser::ListFields kHeld = {
    protocol::World::kHeldPlayersFieldNumber,
    protocol::World::kHeldMonstersFieldNumber};
constexpr Chooser::ListFields kGone = {
    protocol::World::kGonePlayersFieldNumber,
    protocol::World::kGoneMonstersFieldNumber};
constexpr Chooser::ListFields kMoved = {
    protocol::World::kMovedPlayersFieldNumber,
    protocol::World::kMovedMonstersFieldNumber};

// Ids in pieces that fit in datagrams.
void AddIds(uint32_t field, std::span<const uint32_t> ids,
            std::vector<std::string>& lists) {
  while (!ids.empty()) {
    const std::size_t size = std::min(ids.size(), kMostIds);
    lists.push_back(PackIds(field, ids.first(size)));
    ids = ids.subspan(size);
  }
}

void AddMoved(uint32_t field, const InView& view,
              std::span<const uint32_t> units, Origin origin,
              std::vector<std::string>& lists) {
  std::array<MovedUnit, kMostMoved> moved;
  while (!units.empty()) {
    const std::size_t size = std::min(units.size(), kMostMoved);
    for (std::size_t i = 0; i < size; ++i) {
      const uint32_t unit = units[i];
      moved[i] = {.id = static_cast<uint32_t>(view.hashed.keys[unit]),
                  .x_cm = view.x[unit],
                  .z_cm = view.z[unit],
                  .gait = view.gait[unit]};
    }
    lists.push_back(PackMoved(field, std::span(moved).first(size), origin));
    units = units.subspan(size);
  }
}

void AddGone(const Remembered& remembered, std::vector<std::string>& lists) {
  std::array<std::vector<uint32_t>, 2> ids;
  for (const auto& [key, since] : remembered.gone()) {
    ids[key >= kMonsterKeys ? 1 : 0].push_back(static_cast<uint32_t>(key));
  }
  AddIds(kGone.players, ids[0], lists);
  AddIds(kGone.monsters, ids[1], lists);
}

}  // namespace

float Growth(float distance) {
  return 10000.0f / std::max(distance * 1000.0f, 100.0f);
}

Chosen Chooser::Choose(Remembered& remembered, const InView& view, uint32_t you,
                       const Player& player, Origin origin, std::size_t budget,
                       bool changes, Tally& tally) {
  Remembered::Units& known = remembered.Note(view.hashed);
  FindFight(view, you, player);
  FindOwed(view, you, remembered, known, changes);
  Wait(whole_, fight_, growth_, known.priority, whole_queue_);
  Wait(place_, fight_, growth_, known.place_priority, place_queue_);
  Fit(budget);

  Chosen chosen{.changes = changes && remembered.has_world()};
  Gather(moved_, indices_);
  const std::size_t moved = indices_.size();
  const auto monsters = std::ranges::lower_bound(indices_, view.monsters);
  AddMoved(kMoved.players, view, {indices_.begin(), monsters}, origin,
           chosen.lists);
  AddMoved(kMoved.monsters, view, {monsters, indices_.end()}, origin,
           chosen.lists);
  for (const uint32_t unit : indices_) {
    known.place.Send(unit);
    known.place_priority[unit] = 0.0f;
  }
  ListOthers(view, you, known, chosen);
  if (chosen.changes) {
    AddGone(remembered, chosen.lists);
  }

  Gather(goes_whole_, indices_);
  chosen.pieces.reserve(chosen.lists.size() + indices_.size());
  for (const std::string& list : chosen.lists) {
    chosen.pieces.push_back({.bytes = list});
  }
  for (const uint32_t unit : indices_) {
    const bool named = name_[unit] != 0;
    chosen.pieces.push_back(view.units[unit]->Whole(named));
    known.rest.Send(unit);
    known.place.Send(unit);
    if (named) {
      known.name.Send(unit);
    }
    known.priority[unit] = known.place_priority[unit] = 0.0f;
    known.went[unit] = MaskOf(true);
  }
  const std::size_t held = Count(late_);
  tally.whole += indices_.size();
  tally.moved += moved;
  tally.held += held;
  tally.still += view.units.size() - indices_.size() - moved - held;
  return chosen;
}

void Chooser::FindFight(const InView& view, uint32_t you,
                        const Player& player) {
  const std::size_t size = view.units.size();
  const int32_t x = At(player).x.centimetres();
  const int32_t z = At(player).z.centimetres();
  distances_.resize(size);
  for (std::size_t i = 0; i < size; ++i) {
    const auto dx = static_cast<float>(view.x[i] - x);
    const auto dz = static_cast<float>(view.z[i] - z);
    distances_[i] = 0.01f * std::sqrt(dx * dx + dz * dz);
  }
  growth_.resize(size);
  for (std::size_t i = 0; i < size; ++i) {
    growth_[i] = Growth(distances_[i]);
  }
  fight_.resize(size);
  for (std::size_t i = 0; i < size; ++i) {
    fight_[i] =
        MaskOf(view.after[i] == you) | MaskOf(distances_[i] <= view.reach[i]);
  }
  for (const uint64_t key : {uint64_t{you}, uint64_t{player.target_player},
                             kMonsterKeys + player.target}) {
    if (Mask* const unit = Find(view, key, fight_); unit != nullptr) {
      *unit = MaskOf(true);
    }
  }
}

void Chooser::FindOwed(const InView& view, uint32_t you,
                       const Remembered& remembered,
                       const Remembered::Units& known, bool changes) {
  const std::size_t size = view.units.size();
  // Older clients tell about the newest snapshot alone, and take whole pieces.
  const Mask older = MaskOf(!changes);
  scratch_.resize(size);
  for (std::size_t i = 0; i < size; ++i) {
    scratch_[i] = fight_[i] | older;
  }
  FindLacking(known.name, remembered.coming(), scratch_, name_);
  FindLacking(known.rest, remembered.coming(), scratch_, whole_);
  for (std::size_t i = 0; i < size; ++i) {
    whole_[i] |= name_[i] | (~known.place.Has(i) & older);
  }
  // Positions are small and repeat until acked.
  place_.resize(size);
  for (std::size_t i = 0; i < size; ++i) {
    place_[i] = known.went[i] & ~known.place.Has(i) & ~older;
  }
  // The player's part of the snapshot carries the player's combat state.
  if (Mask* const own = Find(view, you, whole_); own != nullptr) {
    *own = *Find(view, you, name_);
    *Find(view, you, place_) = 0;
  }
  sizes_.resize(size);
  for (std::size_t i = 0; i < size; ++i) {
    sizes_[i] = Select(name_[i] != 0, view.named_size[i], view.size[i]);
  }
}

std::size_t Chooser::BytesOf(std::span<const Mask> wholes) const {
  uint32_t bytes = 0;
  for (std::size_t i = 0; i < wholes.size(); ++i) {
    bytes += sizes_[i] & wholes[i];
  }
  return bytes;
}

void Chooser::Fit(std::size_t budget) {
  goes_whole_ = whole_;
  moved_ = place_;
  for (std::size_t i = 0; i < moved_.size(); ++i) {
    moved_[i] &= ~whole_[i];
  }
  const std::size_t owed = BytesOf(whole_);
  if (owed + kMovedSize * Count(moved_) <= budget) {
    return;
  }
  ZoneScopedN("budget");
  KeepThoseIn(fight_, goes_whole_);
  KeepThoseIn(fight_, moved_);
  const std::size_t urgent = BytesOf(goes_whole_);
  const std::size_t fight = urgent + kMovedSize * Count(moved_);
  // Positions get at least 3/4 of the room, whole pieces what remains.
  const std::size_t left = budget - std::min(budget, fight);
  const std::size_t room =
      (left - std::min(left / 4, owed - urgent) + kMovedSize - 1) / kMovedSize;
  const std::size_t bytes = fight + kMovedSize * FitPlaces(room);
  FitWholes(budget - std::min(budget, bytes));
}

std::size_t Chooser::FitPlaces(std::size_t room) {
  const Bar bar = BarFor(place_queue_, room);
  for (std::size_t i = 0; i < place_queue_.size(); ++i) {
    moved_[i] |= MaskOf(place_queue_[i] > bar.priority);
  }
  std::size_t ties = bar.ties;
  for (std::size_t i = 0; i < place_queue_.size() && ties > 0; ++i) {
    if (place_queue_[i] == bar.priority) {
      moved_[i] = MaskOf(true);
      --ties;
    }
  }
  return std::min<std::size_t>(room, CountAbove(place_queue_, 0.0f));
}

void Chooser::FitWholes(std::size_t room) {
  // Hundreds can wait, and about twenty go. The heap is for more than could
  // fit, which is a few dozen.
  const Bar bar = BarFor(whole_queue_, room / kPlacedSize + 1);
  for (std::size_t i = 0; i < whole_queue_.size(); ++i) {
    scratch_[i] = MaskOf(whole_queue_[i] > 0.0f) &
                  MaskOf(whole_queue_[i] >= bar.priority);
  }
  Gather(scratch_, indices_);
  const auto later = [this](uint32_t left, uint32_t right) {
    return whole_queue_[left] < whole_queue_[right];
  };
  std::ranges::make_heap(indices_, later);
  for (std::size_t spent = 0; spent < room && !indices_.empty();) {
    std::ranges::pop_heap(indices_, later);
    const uint32_t unit = indices_.back();
    indices_.pop_back();
    spent += sizes_[unit] - (kMovedSize & moved_[unit]);
    goes_whole_[unit] = MaskOf(true);
    moved_[unit] = 0;
  }
}

void Chooser::ListOthers(const InView& view, uint32_t you,
                         const Remembered::Units& known, Chosen& chosen) {
  const std::size_t size = view.units.size();
  // The client has some of those held back as they are, but for the name.
  late_.resize(size);
  for (std::size_t i = 0; i < size; ++i) {
    late_[i] = (whole_[i] | place_[i]) & ~goes_whole_[i] & ~moved_[i] &
               ~(known.place.Has(i) & known.rest.Has(i));
  }
  // A unit never sent would be matched to one of another copy.
  const Mask full = MaskOf(!chosen.changes);
  for (std::size_t i = 0; i < size; ++i) {
    scratch_[i] = late_[i] & known.went[i] & (full | ~known.place.Has(i));
  }
  List(kHeld, view, chosen.lists);
  if (chosen.changes) {
    return;
  }
  for (std::size_t i = 0; i < size; ++i) {
    scratch_[i] = ~(late_[i] | goes_whole_[i] | moved_[i]);
  }
  if (Mask* const own = Find(view, you, scratch_); own != nullptr) {
    *own = 0;
  }
  List(kStill, view, chosen.lists);
}

void Chooser::List(ListFields fields, const InView& view,
                   std::vector<std::string>& lists) {
  Gather(scratch_, indices_);
  const std::size_t players =
      std::ranges::lower_bound(indices_, view.monsters) - indices_.begin();
  for (uint32_t& unit : indices_) {
    unit = static_cast<uint32_t>(view.hashed.keys[unit]);
  }
  AddIds(fields.players, std::span(indices_).first(players), lists);
  AddIds(fields.monsters, std::span(indices_).subspan(players), lists);
}

}  // namespace nanommo
