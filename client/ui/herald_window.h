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

/// Where you swear to a herald's faction, for good, or go to its fight.
class HeraldWindow {
 public:
  HeraldWindow(const std::map<uint32_t, factions::Faction>& factions,
               const campus::Campus& campus)
      : factions_(factions), campus_(campus) {}

  void Open(uint32_t npc, std::string name, uint32_t faction);

  bool open() const { return npc_.has_value(); }
  void Close();

  /// Returns what to ask the herald. now is in seconds since the epoch.
  std::optional<protocol::Input> Build(const std::vector<Figure>& figures,
                                       const protocol::Battle& battle,
                                       int64_t now);

 private:
  const std::map<uint32_t, factions::Faction>& factions_;
  const campus::Campus& campus_;
  std::optional<uint32_t> npc_;
  std::string name_;
  uint32_t faction_ = 0;
  bool asking_ = false;
};

/// The time in UTC, such as 19:00.
std::string Clock(int64_t unix_seconds);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_HERALD_WINDOW_H_
