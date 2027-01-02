#ifndef NANOMMO_TOOLS_BOT_CROWD_H_
#define NANOMMO_TOOLS_BOT_CROWD_H_

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/ground.h"
#include "tools/bot/follow.h"

namespace nanommo {

/// Hash in [0, 1), the same on all machines.
float Noise(uint32_t a, uint32_t b);

/// Seconds of a clock that starts anew once a day, which a float still resolves
/// to 8 ms.
float SecondsOf(std::chrono::steady_clock::time_point now);

/// Meters. Two bots stand at least this far apart.
inline constexpr float kElbows = 0.8f;

/// Place in the crowd, relative to the followed player.
///
/// ```
///        o o            o  alone         * followed player
///         o   group                      o bot, facing the group or *
///                  *        o o
///     o               o              s   at the edge, sits
/// ```
struct CrowdSpot {
  uint32_t group = 0;
  uint32_t size = 1;
  /// Center of the group.
  Place middle;
  Place at;
  bool edge = false;
};

/// The spots of a group drift and turn a little per shift. All bots compute
/// the same layout, so the members of a group agree without messages.
CrowdSpot CrowdSpotOf(uint32_t number, uint32_t shift = 0);

/// Whether the bot's group follows now or goes about separately. Groups take
/// turns, which keeps close to `share` of the bots with the followed player.
bool Follows(uint32_t number, float share,
             std::chrono::steady_clock::time_point now);

/// Counts the turns of the bot's group, see Follows().
uint32_t TurnOf(uint32_t number, std::chrono::steady_clock::time_point now);

/// Bots with a lower number that follow now.
uint32_t RankOf(uint32_t number, float share,
                std::chrono::steady_clock::time_point now);

/// `place`, or a place beside it that is walkable and at least kElbows from
/// the players who stand. nullopt if all are taken.
std::optional<Place> Vacant(Place place, uint32_t you,
                            const std::map<uint32_t, protocol::Player>& players,
                            const WorldGround* ground,
                            std::span<const Place> fires = {});

/// Whether the ground is walkable and out of reach of the fires. nullptr counts
/// all ground as walkable.
bool CanStand(const WorldGround* ground, Place place,
              std::span<const Place> fires = {});

/// The campfires in the town of a land, in world coordinates.
std::vector<Place> CampfiresOf(const world::World& lands, int land,
                               const Terrain& terrain);

/// Turns on the spot by steps of a centimeter, since the server faces a player
/// where it moves.
class Turning {
 public:
  using Clock = std::chrono::steady_clock;

  /// Radians. Call when the bot stands.
  void Face(float target, float yaw, Clock::time_point now);

  /// Keys for one tick. Idle once it faces the target.
  protocol::Input Step(Clock::time_point now);

  bool turning() const { return turning_; }

 private:
  bool turning_ = false;
  float heading_ = 0.0f;
  float target_ = 0.0f;
  Clock::time_point checked_;
};

/// Keeps one bot in the crowd around the followed player.
class Follower {
 public:
  using Clock = std::chrono::steady_clock;

  explicit Follower(uint32_t number) : number_(number) {}

  struct Sight {
    const protocol::Player& them;
    const std::map<uint32_t, protocol::Player>& players;
    uint32_t you = 0;
    /// For CanStand().
    const WorldGround* ground = nullptr;
    std::span<const Place> fires = {};
    std::optional<Place> foe = std::nullopt;
    /// The bot sits or strokes the pet, which a turn would end.
    bool still = false;
  };

  /// Decides where to stand and what to face. A few times per second.
  void Look(const Sight& sight, Place me, float yaw, Clock::time_point now);

  /// Updates the followed player. Once per snapshot.
  void Track(const protocol::Player& them);

  /// Movement keys. Once per tick.
  protocol::Input Step(Place me, Clock::time_point now);

  /// Leaves the crowd. The next Look() takes a place anew.
  void Leave() { *this = Follower(number_); }

  /// Where the bot stands or heads to.
  Place place() const { return place_; }

  /// Whether it stands where it belongs.
  bool settled() const { return settled_; }

  /// Whether keys alone don't get it closer to the place.
  bool stuck() const { return std::max(stuck_, blocked_) >= kStuckLooks; }

  /// Whether it sits at the edge of the crowd.
  bool sits() const;

  /// After walk_to, which arrives at running speed.
  void Arrive(Place me) { keeping_up_ = AtARun(place_, me.x, me.z); }

 private:
  static constexpr int kStuckLooks = 5;
  static constexpr int kGiveUpLooks = 25;

  void Settle(const Sight& sight);
  void Trail();
  float Facing(const Sight& sight, Place me, Clock::time_point now);

  uint32_t number_;
  KeepingUp keeping_up_;
  Turning turning_;
  /// Where the followed player stood when the bot last took a place.
  std::optional<Place> anchor_;
  Place them_;
  bool they_move_ = false;
  /// Unit vector.
  Place heading_;
  std::optional<Clock::time_point> still_since_;
  std::optional<Clock::time_point> sets_off_;
  bool trailing_ = false;
  uint32_t departures_ = 0;
  uint32_t shift_ = 0;
  Place middle_;
  Place place_;
  bool settled_ = false;
  float closest_ = 0.0f;
  /// Looks without getting closer, and without moving at all.
  int stuck_ = 0;
  int blocked_ = 0;
  Place last_;
  Clock::time_point now_;
};

/// Emote id, or 0 for an unknown name.
uint32_t EmoteNamed(const Content& content, std::string_view name);

/// Picks an emote now and then. The whole crowd shows one in about 20 s,
/// however large it is.
class Gestures {
 public:
  using Clock = std::chrono::steady_clock;

  explicit Gestures(uint32_t number) : number_(number) {}

  /// Emote id, or 0. `crowd` counts the players in sight, and `pet` says that
  /// the bot has one to stroke.
  uint32_t Next(const Content& content, std::size_t crowd, bool pet,
                Clock::time_point now);

  /// Strokes the pet within the next two seconds, after a wait that differs
  /// from bot to bot.
  void PetSoon(Clock::time_point now);

  /// Emote id once that wait is over, or 0.
  uint32_t Pet(const Content& content, Clock::time_point now);

 private:
  uint32_t number_;
  uint32_t shown_ = 0;
  uint32_t petted_ = 0;
  std::optional<Clock::time_point> next_;
  std::optional<Clock::time_point> pets_;
};

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_CROWD_H_
