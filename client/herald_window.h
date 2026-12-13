#ifndef NANOMMO_CLIENT_HERALD_WINDOW_H_
#define NANOMMO_CLIENT_HERALD_WINDOW_H_

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "client/animator.h"
#include "common/content/campus.h"
#include "common/content/factions.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A herald's window, which opens when the player clicks one: the herald's
/// faction, in its colour, and Enlist, while you're sworn to none, which asks
/// once more before you swear, as it's for good. Once you're sworn to another,
/// it says to which, and to theirs, it sends you to Campus Martius, while it's
/// open, or says when it opens.
class HeraldWindow {
 public:
  HeraldWindow(std::map<uint32_t, factions::Faction> factions,
               campus::Campus campus)
      : factions_(std::move(factions)), campus_(std::move(campus)) {}

  /// The herald, by the NPC's id, and their faction, by its id.
  void Open(uint32_t npc, std::string name, uint32_t faction);

  bool open() const { return npc_.has_value(); }
  void Close();

  /// Draws the window, while it's open, for you, among the figures, with
  /// Campus Martius's time left from the battle in your world, and now, in
  /// seconds since the epoch. Returns what to ask the herald, and closes: to
  /// swear, once you've said you're sure, by the herald's id in enlist, or to
  /// go to Campus Martius, in march.
  std::optional<protocol::Input> Build(const std::vector<Figure>& figures,
                                       const protocol::Battle& battle,
                                       int64_t now);

 private:
  std::map<uint32_t, factions::Faction> factions_;
  campus::Campus campus_;
  std::optional<uint32_t> npc_;
  std::string name_;
  uint32_t faction_ = 0;
  /// Whether Enlist was clicked, and it's asking whether you're sure.
  bool asking_ = false;
};

/// The time of day, in UTC, of a moment in seconds since the epoch, as 19:00.
std::string Clock(int64_t unix_seconds);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_HERALD_WINDOW_H_
