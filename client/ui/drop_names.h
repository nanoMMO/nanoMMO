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

/// Such as "2 Bones" or "5 aurei".
std::string NameOfDrop(const LyingDrop& drop, const ItemTable& items);

/// Moves the boxes up until none overlaps, the lowest first.
void SpreadUp(std::vector<Box>& boxes, float gap);

/// Over the player's drops within a few meters and the one pointed at. `alpha`
/// is for all of them, [0, 1].
void DrawDropNames(const std::vector<LyingDrop>& drops,
                   const DropModels& models, const Camera3D& camera,
                   Vector3 here, std::optional<uint32_t> pointed,
                   const ItemTable& items, float alpha);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_DROP_NAMES_H_
