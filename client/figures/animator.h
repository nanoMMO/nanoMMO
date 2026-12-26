#ifndef NANOMMO_CLIENT_FIGURES_ANIMATOR_H_
#define NANOMMO_CLIENT_FIGURES_ANIMATOR_H_

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/slings.h"
#include "client/physics/physics.h"
#include "common/content/content.h"
#include "common/content/figures.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A part that has come off a monster, where it fell.
struct Loose {
  /// The bone it came off at, in its kind's model.
  int bone = 0;
  Placing where;
  /// From 0 to 1, as a figure's.
  float dissolve = 0.0f;
  /// The body has its own again, while this one crumbles.
  bool regrown = false;
};

/// Figure.mark of an NPC left to meet for a quest.
inline constexpr char kToMeet = '.';

/// Whether a figure is too deep to stand. A wader is kNone with a depth.
enum class Swim { kNone, kSurface, kUnder };

/// Phases of a jump or a fall, for the pose.
///
/// ```
///   aloft     ____________________
///         ___|                    |______________
///   up       0 ----> seconds      |
///   down                          0 ----> seconds
///   climb    +4 m/s  ..  0  ..  -5 m/s
/// ```
struct Leap {
  /// Off the ground and off the tops of solids.
  bool aloft = false;
  /// Took off on the move.
  bool ran = false;
  /// Off an edge, without a jump.
  bool fell = false;
  /// Seconds since the take-off. Starts at kFell for one that `fell`.
  float up = 0.0f;
  /// Seconds since the landing.
  float down = 60.0f;
  /// m/s, smoothed.
  float climb = 0.0f;
  /// Impact of the landing, from 0 to 1.
  float impact = 0.0f;
  /// Radians, nose up, for a body on four legs.
  float tilt = 0.0f;
  /// Jumps so far, for the leading leg.
  uint32_t count = 0;
  /// For a mount with wings. Share in which they carry, from 0 for a jump to 1,
  /// beats so far, and the share of the beat against the glide.
  float wings = 0.0f;
  float beats = 0.0f;
  float beating = 0.0f;
  /// Beats per second, smoothed.
  float pace = 0.0f;
  /// From 0 for folded wings to 1 for open ones.
  float open = 0.0f;
  /// Seconds of level flight.
  float level = 0.0f;

  static constexpr float kFell = 1.0f;
};

/// A dash, for the pose.
///
/// ```
///   snapshot  dashes + 1
///                |<------ due ------>|
///   drawn        .    faster than kSetsOff
///   since        .        0 ----> seconds
/// ```
struct Rush {
  /// Seconds since the start of the last one, as drawn.
  float since = 60.0f;
  /// Dashes drawn so far.
  uint32_t count = 0;
  /// protocol::Player::dashes of the last snapshot, and the seconds left for
  /// the figure to set off. Others are drawn up to 150 ms after it.
  uint32_t told = 0;
  float due = 0.0f;
};

