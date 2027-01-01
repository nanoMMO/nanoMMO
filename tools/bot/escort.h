#ifndef NANOMMO_TOOLS_BOT_ESCORT_H_
#define NANOMMO_TOOLS_BOT_ESCORT_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <span>

#include "common/protocol/nanommo.pb.h"
#include "common/terrain/coordinate.h"
#include "common/terrain/lands.h"
#include "common/terrain/terrain.h"

namespace nanommo {

inline constexpr uint32_t kMostFlyers = 8;

/// Meters from the followed player, across their way to the right, along it,
/// and up.
///
/// ```
///        1     . way            * followed player
///                 5             0 to 7, places in the wing
///    4      .
///         *      3
///       0   2                   nobody is within kOpen of the line
///         |                     from the player back to the camera
///       camera
/// ```
struct Station {
  float side = 0.0f;
  float ahead = 0.0f;
  float over = 0.0f;
};

/// Meters.
inline constexpr float kOpen = 5.0f;

/// Beside a player on their way. Sways with the time in seconds.
Station StationOf(uint32_t place, float seconds);

/// The ring that a flyer turns on, round a player who hovers or stands on an
/// island. Meters.
struct Ring {
  float radius = 0.0f;
  float over = 0.0f;
};

Ring RingOf(uint32_t place);

/// What the swarm knows of a bot for the wing.
struct Candidate {
  /// Has a mount with wings and sees the followed player.
  bool able = false;
  /// Meters from the followed player.
  float away = 0.0f;
  std::optional<uint32_t> place;
};

/// Hands the places from 0 to `most` to the nearest who are able. Who has one
/// keeps it.
void FillWing(std::span<Candidate> bots, uint32_t most);

/// Dry, open ground outside the town with free sky above it up to `level`,
/// `nearest` meters or more from `near`. nullopt if there is none within 80 m.
std::optional<Place> LandingNear(const Terrain& terrain, Place near,
                                 float nearest, float level, uint32_t seed);

/// Flies one bot on its mount beside the followed player.
///
/// ```
///             they fly           wings open
///   kGround ------------> kTakeOff --------> kBeside
///      ^                     |                  |  they land, are lost, or
///      |     no wings        |                  v  something is in the way
///      +<--------------------+                kDown
///      +<---------------------------------------+  lands
/// ```
///
/// On the ground the bot walks with the crowd, and gets on and off as the
/// followed player does.
class Escort {
 public:
  using Clock = std::chrono::steady_clock;

  enum class Stage { kGround, kTakeOff, kBeside, kDown };

  struct Sight {
    const Terrain& terrain;
    Position me;
    bool riding = false;
    /// The bot's wings are open.
    bool wings = false;
    /// The followed player, or nullopt out of sight.
    std::optional<Position> them;
    /// They sit on a mount with wings.
    bool they_ride = false;
    /// In the wing. nullopt lands the bot.
    std::optional<uint32_t> place;
    /// m/s, of the bot's mount in the air.
    float speed = 9.0f;
  };

  struct Orders {
    /// x, z, run, rise and jump for the tick, if flies(). `ride` is a request
    /// to send once, on the ground too.
    protocol::Input keys;
    /// Presses the jump key.
    bool jumps = false;
  };

  explicit Escort(uint32_t number) : number_(number) {}

  /// Once per tick.
  Orders Step(const Sight& sight, Clock::time_point now);

  Stage stage() const { return stage_; }

  /// Whether the orders replace the crowd's keys.
  bool flies() const { return stage_ != Stage::kGround; }

  /// Whether it found no way down for a while, and needs a game master.
  bool hangs() const { return hangs_; }

  void Reset() { *this = Escort(number_); }

 private:
  void Track(const Sight& sight, Clock::time_point now);
  void Go(Stage stage, Clock::time_point now);
  bool Wanted(const Sight& sight, Clock::time_point now) const;
  /// Whether it has been in one place for a while.
  bool Held(const Sight& sight, Clock::time_point now);
  void Wait(const Sight& sight, Orders& orders, Clock::time_point now);
  void TakeOff(const Sight& sight, Orders& orders, Clock::time_point now);
  void Accompany(const Sight& sight, Orders& orders, Clock::time_point now);
  void Land(const Sight& sight, Orders& orders, Clock::time_point now);
  float Noise(uint32_t what) const;

  uint32_t number_;
  Stage stage_ = Stage::kGround;
  Clock::time_point since_;

  std::optional<Clock::time_point> tracked_;
  Position them_;
  float their_level_ = 0.0f;
  bool seen_ = false;
  Clock::time_point seen_at_;
  /// m/s, smoothed.
  Place velocity_;
  /// Unit vector, smoothed further.
  Place heading_{.x = 0.0f, .z = 1.0f};
  bool they_ride_ = false;
  bool they_fly_ = false;
  /// They stand well above the ground.
  bool they_are_up_ = false;
  Clock::time_point ride_changed_;
  Clock::time_point fly_changed_;
  Clock::time_point moved_at_;

  Clock::time_point asked_;
  Clock::time_point pressed_;
  Clock::time_point rests_until_;

  /// Where it was when it last got anywhere.
  Place mark_;
  float mark_level_ = 0.0f;
  Clock::time_point marked_;
  Clock::time_point held_at_;
  Clock::time_point detour_until_;
  int detours_ = 0;
  std::optional<Place> landing_;
  Clock::time_point looked_;
  uint32_t landings_ = 0;
  bool hangs_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BOT_ESCORT_H_
