#ifndef NANOMMO_CLIENT_UI_HERALD_WINDOW_H_
#define NANOMMO_CLIENT_UI_HERALD_WINDOW_H_

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "client/figures/animator.h"
#include "common/content/campus.h"
#include "common/content/factions.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A herald's window in its faction's colour. Enlist asks again before you
/// swear, which is for good. Once you're sworn, another faction's herald names
/// yours, and yours sends you to Campus Martius, or says when it opens.
class HeraldWindow {
 public:
  HeraldWindow(const std::map<uint32_t, factions::Faction>& factions,
               const campus::Campus& campus)
      : factions_(factions), campus_(campus) {}

  /// The herald, by the NPC's id, and their faction, by its id.
  void Open(uint32_t npc, std::string name, uint32_t faction);

  bool open() const { return npc_.has_value(); }
  void Close();

  /// Draws the window while open, for you among the figures, with Campus
  /// Martius's time left and now in epoch seconds. Returns what to ask the
  /// herald, enlist by its id once you're sure or march, and closes.
  std::optional<protocol::Input> Build(const std::vector<Figure>& figures,
                                       const protocol::Battle& battle,
                                       int64_t now);

 private:
  const std::map<uint32_t, factions::Faction>& factions_;
  const campus::Campus& campus_;
  std::optional<uint32_t> npc_;
  std::string name_;
  uint32_t faction_ = 0;
  /// Whether Enlist was clicked, and it's asking whether you're sure.
  bool asking_ = false;
};

/// The time of day, in UTC, of a moment in seconds since the epoch, as 19:00.
std::string Clock(int64_t unix_seconds);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_HERALD_WINDOW_H_
