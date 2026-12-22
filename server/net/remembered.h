#ifndef NANOMMO_SERVER_NET_REMEMBERED_H_
#define NANOMMO_SERVER_NET_REMEMBERED_H_

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

namespace nanommo {

/// A unit's three parts, which go to a client apart, as it lacks them.
struct Hashes {
  /// Its health, its skill and what else changes in a fight.
  std::size_t rest = 0;
  /// Its name, its looks and what else rarely changes.
  std::size_t name = 0;
  /// With the way it faces, and whether it stands, walks or runs.
  std::size_t place = 0;
};

/// What a client was sent and has, to leave out of its next worlds.
class Remembered {
 public:
  /// As many as a mask has bits. What went in one further back goes again.
  static constexpr std::size_t kMostWorlds = 32;

  struct Part {
    std::size_t hash = 0;
    /// The worlds it went in as it is, this one in the lowest bit.
    uint32_t sent = 0;
    /// Whether the client has it as it is.
    bool has = false;
  };

  struct Unit {
    uint64_t key = 0;
    Part rest;
    Part name;
    Part place;
    /// The first world since it was last in view, or 0 while it is.
    int64_t gone = 0;
    /// Go up while the rest and the place wait, faster the nearer it is, as in
    /// Ryzom's frontend.
    float priority = 0.0f;
    float place_priority = 0.0f;
    /// Whether it has gone whole, so that the client may have one of it.
    bool went = false;
  };

  /// The client has the world sent then, with all its parts.
  void Heard(int64_t sent);

  void Start(int64_t sent, uint32_t copy);

  /// For those in view, with their keys going up. They stay put until the next
  /// Start.
  Unit& Note(uint64_t key, const Hashes& hashes);

  /// After the last Note, the keys of those the client may still have that
  /// aren't in view.
  const std::vector<uint64_t>& Gone();

  /// Whether the client has a world from here to tell changes from.
  bool has_world() const { return heard_ != 0; }

  /// Whether it went in a world that the client can still say it has.
  bool OnItsWay(const Part& part) const { return (part.sent & coming_) != 0; }

  static void Send(Part& part) { part.sent |= 1; }

 private:
  struct World {
    int64_t sent = 0;
    bool heard = false;
  };

  /// Moves on to the first unit from `key` up, as those before it are gone.
  void PassUntil(uint64_t key);
  /// Whether the client may have it, though it isn't in view.
  bool Lingers(const Unit& unit) const;

  /// In this copy of the land, as ids are a copy's own. The newest is last.
  std::deque<World> worlds_;
  uint32_t copy_ = 0;
  /// The worlds the client has, and those after the newest of them.
  uint32_t heard_ = 0;
  uint32_t coming_ = 0;
  int64_t newest_heard_ = 0;
  int64_t sent_ = 0;
  /// By their keys. The new ones wait apart until the next world, as few come.
  std::vector<Unit> units_;
  std::deque<Unit> new_;
  std::size_t passed_ = 0;
  std::vector<uint64_t> gone_;
};

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_REMEMBERED_H_
