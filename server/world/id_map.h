#ifndef NANOMMO_SERVER_WORLD_ID_MAP_H_
#define NANOMMO_SERVER_WORLD_ID_MAP_H_

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace nanommo {

/// Units by their ids, packed in a vector in the order of their ids, which
/// keeps the loops of a step walking them in the order the ordered map gave
/// before, with ties and tests coming out the same. A unit is found by a
/// binary search over a vector of the ids alone, which stays small enough to
/// sit in the cache.
///
/// A unit added or taken away moves the ones after it, which means a reference
/// to a unit lasts until the next unit comes or goes, where a std::map kept it
/// for as long as the unit stayed. A loop over the units mustn't add or take
/// one away, and code that adds one while it holds another, as a boss calling
/// up its adds, copies what it needs first.
template <typename T>
class IdMap {
 public:
  using key_type = uint32_t;
  using mapped_type = T;
  /// The id is there to read, and changing it would put the units out of
  /// order.
  using value_type = std::pair<uint32_t, T>;
  using iterator = typename std::vector<value_type>::iterator;
  using const_iterator = typename std::vector<value_type>::const_iterator;

  IdMap() = default;
  /// The units, by their ids, in any order, where the first of an id stays,
  /// as a std::map keeps it.
  IdMap(std::initializer_list<value_type> units) {
    for (const value_type& unit : units) {
      try_emplace(unit.first, unit.second);
    }
  }

  iterator begin() { return units_.begin(); }
  iterator end() { return units_.end(); }
  const_iterator begin() const { return units_.begin(); }
  const_iterator end() const { return units_.end(); }

  std::size_t size() const { return units_.size(); }
  bool empty() const { return units_.empty(); }

  void clear() {
    ids_.clear();
    units_.clear();
  }

  iterator find(uint32_t id) {
    const std::size_t index = Lower(id);
    return Holds(index, id) ? units_.begin() + Offset(index) : units_.end();
  }
  const_iterator find(uint32_t id) const {
    const std::size_t index = Lower(id);
    return Holds(index, id) ? units_.begin() + Offset(index) : units_.end();
  }

  bool contains(uint32_t id) const { return Holds(Lower(id), id); }
  std::size_t count(uint32_t id) const { return contains(id) ? 1 : 0; }

  /// The unit, which throws std::out_of_range when there's none by the id, as
  /// std::map::at does.
  T& at(uint32_t id) {
    const std::size_t index = Lower(id);
    if (!Holds(index, id)) {
      throw std::out_of_range("IdMap::at");
    }
    return units_[index].second;
  }
  const T& at(uint32_t id) const {
    const std::size_t index = Lower(id);
    if (!Holds(index, id)) {
      throw std::out_of_range("IdMap::at");
    }
    return units_[index].second;
  }

  /// The unit by the id, made as T() when there's none.
  T& operator[](uint32_t id) { return Emplace(Lower(id), id).first->second; }

  /// Puts the unit in by the id, in place of one that was there, and says
  /// whether it's new.
  template <typename U>
  std::pair<iterator, bool> insert_or_assign(uint32_t id, U&& unit) {
    const std::size_t index = Lower(id);
    if (Holds(index, id)) {
      units_[index].second = std::forward<U>(unit);
      return {units_.begin() + Offset(index), false};
    }
    return Emplace(index, id, std::forward<U>(unit));
  }

  /// Puts a unit made of the arguments in by the id, unless one's there.
  template <typename... Args>
  std::pair<iterator, bool> try_emplace(uint32_t id, Args&&... args) {
    const std::size_t index = Lower(id);
    if (Holds(index, id)) {
      return {units_.begin() + Offset(index), false};
    }
    return Emplace(index, id, std::forward<Args>(args)...);
  }

  /// Takes the unit by the id away, and says how many went, one or none.
  std::size_t erase(uint32_t id) {
    const std::size_t index = Lower(id);
    if (!Holds(index, id)) {
      return 0;
    }
    ids_.erase(ids_.begin() + Offset(index));
    units_.erase(units_.begin() + Offset(index));
    return 1;
  }

  iterator erase(const_iterator unit) {
    const auto index = std::distance(units_.cbegin(), unit);
    ids_.erase(ids_.begin() + index);
    return units_.erase(unit);
  }

  /// Takes away the units the test holds for, which it's given as the id and
  /// the unit, and says how many went. The test sees all of them as they
  /// were before any went, so it can look others up.
  template <typename Test>
  std::size_t EraseIf(Test test) {
    std::vector<bool> going(units_.size());
    bool any = false;
    for (std::size_t i = 0; i < units_.size(); ++i) {
      going[i] = test(std::as_const(units_[i]));
      any = any || going[i];
    }
    if (!any) {
      return 0;
    }
    std::size_t kept = 0;
    for (std::size_t i = 0; i < units_.size(); ++i) {
      if (going[i]) {
        continue;
      }
      if (kept != i) {
        ids_[kept] = ids_[i];
        units_[kept] = std::move(units_[i]);
      }
      ++kept;
    }
    const std::size_t gone = units_.size() - kept;
    ids_.resize(kept);
    units_.erase(units_.begin() + Offset(kept), units_.end());
    return gone;
  }

 private:
  static std::ptrdiff_t Offset(std::size_t index) {
    return static_cast<std::ptrdiff_t>(index);
  }

  /// Where the id is, or would go, among the ids.
  std::size_t Lower(uint32_t id) const {
    return static_cast<std::size_t>(std::ranges::lower_bound(ids_, id) -
                                    ids_.begin());
  }

  bool Holds(std::size_t index, uint32_t id) const {
    return index < ids_.size() && ids_[index] == id;
  }

  template <typename... Args>
  std::pair<iterator, bool> Emplace(std::size_t index, uint32_t id,
                                    Args&&... args) {
    if (Holds(index, id)) {
      return {units_.begin() + Offset(index), false};
    }
    ids_.insert(ids_.begin() + Offset(index), id);
    const auto unit =
        units_.emplace(units_.begin() + Offset(index), std::piecewise_construct,
                       std::forward_as_tuple(id),
                       std::forward_as_tuple(std::forward<Args>(args)...));
    return {unit, true};
  }

  /// The ids, in order, apart from the units, for the binary search.
  std::vector<uint32_t> ids_;
  /// The units, by the ids at the same places.
  std::vector<value_type> units_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_ID_MAP_H_
