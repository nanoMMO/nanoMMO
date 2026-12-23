#include "client/net/strolls.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>

#include "common/protocol/positions.h"

namespace nanommo {

namespace {

// Share of a gap left after a second is e to the minus this.
constexpr float kEases = 4.0f;

bool SameLeg(const protocol::Npc& a, const protocol::Npc& b) {
  return a.x_cm() == b.x_cm() && a.z_cm() == b.z_cm() &&
         a.to_x_cm() == b.to_x_cm() && a.to_z_cm() == b.to_z_cm() &&
         a.arrives_in() == b.arrives_in() && a.storey() == b.storey();
}

}  // namespace

void Strolls::Show(protocol::World& world, double now) {
  std::set<uint32_t> here;
  for (protocol::Npc& npc : *world.mutable_npcs()) {
    here.insert(npc.id());
    const float x = Metres(npc.x_cm());
    const float z = Metres(npc.z_cm());
    const auto [found, fresh] = legs_.try_emplace(npc.id());
    Leg& leg = found->second;
    if (fresh || !SameLeg(leg.entry, npc)) {
      const float gap = std::hypot(leg.x - x, leg.z - z);
      const bool jumps =
          fresh || gap > kMostGap || leg.entry.storey() != npc.storey();
      leg.off_x = jumps ? 0.0f : leg.x - x;
      leg.off_z = jumps ? 0.0f : leg.z - z;
      leg.entry = npc;
      leg.since = now;
      leg.drawn_at = now;
    }
    const double lasts = npc.arrives_in() / 1000.0;
    const double into = now - leg.since;
    const float share =
        lasts > 0.0 ? static_cast<float>(std::clamp(into / lasts, 0.0, 1.0))
                    : 0.0f;
    const float keeps =
        std::exp(-kEases * static_cast<float>(now - leg.drawn_at));
    leg.off_x *= keeps;
    leg.off_z *= keeps;
    leg.drawn_at = now;
    leg.x = x + share * Metres(npc.to_x_cm()) + leg.off_x;
    leg.z = z + share * Metres(npc.to_z_cm()) + leg.off_z;
    npc.set_drawn_x(leg.x);
    npc.set_drawn_z(leg.z);
    if (into > lasts + kGrace) {
      npc.clear_arrives_in();
    }
  }
  std::erase_if(legs_,
                [&](const auto& leg) { return !here.contains(leg.first); });
}

}  // namespace nanommo
