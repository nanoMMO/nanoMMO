#ifndef NANOMMO_TOOLS_BOT_QUESTS_H_
#define NANOMMO_TOOLS_BOT_QUESTS_H_

#include <cstdint>
#include <optional>

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A trip to a monster, an NPC or a herald.
struct Errand {
  enum class Kind { kHunt, kTake, kTurnIn, kSwear, kMarch };
  Kind kind = Kind::kHunt;
  float x = 0.0f;
  float z = 0.0f;
  uint32_t monster = 0;
  protocol::Quest quest;
  /// 0 until the bot sees them.
  uint32_t herald = 0;
};

/// In meters, how near a living boss draws a bot.
inline constexpr float kJoinTheFight = 60.0f;

/// `roll` picks among the monsters its quests ask for, to spread the bots out.
std::optional<Errand> NextErrand(const Content& content,
                                 const protocol::Quests& quests,
                                 const protocol::World& seen, float x, float z,
                                 uint32_t roll = 0);

/// False for one out of sight.
bool Dead(const protocol::World& seen, uint32_t monster);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_QUESTS_H_
