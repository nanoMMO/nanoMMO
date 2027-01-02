#ifndef NANOMMO_CLIENT_UI_POTION_SLOT_H_
#define NANOMMO_CLIENT_UI_POTION_SLOT_H_

#include <optional>

#include "client/platform/touch.h"
#include "common/content/items.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// The healing potion that Action::kDrink would take at `missing` health, with
/// the count of all the stacks. The server may pick another one, since it
/// knows which ones have cooled down.
std::optional<items::Stack> PotionShown(const ItemTable& items,
                                        const protocol::Inventory& carried,
                                        int missing);

/// To the right of the hotbar, on the line of the first row. Empty without a
/// potion. True on a click.
bool BuildPotionSlot(const ItemTable& items,
                     const std::optional<items::Stack>& potion,
                     const Box& hotbar);

void DrawPotionDisc(const items::Stack& potion, const Circle& disc, bool held);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_POTION_SLOT_H_
