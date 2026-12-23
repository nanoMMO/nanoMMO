#ifndef NANOMMO_SERVER_NET_DROP_NEWS_H_
#define NANOMMO_SERVER_NET_DROP_NEWS_H_

#include <cstdint>
#include <optional>
#include <span>

#include "common/protocol/nanommo.pb.h"
#include "server/net/interest.h"
#include "server/world/drops.h"
#include "server/world/world.h"

namespace nanommo {

/// Where a client was when it was last told of the drops. It has those of the
/// cells near that cell.
struct DropsTold {
  uint32_t copy = 0;
  Cell cell;
};

/// Brings a client in `cell` up to date. nullopt if it is already.
std::optional<protocol::Drops> DropNews(const World& land, uint32_t copy,
                                        Cell cell,
                                        std::span<const DropChange> changes,
                                        std::optional<DropsTold>& told);

}  // namespace nanommo

#endif  // NANOMMO_SERVER_NET_DROP_NEWS_H_