struct Figure {
  uint32_t id = 0;
  std::string name;
  std::string guild;
  /// A player's, a herald's or a guardian's faction, by its id, or 0.
  uint32_t faction = 0;
  Color faction_color = BLANK;
  bool you = false;
  bool monster = false;
  bool npc = false;
  /// A monster's or an NPC's kind, by its id in the content folder.
  uint32_t kind = 0;
  Color color = WHITE;
  /// Without them, the id picks the looks.
  std::optional<Features> features;
  bool talks = false;
  std::vector<uint32_t> teaches;
  std::vector<npcs::Ware> sells;
  /// Quests an NPC gives in this land.
  std::vector<uint32_t> quests;
  /// Quests that ask to meet an NPC in this land.
  std::vector<uint32_t> meets;
  /// '!' for a quest to take, '?' for one to turn in, or kToMeet.
  char mark = 0;
  int level = 1;
  int health = 0;
  int max_health = 0;
  /// A boss's phase, from one, or 0 for another monster.
  uint32_t phase = 0;
  bool burning = false;
  bool chilled = false;
  /// In meters.
  float height = 0.0f;
  /// In seconds, with the hit as the moment in the swing that the blow lands.
  float swing = 0.0f;
  float hit = 0.0f;
  /// Of a monster's last skill, the seconds to its blow, and the radians that
  /// the blow covers around it.
  float cast = 0.0f;
  float cast_arc = 0.0f;
  bool tower = false;
  bool spider = false;
  /// Of a spider, whose skeleton it is.
  bool bones = false;
  bool corrupted = false;
  uint32_t weapon = 0;
  std::vector<uint32_t> wearing;
  /// What's in the main hand, and in the other.
  std::array<Stow, 2> stows;
  bool body = true;
  /// A monster's id, or in a duel, a player's.
  uint32_t target = 0;
  uint32_t target_player = 0;
  Vector3 position{0.0f, 0.0f, 0.0f};
  int storey = 0;
  float yaw = 0.0f;
  /// Radians that the head of an NPC is ahead of its body in a turn.
  float glance = 0.0f;
  /// From 0 to 1, for an NPC that has stopped for a player.
  float heed = 0.0f;
  /// From 0 to 1, for an NPC at night or in the rain.
  float cold = 0.0f;
  /// An NPC that walked or turned before it stood.
  bool stopped = false;
  /// In meters off the ground.
  float lift = 0.0f;
  /// In radians, with lean_yaw as the way it tips.
  float lean = 0.0f;
  float lean_yaw = 0.0f;
  float slope = 0.0f;
  bool riding = false;
  /// From 0 to 1, how far a rider is from standing to the saddle.
  float seated = 1.0f;
  /// Meters from the surface of the water or lava down to the soles. 0 if dry.
  float depth = 0.0f;
  /// Meters, protocol::Player::height_cm() interpolated. 0 on foot and at the
  /// surface, negative for a diver, positive in the air or on top of a solid.
  float elevation = 0.0f;
  /// Meters above the sea, with the elevation.
  float soles = 0.0f;
  Leap leap;
  Rush rush;
  /// Meters per second, vertical and smoothed.
  float climb = 0.0f;
  /// Meters per second, of a pet.
  float speed = 0.0f;
  Swim swim = Swim::kNone;
  /// The liquid that `depth` is in is lava.
  bool lava = false;
  /// Weight of the swimming pose, 0 to 1. Reaches 1 at the swimming depth.
  float afloat = 0.0f;
  /// Cycles of the swimming moves, continuous when the motion changes.
  float strokes = 0.0f;
  /// The surface around a swimmer as a plane, by its slope along x, its height
  /// at the origin and its slope along z.
  Vector3 water{};
  /// From 1 in the water to 0 once dry, up to `soaked` meters over the soles.
  float wet = 0.0f;
  float soaked = 0.0f;
  /// From 0 to 1 in lava, and back once out of it.
  float charred = 0.0f;
  /// From 0 to 1, after a blow.
  float flash = 0.0f;
  float dissolve = 0.0f;
  /// From 0 to 1, for a figure back from the dead.
  float rise = 1.0f;
  protocol::Motion from = protocol::MOTION_IDLE;
  uint32_t from_skill = 0;
  float from_time = 0.0f;
  protocol::Motion to = protocol::MOTION_IDLE;
  /// For a monster, the number of the cast in the look of its swing, from 1.
  uint32_t to_skill = 0;
  /// A new count is a new cast, even of the skill before.
  uint32_t casts = 0;
  /// Index of a monster's swing in the look of its attack, in place of those
  /// that its id picks.
  std::optional<uint32_t> variant;
  float to_time = 0.0f;
  float blend = 1.0f;
  /// Name of the idle it holds in place of those that its id picks, or empty.
  std::string_view pose;
  std::optional<Vector3> fishing;
  /// A skill whose move an idle figure holds, such as fishing's wait, or 0.
  uint32_t stance = 0;
  uint32_t emote = 0;
  /// Its emote is for its pet.
  bool pets = false;
  /// A pet under its owner's hand.
  bool petted = false;
  /// What the figure held before `to`, if `from` is idle.
  uint32_t from_stance = 0;
  uint32_t from_emote = 0;
  bool from_petted = false;
  /// Each is drawn where it is, and the body without it.
  std::vector<Loose> loose;
  /// A player that a monster swings at, and where until the hit, with y in
  /// meters above the feet of the monster.
  uint32_t prey = 0;
  std::optional<Vector3> aim;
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

/// Players, monsters and NPCs each count their ids from one.
uint64_t Who(const Figure& figure);

/// Wraps looks out of range round, which still draws someone.
Features FeaturesOf(const figures::Figures& figures,
                    const protocol::Looks& looks);

/// Moves a pet after its owner, or to the hand of one who `pets`. Its strides
/// run on the clock of the distance that it covers.
void Heel(Figure& pet, const Figure& owner, float seconds);

/// Turns an owner who `pets` to the pet, and back to the yaw of the server
/// afterwards. Radians on top of that yaw, from `turned` in the last frame.
float TurnToPet(const Figure& owner, const Figure& pet, float turned,
                float seconds);

/// Where a pet takes its place, behind its owner.
Vector3 HeelOf(const Figure& owner);

/// By the depth of the water in meters. A pet that has left comes back in
/// shallower water than it left from.
bool PetWades(bool there, float depth);

/// Sets the swimming fields from the figure's x, z and storey.
///
/// ```
///   surface  ---+------------------- 0
///               |  depth
///               |        rest, at -SwimRules::floats
///               |  ^
///               |  | elevation, 0 or less
///   soles    ---+--v
///   bed      ----------------------- Terrain::Height()
/// ```
void Immerse(Figure& figure, const Terrain& terrain, float elevation,
             float seconds);

/// Updates the figure's leap from its x, z, storey and elevation.
/// winged is for a rider whose mount has wings.
void Soar(Figure& figure, const Terrain& terrain, float seconds,
          bool winged = false);

/// Updates the figure's rush from the dashes in the snapshot and from its place
/// in the last frame. The own player sets off at once. Turns the figure faster
/// than Animator::kTurnRate.
void SetOff(Figure& figure, uint32_t dashes, float yaw, Vector3 was,
            float seconds);

/// Meters from the soles to where a swimmer's body tips forward.
inline constexpr float kWaist = 1.1f;

/// Place on the axis of the body, `along` meters from the waist to the head of
/// a figure of 1.8 m.
Vector3 OnBody(const Figure& figure, float along);

/// Speed and direction of a swimmer in its vertical plane, with the weights of
/// the rig's moves.
///
/// ```
///   tread --share--> swim --crawl--> crawl      fast, at the surface
///                      |
///                      +---dive----> dive       fast or steep, under it
/// ```
struct Stroke {
  /// 0 while treading water, 1 at full speed.
  float share = 0.0f;
  float crawl = 0.0f;
  float dive = 0.0f;
  /// Radians that the body tips forward from upright. The head stays out at the
  /// surface.
  float pitch = 0.0f;
  /// Meters that the body rides higher.
  float lift = 0.0f;
};
Stroke StrokeOf(const Figure& figure);

class Animator {
 public:
  explicit Animator(Content content = Content())
      : content_(std::move(content)) {}

