#include "tools/bot/crowd.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <numbers>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "server/world/walking.h"

namespace nanommo {

namespace {

using Clock = std::chrono::steady_clock;
using Seconds = std::chrono::duration<float>;

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

// Bots with a higher number share the spots of the first ones.
constexpr uint32_t kSpots = 256;

// Meters. Reach of the crowd for n bots, kReach + kSpread * sqrt(n).
constexpr float kReach = 3.6f;
constexpr float kSpread = 1.55f;
constexpr float kNearest = 2.5f;
// Meters between the members of two groups, before they drift.
constexpr float kGap = 1.9f;
constexpr float kGapSpread = 2.2f;
constexpr float kDrift = 0.45f;
// A share of the ones who are alone keeps to the edge.
constexpr float kAtTheEdge = 0.3f;

// Seconds.
constexpr float kRound = 540.0f;
// Between groups, in rounds. Of the steps tried, this one keeps the share of 25
// and of 100 bots the steadiest.
constexpr float kPhase = 0.1517f;
constexpr float kApart = 12.0f;
constexpr float kShift = 45.0f;
constexpr float kShiftSpread = 50.0f;
constexpr float kSitsLonger = 4.0f;
constexpr float kLinger = 2.4f;

// Meters that the followed player gets away before the crowd moves along.
constexpr float kSlack = 4.5f;

// Meters from the middle of a campfire. It burns within kFireReach (0.8), and a
// bot shifts on the spot.
constexpr float kClearOfFire = 1.6f;

// Radians. Hysteresis of the facing, and the turn per tick.
constexpr float kLooksAway = 0.35f;
constexpr float kTurnPerTick = 0.28f;
// Share of the walking speed for the steps of a turn.
constexpr float kShuffle = 0.12f;
constexpr float kLastShuffle = 0.2f;
// Round trip after which a turn shows in the snapshots.
constexpr auto kSettles = std::chrono::milliseconds(600);

// Meters. A bot that settled steps aside from others only this close, and sets
// off again once it is this far from the place.
constexpr float kTooClose = 0.55f;
constexpr float kBesideThem = 1.1f;
constexpr float kStrays = 1.0f;
// Turns add up to a few steps, after which the bot goes back to the place.
constexpr float kCreeps = 0.3f;
// Meters between two looks that count as no progress, this far from the place.
constexpr float kBarely = 0.1f;
constexpr float kBlocked = 1.5f;
// Meters from a place out of reach at which the bot stays where it is.
constexpr float kCloseEnough = 8.0f;

// Meters around the center of a group within which a mate counts as there.
constexpr float kMates = 1.7f;

// Seconds between the emotes of the whole crowd.
constexpr float kGesture = 20.0f;

struct Layout {
  std::vector<CrowdSpot> spots;
  /// Angle of the first member as seen from the group's center, per spot.
  std::vector<float> angles;
};

float Length(Place place) { return std::hypot(place.x, place.z); }

float Between(Place a, Place b) { return std::hypot(a.x - b.x, a.z - b.z); }

float YawTo(Place from, Place to) {
  return std::atan2(to.x - from.x, to.z - from.z);
}

float Apart(float a, float b) { return std::remainder(a - b, kTurn); }

Place Toward(float angle, float distance) {
  return {.x = std::cos(angle) * distance, .z = std::sin(angle) * distance};
}

// People in a group. A third of the groups are one person.
uint32_t SizeOf(uint32_t group) {
  const float roll = Noise(group, 1);
  return roll < 0.34f ? 1 : roll < 0.64f ? 2 : roll < 0.86f ? 3 : 4;
}

// Radius of the ring that a group stands on.
float RingOf(uint32_t size) {
  constexpr std::array<float, 4> kRings = {0.0f, 0.62f, 0.76f, 0.9f};
  return kRings[size - 1];
}

// Groups are placed one after the other, at the first of a row of random
// places that keeps the gap to the ones before. Two sides of the followed
// player get fewer, which leaves the crowd open there.
Layout LayOut() {
  Layout layout;
  std::vector<std::pair<Place, float>> groups;
  for (uint32_t group = 0; layout.spots.size() < kSpots; ++group) {
    const uint32_t size = SizeOf(group);
    const float ring = RingOf(size);
    const bool edge = size == 1 && Noise(group, 2) < kAtTheEdge;
    const float gap = kGap + kGapSpread * Noise(group, 3) * Noise(group, 4);
    float reach =
        kReach +
        kSpread * std::sqrt(static_cast<float>(layout.spots.size() + size));
    Place middle;
    for (uint32_t tried = 0;; ++tried) {
      const uint32_t roll = 16 + 3 * tried;
      const float angle = kTurn * Noise(group, roll);
      const float out = edge ? reach * (1.0f + 0.3f * Noise(group, roll + 1))
                             : kNearest + ring +
                                   (reach - kNearest - ring) *
                                       std::sqrt(Noise(group, roll + 1));
      middle = Toward(angle, out);
      const float open = 0.5f + 0.5f * std::cos(2.0f * angle + 1.3f);
      const bool fits = std::ranges::all_of(groups, [&](const auto& other) {
        return Between(middle, other.first) >= ring + other.second + gap;
      });
      if (fits && Noise(group, roll + 2) < 0.25f + 0.75f * open) {
        break;
      }
      reach *= 1.01f;
    }
    groups.emplace_back(middle, ring);
    const float first = kTurn * Noise(group, 5);
    for (uint32_t member = 0; member < size; ++member) {
      const float even =
          kTurn * static_cast<float>(member) / static_cast<float>(size);
      layout.spots.push_back(
          {.group = group, .size = size, .middle = middle, .edge = edge});
      layout.angles.push_back(first + even +
                              0.5f * (Noise(group, 6 + member) - 0.5f));
    }
  }
  return layout;
}

const Layout& Spots() {
  static const auto* const kLayout = new Layout(LayOut());
  return *kLayout;
}

// Rounds of following and going about, of which the fraction is the phase.
float RoundsOf(uint32_t number, Clock::time_point now) {
  const uint32_t group = Spots().spots[number % kSpots].group;
  const float late = kApart * Noise(number, 11);
  return (SecondsOf(now) - late) / kRound + static_cast<float>(group) * kPhase +
         1.0f;
}

uint32_t ShiftOf(uint32_t number, Clock::time_point now) {
  const auto& [group, size, middle, at, edge] = Spots().spots[number % kSpots];
  const float late = 3.0f * Noise(number, 12);
  const float length =
      (edge ? kSitsLonger : 1.0f) * (kShift + kShiftSpread * Noise(group, 13));
  return static_cast<uint32_t>((SecondsOf(now) - late) / length +
                               Noise(group, 14) + 1.0f);
}

Gait GaitOf(uint32_t number) {
  return {.closing = 0.45f,
          .there = 0.15f,
          .set_off = 0.9f,
          .run_from = 3.0f + 4.0f * Noise(number, 21),
          .walk_under = 1.0f + 1.5f * Noise(number, 22),
          .pace = 0.82f + 0.18f * Noise(number, 23),
          .bend = 1.1f * (Noise(number, 24) - 0.5f)};
}

}  // namespace

float SecondsOf(std::chrono::steady_clock::time_point now) {
  return static_cast<float>(
             std::chrono::duration_cast<std::chrono::milliseconds>(
                 now.time_since_epoch())
                 .count() %
             86'400'000) /
         1000.0f;
}

float Noise(uint32_t a, uint32_t b) {
  uint32_t hash = a * 0x9E3779B1u + b * 0x85EBCA77u + 0x27D4EB2Fu;
  hash = (hash ^ (hash >> 15u)) * 0x2C1B3C6Du;
  hash = (hash ^ (hash >> 12u)) * 0x297A2D39u;
  hash ^= hash >> 15u;
  return static_cast<float>(hash >> 8u) / 16777216.0f;
}

CrowdSpot CrowdSpotOf(uint32_t number, uint32_t shift) {
  const Layout& layout = Spots();
  CrowdSpot spot = layout.spots[number % kSpots];
  const uint32_t moment = 1000 + 4 * shift;
  const Place drift = Toward(kTurn * Noise(spot.group, moment),
                             kDrift * Noise(spot.group, moment + 1));
  const float turn = 1.2f * (Noise(spot.group, moment + 2) - 0.5f);
  spot.middle = {.x = spot.middle.x + drift.x, .z = spot.middle.z + drift.z};
  const Place from_middle =
      Toward(layout.angles[number % kSpots] + turn, RingOf(spot.size));
  spot.at = {.x = spot.middle.x + from_middle.x,
             .z = spot.middle.z + from_middle.z};
  return spot;
}

bool Follows(uint32_t number, float share, Clock::time_point now) {
  const float rounds = RoundsOf(number, now);
  return rounds - std::floor(rounds) < share;
}

uint32_t TurnOf(uint32_t number, Clock::time_point now) {
  return static_cast<uint32_t>(RoundsOf(number, now));
}

uint32_t RankOf(uint32_t number, float share, Clock::time_point now) {
  uint32_t rank = 0;
  for (uint32_t other = 0; other < number; ++other) {
    rank += Follows(other, share, now) ? 1 : 0;
  }
  return rank;
}

std::vector<Place> CampfiresOf(const world::World& lands, int land,
                               const Terrain& terrain) {
  std::vector<Place> fires;
  if (land < lands.lands_size()) {
    for (const world::Place& fire : lands.lands(land).town().campfires()) {
      fires.push_back(terrain.InWorld({.x = fire.x(), .z = fire.z()}));
    }
  }
  return fires;
}

bool CanStand(const WorldGround* ground, Place place,
              std::span<const Place> fires) {
  if (std::ranges::any_of(fires, [&](Place fire) {
        return Between(place, fire) < kClearOfFire;
      })) {
    return false;
  }
  if (ground == nullptr) {
    return true;
  }
  const Position at = PositionOf(place);
  const Terrain& terrain = ground->At(at);
  return terrain.Walkable(at) && !terrain.Swims(at);
}

std::optional<Place> Vacant(Place place, uint32_t you,
                            const std::map<uint32_t, protocol::Player>& players,
                            const WorldGround* ground,
                            std::span<const Place> fires) {
  const auto free = [&](Place at) {
    return CanStand(ground, at, fires) &&
           std::ranges::none_of(players, [&](const auto& other) {
             return other.first != you &&
                    other.second.motion() == protocol::MOTION_IDLE &&
                    Between(at, {.x = other.second.drawn_x(),
                                 .z = other.second.drawn_z()}) < kElbows;
           });
  };
  if (free(place)) {
    return place;
  }
  const float first = kTurn * Noise(you, 31);
  for (const float out : {0.9f, 1.5f, 2.3f}) {
    for (int i = 0; i < 8; ++i) {
      const Place step =
          Toward(first + kTurn * static_cast<float>(i) / 8.0f, out);
      const Place next{.x = place.x + step.x, .z = place.z + step.z};
      if (free(next)) {
        return next;
      }
    }
  }
  return std::nullopt;
}

void Turning::Face(float target, float yaw, Clock::time_point now) {
  if (turning_) {
    target_ = target;
    return;
  }
  if (now - checked_ < kSettles || std::abs(Apart(target, yaw)) < kLooksAway) {
    return;
  }
  turning_ = true;
  heading_ = yaw;
  target_ = target;
}

protocol::Input Turning::Step(Clock::time_point now) {
  protocol::Input input;
  if (!turning_) {
    return input;
  }
  const float left = Apart(target_, heading_);
  heading_ += std::clamp(left, -kTurnPerTick, kTurnPerTick);
  if (std::abs(left) < 0.01f) {
    turning_ = false;
    checked_ = now;
  }
  // The last steps are longer, since positions near a building with floors are
  // whole centimeters, which bends a short step.
  const float step = std::abs(left) < kTurnPerTick ? kLastShuffle : kShuffle;
  input.set_x(step * std::sin(heading_));
  input.set_z(step * std::cos(heading_));
  return input;
}

bool Follower::sits() const {
  return settled_ && !turning_.turning() && CrowdSpotOf(number_).edge;
}

void Follower::Track(const protocol::Player& them) {
  const Place at{.x = them.drawn_x(), .z = them.drawn_z()};
  const Place moved{.x = at.x - them_.x, .z = at.z - them_.z};
  const float length = Length(moved);
  if (length > 0.01f && length < 2.0f) {
    heading_ = {.x = heading_.x + 0.15f * (moved.x / length - heading_.x),
                .z = heading_.z + 0.15f * (moved.z / length - heading_.z)};
  }
  them_ = at;
  they_move_ = them.motion() == protocol::MOTION_RUN ||
               them.motion() == protocol::MOTION_WALK ||
               them.motion() == protocol::MOTION_BACK;
  if (trailing_) {
    Trail();
  }
}

// The group's center moves closer to the player or round them until all the
// members can stand.
void Follower::Settle(const Sight& sight) {
  const CrowdSpot spot = CrowdSpotOf(number_, shift_);
  const float out = Length(spot.middle);
  const float angle = std::atan2(spot.middle.z, spot.middle.x);
  const auto middle_at = [&](float share, float turn) {
    const Place from =
        Toward(angle + turn,
               std::max(out * share, kNearest + RingOf(spot.size) - kDrift));
    return Place{.x = anchor_->x + from.x, .z = anchor_->z + from.z};
  };
  const auto at = [&](Place middle, const CrowdSpot& member) {
    return Place{.x = middle.x + member.at.x - member.middle.x,
                 .z = middle.z + member.at.z - member.middle.z};
  };
  std::vector<CrowdSpot> members;
  for (uint32_t other = number_ >= 3 ? number_ - 3 : 0; other <= number_ + 3;
       ++other) {
    if (const CrowdSpot next = CrowdSpotOf(other, shift_);
        next.group == spot.group) {
      members.push_back(next);
    }
  }
  middle_ = middle_at(1.0f, 0.0f);
  bool fits = false;
  for (const float share : {1.0f, 0.75f, 0.55f, 0.4f}) {
    for (const float turn : {0.0f, 0.4f, -0.4f, 0.9f, -0.9f}) {
      const Place middle = middle_at(share, turn);
      fits = std::ranges::all_of(members, [&](const CrowdSpot& member) {
        return CanStand(sight.ground, at(middle, member), sight.fires);
      });
      if (fits) {
        middle_ = middle;
        break;
      }
    }
    if (fits) {
      break;
    }
  }
  place_ = at(middle_, spot);
  settled_ = false;
  stuck_ = 0;
  closest_ = std::numeric_limits<float>::infinity();
}

// Behind the player and to the bot's side of them, on a line that sways.
void Follower::Trail() {
  const CrowdSpot spot = CrowdSpotOf(number_);
  const float lag = 0.5f + 5.0f * Noise(number_, 41);
  const float period = 5.0f + 5.0f * Noise(number_, 42);
  const float sway =
      0.9f * std::sin(kTurn * (SecondsOf(now_) / period + Noise(number_, 43)));
  place_ = {
      .x = them_.x + 0.6f * spot.at.x - lag * heading_.x - sway * heading_.z,
      .z = them_.z + 0.6f * spot.at.z - lag * heading_.z + sway * heading_.x};
}

float Follower::Facing(const Sight& sight, Place me, Clock::time_point now) {
  if (sight.foe) {
    return YawTo(me, *sight.foe);
  }
  const float length = 7.0f + 14.0f * Noise(number_, 51);
  const auto glance = static_cast<uint32_t>(SecondsOf(now) / length);
  const float roll = Noise(number_, 2000 + 2 * glance);
  const uint32_t pick =
      static_cast<uint32_t>(1024.0f * Noise(number_, 2001 + 2 * glance));
  std::vector<Place> mates;
  std::optional<Place> stranger;
  float nearest = 6.0f;
  const CrowdSpot spot = CrowdSpotOf(number_, shift_);
  for (const auto& [id, player] : sight.players) {
    if (id == sight.you || id == sight.them.id()) {
      continue;
    }
    const Place at{.x = player.drawn_x(), .z = player.drawn_z()};
    if (spot.size > 1 && Between(at, middle_) < kMates) {
      mates.push_back(at);
    } else if (Between(at, me) < nearest) {
      nearest = Between(at, me);
      stranger = at;
    }
  }
  if (!mates.empty()) {
    if (roll < 0.5f) {
      return YawTo(me, middle_);
    }
    if (roll < 0.84f) {
      return YawTo(me, mates[pick % mates.size()]);
    }
    return YawTo(me, them_);
  }
  if (roll < (spot.edge ? 0.7f : 0.45f)) {
    return YawTo(me, them_);
  }
  if (roll < 0.72f && stranger) {
    return YawTo(me, *stranger);
  }
  return kTurn * Noise(number_, 3000 + glance);
}

void Follower::Look(const Sight& sight, Place me, float yaw,
                    Clock::time_point now) {
  now_ = now;
  Track(sight.them);
  if (they_move_) {
    still_since_.reset();
  } else if (!still_since_) {
    still_since_ = now;
  }
  const uint32_t moment = 60 + departures_ % 1000;
  if (!anchor_) {
    anchor_ = them_;
    shift_ = ShiftOf(number_, now);
    Settle(sight);
  }
  const Place anchor = anchor_.value_or(them_);
  if (trailing_) {
    const Seconds waits(0.3f + 1.5f * Noise(number_, moment));
    if (still_since_ && now - *still_since_ >= waits) {
      trailing_ = false;
      anchor_ = them_;
      shift_ = ShiftOf(number_, now);
      Settle(sight);
    }
  } else if (Between(anchor, them_) > kSlack) {
    if (!sets_off_) {
      const float linger = Noise(number_, 5000 + moment);
      sets_off_ = now + std::chrono::duration_cast<Clock::duration>(
                            Seconds(0.1f + kLinger * linger * linger));
    }
    if (now >= *sets_off_) {
      sets_off_.reset();
      ++departures_;
      trailing_ = true;
      settled_ = false;
      Trail();
    }
  } else {
    sets_off_.reset();
    if (const uint32_t shift = ShiftOf(number_, now); shift != shift_) {
      shift_ = shift;
      Settle(sight);
    }
  }
  const float away = Between(place_, me);
  const bool blocked = away > kBlocked && Between(me, last_) < kBarely;
  blocked_ = blocked ? blocked_ + 1 : 0;
  last_ = me;
  if (trailing_) {
    return;
  }
  const bool crept = away > kCreeps && !turning_.turning() && !sight.still;
  if (settled_ && (away > kStrays || crept)) {
    keeping_up_.moving = true;
    settled_ = false;
    closest_ = away;
    stuck_ = 0;
  }
  // Of two who have settled, the one with the lower id keeps the place.
  if (away < 3.0f) {
    const bool taken =
        std::ranges::any_of(sight.players, [&](const auto& other) {
          const bool they = other.first == sight.them.id();
          if (other.first == sight.you ||
              other.second.motion() != protocol::MOTION_IDLE ||
              (settled_ && !they && other.first > sight.you)) {
            return false;
          }
          return Between(place_, {.x = other.second.drawn_x(),
                                  .z = other.second.drawn_z()}) <
                 (they       ? kBesideThem
                  : settled_ ? kTooClose
                             : kElbows);
        });
    if (taken) {
      place_ =
          Vacant(place_, sight.you, sight.players, sight.ground, sight.fires)
              .value_or(place_);
      settled_ = false;
    }
  }
  if (away < closest_ - 0.1f) {
    closest_ = away;
    stuck_ = 0;
  } else if (!settled_ && !keeping_up_.moving && away < 1.0f) {
    settled_ = true;
  } else if (!settled_ && ++stuck_ > kGiveUpLooks && away < kCloseEnough) {
    place_ = me;
  }
  if (settled_ && !sight.still) {
    turning_.Face(Facing(sight, me, now), yaw, now);
  }
}

protocol::Input Follower::Step(Place me, Clock::time_point now) {
  now_ = now;
  if (settled_ && turning_.turning()) {
    return turning_.Step(now);
  }
  return KeepUp(keeping_up_, place_, me.x, me.z, false, GaitOf(number_));
}

uint32_t EmoteNamed(const Content& content, std::string_view name) {
  for (const auto& [id, emote] : content.emotes) {
    if (emote.name() == name) {
      return id;
    }
  }
  return 0;
}

uint32_t Gestures::Next(const Content& content, std::size_t crowd, bool pet,
                        Clock::time_point now) {
  const auto wait = [&] {
    return std::chrono::duration_cast<Clock::duration>(
        Seconds(kGesture * static_cast<float>(std::max<std::size_t>(crowd, 4)) *
                (0.4f + 1.2f * Noise(number_, 6000 + shown_))));
  };
  if (!next_) {
    next_ = now + wait();
    return 0;
  }
  if (now < *next_) {
    return 0;
  }
  ++shown_;
  next_ = now + wait();
  // The last two are for a bot with a pet.
  constexpr std::array<std::string_view, 8> kGestures = {
      "wave", "wave", "bow", "cheer", "cheer", "dance", "pet", "pet"};
  const float most = pet ? 8.0f : 6.0f;
  return EmoteNamed(content, kGestures[static_cast<std::size_t>(
                                 most * Noise(number_, 7000 + shown_))]);
}

void Gestures::PetSoon(Clock::time_point now) {
  constexpr float kFirst = 0.3f;
  constexpr float kLast = 2.0f;
  pets_ =
      now + std::chrono::duration_cast<Clock::duration>(Seconds(
                kFirst + (kLast - kFirst) * Noise(number_, 8000 + petted_++)));
}

uint32_t Gestures::Pet(const Content& content, Clock::time_point now) {
  if (!pets_ || now < *pets_) {
    return 0;
  }
  pets_.reset();
  return EmoteNamed(content, "pet");
}

}  // namespace nanommo
