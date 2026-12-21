#ifndef NANOMMO_CLIENT_FIGURES_ANIMATOR_H_
#define NANOMMO_CLIENT_FIGURES_ANIMATOR_H_

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <numbers>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <raylib.h>

#include "common/content/content.h"
#include "common/content/figures.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

struct Figure {
  uint32_t id = 0;
  std::string name;
  /// A player's guild, by its name, or empty.
  std::string guild;
  /// A player's faction, the one an NPC is the herald of, or the one a
  /// guardian in Campus Martius fights for, by its id in the factions file,
  /// or 0 for none, and its colour.
  uint32_t faction = 0;
  Color faction_color = BLANK;
  bool you = false;
  bool monster = false;
  bool npc = false;
  /// A monster's or an NPC's kind, by its id in the content folder.
  uint32_t kind = 0;
  /// A monster's tint, or the colour of what an NPC wears that's dyed.
  Color color = WHITE;
  /// An NPC's skin and hair, from its kind, and a player's, with their build,
  /// as they chose them. Without any, their id picks them.
  std::optional<Features> features;
  /// Whether the player can talk to it, by clicking it.
  bool talks = false;
  /// The skills an NPC teaches, by their ids, when it's a trainer.
  std::vector<uint32_t> teaches;
  /// What an NPC sells, when it's a merchant.
  std::vector<npcs::Ware> sells;
  /// The quests an NPC gives, by their ids in the quests file.
  std::vector<uint32_t> quests;
  /// Over an NPC with a quest for you: '!' for one to take, or '?' for one
  /// you've done, to turn in.
  char mark = 0;
  int level = 1;
  int health = 0;
  int max_health = 0;
  /// A boss's phase, from one, or 0 for any other monster.
  uint32_t phase = 0;
  /// Whether it's on fire, and chilled, as the server says.
  bool burning = false;
  bool chilled = false;
  /// A monster's height, in metres, from its kind's look.
  float height = 0.0f;
  /// A monster's swing and when in it the blow lands, in seconds, from its
  /// kind's fight, or 0 for neither.
  float swing = 0.0f;
  float hit = 0.0f;
  /// Whether its kind's look is a tower's, of stones and with no model.
  bool tower = false;
  /// Whether its kind's look is a spider's, of eight legs that Spiders walks.
  bool spider = false;
  /// What a player holds, by its id in the items file.
  uint32_t weapon = 0;
  /// What else a player wears, by its ids in the items file.
  std::vector<uint32_t> wearing;
  bool body = true;
  /// While a player uses a skill, the monster they picked, by its id, or in
  /// a duel, the player.
  uint32_t target = 0;
  uint32_t target_player = 0;
  Vector3 position{0.0f, 0.0f, 0.0f};
  float yaw = 0.0f;
  /// How high a blow's thrown it, in metres off the ground.
  float lift = 0.0f;
  /// How far it's tipped over, in radians, and which way it tips, as a yaw:
  /// a monster rocking back from a blow.
  float lean = 0.0f;
  float lean_yaw = 0.0f;
  float slope = 0.0f;
  bool riding = false;
  /// How lit up it is from a blow just landed, from 0 to 1.
  float flash = 0.0f;
  float dissolve = 0.0f;
  /// How far a figure back from the dead has formed again, from 0 to 1, as
  /// its crumbling played backwards.
  float rise = 1.0f;
  protocol::Motion from = protocol::MOTION_IDLE;
  /// While a motion is a skill's, which skill, by its id in the skills file.
  uint32_t from_skill = 0;
  float from_time = 0.0f;
  protocol::Motion to = protocol::MOTION_IDLE;
  uint32_t to_skill = 0;
  /// While a player uses a skill, how many they've started: a new count is a
  /// new cast, even of the skill before.
  uint32_t casts = 0;
  float to_time = 0.0f;
  float blend = 1.0f;
  /// While a player's line is out, where it went into the water, at sea level.
  std::optional<Vector3> fishing;
  /// A skill whose move the figure holds, over and over, while it stands
  /// idle, as a player fishing holds the `wait` pose. 0 for none.
  uint32_t stance = 0;
  /// The emote whose pose a player strikes as they stand, by its id in the
  /// emotes file, or 0 for none.
  uint32_t emote = 0;
};

inline bool WalkedAway(const std::vector<Figure>& figures, uint32_t npc,
                       float metres) {
  const auto you = std::ranges::find_if(figures, &Figure::you);
  const auto them = std::ranges::find_if(
      figures, [npc](const Figure& f) { return f.npc && f.id == npc; });
  return you != figures.end() && them != figures.end() &&
         std::hypot(you->position.x - them->position.x,
                    you->position.z - them->position.z) > metres;
}

/// Which figure is which, as players, monsters and NPCs each count their ids
/// from one.
uint64_t Who(const Figure& figure);

/// What a player looks like from the looks they chose, with skin, hair colour
/// and hair from the figures' lists and the build from the rig's, wrapped round
/// to each list's length so that looks out of range still draw as someone.
Features FeaturesOf(const figures::Figures& figures,
                    const protocol::Looks& looks);

/// Moves the pet on by the seconds, after the figure who wears it.
void Heel(Figure& pet, const Figure& owner, float seconds);

class Animator {
 public:
  /// Monsters and NPCs come by kind, so the animator looks up their names, in
  /// the player's language, and their looks in the content.
  explicit Animator(Content content = Content())
      : content_(std::move(content)) {}

  static constexpr float kBlendTime = 0.25f;

  /// For a monster's lift: the share of the gap still left after a second is
  /// e to the minus this.
  static constexpr float kFollowRate = 15.0f;

  static constexpr float kTurnRate = 4.0f * std::numbers::pi_v<float>;

  /// A body starts crumbling this long into its fall, and is gone this long
  /// after it lands, as a player's or a monster's.
  static constexpr float kCrumbleFrom = 0.15f;
  static constexpr float kLieStill = 0.3f;
  /// How long a player who logs out takes to crumble away, and a player or a
  /// monster back from the dead takes to form again where it rises.
  static constexpr float kCrumble = 1.0f;
  static constexpr float kRise = 0.8f;

  std::vector<Figure> Update(const protocol::World& world, float seconds);

 private:
  Content content_;
  // Players, monsters and NPCs each have ids of their own, so they're kept
  // apart.
  std::map<uint32_t, Figure> players_;
  std::map<uint32_t, Figure> monsters_;
  std::map<uint32_t, Figure> npcs_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_ANIMATOR_H_
