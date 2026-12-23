#ifndef NANOMMO_SERVER_WORLD_DROPS_H_
#define NANOMMO_SERVER_WORLD_DROPS_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

#include "common/content/items.h"
#include "common/terrain/coordinate.h"

namespace nanommo {

/// Items or gold on the ground of a land.
struct Dropped {
  /// Without an item for gold.
  items::Stack stack;
  uint32_t gold = 0;
  Position at;
  /// Player id, or 0 for anybody.
  uint32_t owner = 0;
  /// Id and kind of the monster that dropped it, or 0.
  uint32_t monster = 0;
  uint32_t kind = 0;
  std::chrono::nanoseconds fell{0};
  std::chrono::nanoseconds expires{0};
  /// Player id of who threw it away, until their bag without it is saved.
  uint32_t unsaved = 0;
};

/// A drop that is new, has a smaller count or is gone.
struct DropChange {
  uint32_t id = 0;
  Position at;
  /// Player id, or 0 if it wasn't taken.
  uint32_t taker = 0;
};

/// The drops of a land. They aren't saved, so a restart loses them.
///
/// ```
///  monster dies ---------------> Add --> all() --Take--> bag --> save
///  bag --DropItem--> Add, unsaved --Saved(thrower)--^
///                       |
///                       +--Lost(thrower)--> erased, still in the saved bag
/// ```
class Drops {
 public:
  /// Beyond this, the oldest goes.
  static constexpr std::size_t kMost = 500;

  uint32_t Add(Dropped dropped);

  /// nullptr if there is none.
  const Dropped* Find(uint32_t id) const;

  void Take(uint32_t id, uint32_t taker);

  void Leave(uint32_t id, uint32_t count);
  void LeaveGold(uint32_t id, uint32_t gold);

  /// Erases what has expired.
  void Step(std::chrono::nanoseconds clock);

  void Saved(uint32_t thrower);
  void Lost(uint32_t thrower);

  const std::map<uint32_t, Dropped>& all() const { return drops_; }

  /// The last change of each drop since the last call.
  std::vector<DropChange> TakeChanges();

 private:
  void Erase(std::map<uint32_t, Dropped>::iterator drop, uint32_t taker = 0);
  void Changed(uint32_t id, const Dropped& dropped, uint32_t taker = 0);

  /// Ids rise, so the first is the oldest.
  std::map<uint32_t, Dropped> drops_;
  uint32_t next_ = 1;
  std::multimap<uint32_t, uint32_t> unsaved_;
  std::map<uint32_t, DropChange> changes_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_WORLD_DROPS_H_