  static constexpr float kBlendTime = 0.25f;

  /// In seconds, out of the skill of a monster.
  static constexpr float kRecoverTime = 0.6f;

  /// The share of the gap left after a second is e to the minus this.
  static constexpr float kFollowRate = 15.0f;

  static constexpr float kTurnRate = 4.0f * std::numbers::pi_v<float>;
  static constexpr float kNpcTurnRate = 1.2f * std::numbers::pi_v<float>;

  /// Radians, at most.
  static constexpr float kGlance = 1.0f;

  /// Seconds in which an NPC leaves its idles for a player.
  static constexpr float kHeeds = 0.4f;

  /// Seconds in which an NPC gets cold.
  static constexpr float kCools = 3.0f;

  /// In seconds, from the start of the fall and after the landing.
  static constexpr float kCrumbleFrom = 0.15f;
  static constexpr float kLieStill = 0.3f;
  /// In seconds.
  static constexpr float kCrumble = 1.0f;
  static constexpr float kRise = 0.8f;

  /// Without a terrain, all figures are dry.
  std::vector<Figure> Update(const protocol::World& world, float seconds,
                             const Terrain* terrain = nullptr);

 private:
  Content content_;
  std::map<uint32_t, Figure> players_;
  std::map<uint32_t, Figure> monsters_;
  std::map<uint32_t, Figure> npcs_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_ANIMATOR_H_
