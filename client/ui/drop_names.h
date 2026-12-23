#ifndef NANOMMO_CLIENT_UI_DROP_NAMES_H_
#define NANOMMO_CLIENT_UI_DROP_NAMES_H_

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/figures/drop_models.h"
#include "client/figures/lying_drops.h"
#include "client/ui/layout.h"
#include "common/content/items.h"

namespace nanommo {

/// Such as "2 Bones" or "5 gold".
std::string NameOfDrop(const LyingDrop& drop, const ItemTable& items);

/// The names of what they hold, with equal items and gold added up. Those past
/// `most` are counted in the last entry.
std::vector<std::string> SumDrops(const std::vector<LyingDrop>& drops,
                                  const ItemTable& items, int most);

/// Moves the boxes up until none overlaps, the lowest first.
void SpreadUp(std::vector<Box>& boxes, float gap);

/// Over the player's drops within a few meters and the one pointed at.
void DrawDropNames(const std::vector<LyingDrop>& drops,
                   const DropModels& models, const Camera3D& camera,
                   Vector3 here, std::optional<uint32_t> pointed,
                   const ItemTable& items);

/// The key and what it takes, with its lower edge at `under`. True when it is
/// clicked or tapped. Draws nothing if `reached` is empty.
bool DrawPickUp(const std::vector<LyingDrop>& reached, const ItemTable& items,
                Vector2 under, bool touch);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_DROP_NAMES_H_
