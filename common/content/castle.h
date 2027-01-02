#ifndef NANOMMO_COMMON_CONTENT_CASTLE_H_
#define NANOMMO_COMMON_CONTENT_CASTLE_H_

#include <string>
#include <string_view>
#include <vector>

#include "absl/status/status.h"

#include "common/content/castle.pb.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Window or doorway in a wall. Meters, heights above the sea.
struct CastleOpening {
  enum class Kind { kArch, kDoor, kPortcullis, kLancet, kSlit, kCross, kRose };

  Kind kind = Kind::kArch;
  /// Meters from the start of a wall, or turns around a tower.
  float at = 0.0f;
  float width = 0.0f;
  float sill = 0.0f;
  float top = 0.0f;

  bool window() const {
    return kind == Kind::kLancet || kind == Kind::kSlit ||
           kind == Kind::kCross || kind == Kind::kRose;
  }
};

/// Straight wall, given by a center line.
struct CastleWall {
  enum class Kind { kWing, kPartition, kRampart, kParapet, kRail };

  Kind kind = Kind::kWing;
  Place from;
  Place to;
  float thickness = 0.0f;
  float low = 0.0f;
  float high = 0.0f;
  /// Whether each side is outdoors, facing from `from` to `to`.
  bool left_out = false;
  bool right_out = false;
  /// Index into Castle.wings, or -1.
  int wing = -1;
  std::vector<CastleOpening> openings;

  float length() const;
};

/// Wall of a tower.
struct CastleRing {
  int tower = 0;
  float x = 0.0f;
  float z = 0.0f;
  float inner = 0.0f;
  float outer = 0.0f;
  float low = 0.0f;
  float high = 0.0f;
  std::vector<CastleOpening> openings;
};

struct CastleButtress {
  float x = 0.0f;
  float z = 0.0f;
  /// Points away from the wall.
  castle::Side side = castle::NORTH;
  float width = 0.0f;
  float depth = 0.0f;
  float low = 0.0f;
  float high = 0.0f;
  /// Distance of a flying buttress's pier from the wall, or 0.
  float flying = 0.0f;
};

struct CastleFitting {
  castle::Fitting::Kind kind = castle::Fitting::TABLE;
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
  int storey = 0;
  castle::Side facing = castle::NORTH;
  float width = 0.0f;
  float depth = 0.0f;
  float height = 0.0f;
  /// Of an automaton.
  std::string name;
};

struct CastlePlan {
  StoreyPlan walk;
  std::vector<CastleWall> walls;
  std::vector<CastleRing> rings;
  std::vector<CastleButtress> buttresses;
  std::vector<CastleFitting> fittings;
  /// Height of the courts above the sea.
  float ground = 0.0f;
};

/// Land coordinates. Deterministic across machines.
CastlePlan PlanOf(const castle::Castle& castle);

/// Height of a storey's floor above the sea.
float FloorOf(const castle::Castle& castle, int storey);

/// Top of a wing's walls above the sea.
float EavesOf(const castle::Castle& castle, const castle::Wing& wing);

/// Converts degrees clockwise from north to turns, as in TurnOf().
float TurnAt(float degrees);

/// Unit vector of a side.
Place WayOf(castle::Side side);

Crag CragOf(const castle::Castle& castle);

/// Meters from an end of the bridge to the first pier, and half the length of a
/// pier.
inline constexpr float kAbutment = 3.5f;
inline constexpr float kPier = 1.1f;

/// Of a brazier. Meters.
inline constexpr float kBrazierAcross = 1.0f;
inline constexpr float kBrazierTall = 1.15f;

/// Meters between the middles of two piers.
float BayOf(const castle::Bridge& bridge);

/// Terrain to level at the far end of the bridge.
std::vector<Pad> PadsOf(const castle::Castle& castle);

absl::Status CheckCastle(const castle::Castle& castle, std::string_view land);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_CASTLE_H_
