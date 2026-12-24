#include "server/net/drop_news.h"

#include <cstdint>
#include <optional>
#include <span>

namespace nanommo {

std::optional<protocol::Drops> DropNews(const World& land, uint32_t copy,
                                        Cell cell,
                                        std::span<const DropChange> changes,
                                        std::optional<DropsTold>& told) {
  const bool fresh = !told || told->copy != copy;
  if (!fresh && told->cell == cell && changes.empty()) {
    return std::nullopt;
  }
  protocol::Drops news;
  news.set_fresh(fresh);
  if (fresh || told->cell != cell) {
    for (const auto& [id, dropped] : land.bags().drops().all()) {
      const Cell at = CellOf(dropped.at.x, dropped.at.z);
      const bool had = !fresh && Near(told->cell, at);
      if (Near(cell, at) && !had) {
        *news.add_items() = land.bags().Shown(id, dropped);
      } else if (!Near(cell, at) && had) {
        news.add_gone(id);
      }
    }
  }
  for (const DropChange& change : changes) {
    const Cell at = CellOf(change.at.x, change.at.z);
    if (fresh || !Near(told->cell, at)) {
      continue;
    }
    const Dropped* dropped = land.bags().drops().Find(change.id);
    if (dropped == nullptr && change.taker != 0 && Near(cell, at)) {
      news.add_taken(change.id);
      news.add_takers(change.taker);
    } else if (dropped == nullptr) {
      news.add_gone(change.id);
    } else if (Near(cell, at)) {
      *news.add_items() = land.bags().Shown(change.id, *dropped);
    }
  }
  told = {.copy = copy, .cell = cell};
  if (!fresh && news.items().empty() && news.taken().empty() &&
      news.gone().empty()) {
    return std::nullopt;
  }
  return news;
}

}  // namespace nanommo
