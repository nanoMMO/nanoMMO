#ifndef NANOMMO_TOOLS_BOT_QUESTS_H_
#define NANOMMO_TOOLS_BOT_QUESTS_H_

#include <cstdint>
#include <optional>

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// A trip a bot makes for its quests: to a monster a quest asks for, to hit
/// it, or to an NPC, to take a quest or turn one in. Or to a herald, to swear
/// to their faction, or to go to Campus Martius with them.
struct Errand {
  enum class Kind { kHunt, kTake, kTurnIn, kSwear, kMarch };
  Kind kind = Kind::kHunt;
  float x = 0.0f;
  float z = 0.0f;
  /// The monster a hunt goes after, by its id, so that the bot can tell once
  /// it's dead.
  uint32_t monster = 0;
  /// Who to, and which quest, for a quest.
  protocol::Quest quest;
  /// The herald to swear at, or to march with, by the NPC's id, or 0 on the
  /// way to where they stand, before the bot sees them.
  uint32_t herald = 0;
};

/// How near a living boss has to be for a bot to join its fight, in metres:
/// from the middle of its land, the Bone Colossus is.
inline constexpr float kJoinTheFight = 60.0f;

/// A bot's next errand from what it sees, the nearest boss within kJoinTheFight
/// as players flock to one, or for its quests, a turn-in, a monster one asks
/// for, or a new quest from an NPC here. std::nullopt with none of these.
/// `roll` picks among the monsters its quests ask for, nearest first, so bots
/// spread over the land in place of all going to the nearest.
std::optional<Errand> NextErrand(const Content& content,
                                 const protocol::Quests& quests,
                                 const protocol::World& seen, float x, float z,
                                 uint32_t roll = 0);

/// Whether the world shows the monster dead, by its id. One the world doesn't
/// have isn't, as it may be out of sight.
bool Dead(const protocol::World& seen, uint32_t monster);

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_QUESTS_H_
