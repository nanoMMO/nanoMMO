#ifndef NANOMMO_SERVER_NET_REMEMBERED_H_
#define NANOMMO_SERVER_NET_REMEMBERED_H_

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

namespace nanommo {

/// Content hashes of the three parts of a unit that are sent independently.
struct Hashes {
  /// Health, active skill and other combat state.
  std::size_t rest = 0;
  /// Name, appearance and other rarely changing fields.
  std::size_t name = 0;
  /// Position, yaw, storey and walk or run motion.
  std::size_t place = 0;
};

/// Ack state of one client for delta compression, see Choose() in budget.h. A
/// part is resent until the client acks a snapshot with its current hash.
class Remembered {
 public:
  /// Bits in Part::sent. Parts last sent in an older snapshot are resent.
  static constexpr std::size_t kMostWorlds = 32;

  struct Part {
    std::size_t hash = 0;
    /// Snapshots that carried this hash. Bit 0 is the current one.
    uint32_t sent = 0;
    /// Acked by the client.
    bool has = false;
  };

  struct Unit {
    uint64_t key = 0;
    Part rest;
    Part name;
    Part place;
    /// Timestamp of the first snapshot without the unit, 0 while in view.
    int64_t gone = 0;
    /// Grow while the budget holds the update back, as in Ryzom's frontend.
    float priority = 0.0f;
    float place_priority = 0.0f;
    /// Sent whole at least once, so the client may hold a copy.
    bool went = false;
  };

  /// The client acked the snapshot with this timestamp.
  void Heard(int64_t sent);

  void Start(int64_t sent, uint32_t copy);

  /// Keys must ascend. References stay valid until the next Start.
  Unit& Note(uint64_t key, const Hashes& hashes);

  /// Call after the last Note. Units out of view that the client may still
  /// hold.
  const std::vector<uint64_t>& Gone();

  /// True if the client acked a snapshot to build a delta on.
  bool has_world() const { return heard_ != 0; }

  /// Sent in a snapshot that can still be acked.
  bool OnItsWay(const Part& part) const { return (part.sent & coming_) != 0; }

  static void Send(Part& part) { part.sent |= 1; }

 private:
  struct World {
    int64_t sent = 0;
    bool heard = false;
  };

  /// Marks the known units before key as gone.
  void PassUntil(uint64_t key);
  /// True if the client may still hold a unit that is out of view.
  bool Lingers(const Unit& unit) const;

  /// Of the current copy of the land, newest last. Unit ids are per copy.
  std::deque<World> worlds_;
  uint32_t copy_ = 0;
  /// Bitmasks over worlds_. coming_ is what was sent after the newest ack.
  uint32_t heard_ = 0;
  uint32_t coming_ = 0;
  int64_t newest_heard_ = 0;
  int64_t sent_ = 0;
  /// Sorted by key. New units collect in new_ and are merged at the next Start.
  std::vector<Unit> units_;
  std::deque<Unit> new_;
  std::size_t passed_ = 0;
  std::vector<uint64_t> gone_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_REMEMBERED_H_
