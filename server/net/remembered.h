#ifndef NANOMMO_SERVER_NET_REMEMBERED_H_
#define NANOMMO_SERVER_NET_REMEMBERED_H_

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <span>
#include <vector>

namespace nanommo {

/// Content hashes of the three parts of a unit that are sent independently. A
/// change that hashes alike, 1 in 4 billion, waits for the next one.
struct Hashes {
  /// Health, active skill and other combat state.
  uint32_t rest = 0;
  /// Name, appearance and other rarely changing fields.
  uint32_t name = 0;
  /// Position, yaw, storey and walk or run motion.
  uint32_t place = 0;
};

/// The hashes of the units in view, in ascending order of the keys.
struct HashedUnits {
  void Add(uint64_t key, const Hashes& hashes);

  std::vector<uint64_t> keys;
  std::vector<uint32_t> rest;
  std::vector<uint32_t> name;
  std::vector<uint32_t> place;
};

/// Yes or no for a unit, ~0 or 0. As wide as a hash and a priority, which lets
/// compilers turn a loop over the units into vector instructions.
using Mask = uint32_t;

constexpr Mask MaskOf(bool yes) { return yes ? ~Mask{0} : Mask{0}; }

/// Ack state of one client for delta compression, see Choose() in budget.h. A
/// part is resent until the client acks a snapshot with its current hash.
///
/// The state is kept in arrays with an entry for each unit in view, since a
/// server in a crowd compares a million pairs of a client and a unit per tick.
class Remembered {
 public:
  /// Snapshots in Part::sent. Parts last sent in an older one are resent.
  static constexpr std::size_t kMostWorlds = 31;
  /// Bit of Part::sent for a part that the client acked.
  static constexpr uint32_t kHas = uint32_t{1} << kMostWorlds;

  struct Part {
    /// ~0 if the client has the part of this unit as it is.
    Mask Has(std::size_t unit) const { return MaskOf(sent[unit] >= kHas); }
    /// Notes that the current snapshot carries it.
    void Send(std::size_t unit) { sent[unit] |= 1; }

    std::vector<uint32_t> hash;
    /// Snapshots that carried this hash, as bits from the current one up, and
    /// kHas.
    std::vector<uint32_t> sent;
  };

  struct Units {
    std::vector<uint64_t> keys;
    Part rest;
    Part name;
    Part place;
    /// Grow while the budget holds the update back, as in Ryzom's frontend.
    std::vector<float> priority;
    std::vector<float> place_priority;
    /// Sent whole at least once, so the client may hold a copy.
    std::vector<Mask> went;
  };

  /// The client acked the snapshot with this timestamp.
  void Heard(int64_t sent);

  void Start(int64_t sent, uint32_t copy);

  /// Call once after each Start. The state of the units in view, in the order
  /// of `now`, for the caller to note what it sends.
  Units& Note(const HashedUnits& now);

  /// Keys of the units out of view that the client may still hold, with the
  /// timestamp of the first snapshot without them.
  const std::map<uint64_t, int64_t>& gone() const { return gone_; }

  /// True if the client acked a snapshot to build a delta on.
  bool has_world() const { return heard_ != 0; }

  /// Snapshots that can still be acked, as bits of Part::sent.
  uint32_t coming() const { return coming_; }

 private:
  struct World {
    int64_t sent = 0;
    bool heard = false;
  };

  /// Reorders the units to these keys. Those missing are gone.
  void Follow(std::span<const uint64_t> keys);

  /// Of the current copy of the land, newest last. Unit ids are per copy.
  std::deque<World> worlds_;
  uint32_t copy_ = 0;
  /// Bitmasks over worlds_. coming_ is what was sent after the newest ack.
  uint32_t heard_ = 0;
  uint32_t coming_ = 0;
  int64_t sent_ = 0;
  Units units_;
  std::map<uint64_t, int64_t> gone_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_REMEMBERED_H_
