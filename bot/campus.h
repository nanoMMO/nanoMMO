#ifndef NANOMMO_BOT_CAMPUS_H_
#define NANOMMO_BOT_CAMPUS_H_

#include <cstdint>
#include <optional>

#include "bot/quests.h"
#include "content/content.h"
#include "protocol/nanommo.pb.h"

namespace nanommo {

/// In seconds: with this long left, or less, the heralds send nobody to
/// Campus Martius.
inline constexpr uint32_t kLastMarch = 60;

/// The faction the world shows the bot sworn to, which comes with its name,
/// once a second, or 0 for none.
uint32_t FactionOf(const protocol::World& seen);

/// A trip to its faction's herald, to go to Campus Martius, for a bot sworn
/// to one, in the land it's in, by its place in kLands, while Campus Martius
/// is open with over kLastMarch left: as Oath goes, to where the bot sees
/// them, or before then, to where they stand. Nothing otherwise.
std::optional<Errand> March(const Content& content, const protocol::World& seen,
                            int land);

/// The nearest player but itself the bot at x and z can see, alive, sworn to
/// a faction other than the one given, by their id, or 0 for none. A bot whose
/// own faction it doesn't know yet, 0, has no rivals.
uint32_t NearestRival(uint32_t faction, const protocol::World& seen, float x,
                      float z);

}  // namespace nanommo

#endif  // NANOMMO_BOT_CAMPUS_H_
