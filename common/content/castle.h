#ifndef NANOMMO_COMMON_CONTENT_CASTLE_H_
#define NANOMMO_COMMON_CONTENT_CASTLE_H_

#include <string_view>
#include <vector>

#include "absl/status/status.h"

#include "common/content/castle.pb.h"
#include "common/terrain/storeys.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// A window or a doorway in a wall, in meters, heights over the sea.
struct CastleOpening {
  enum class Kind { kArch, kDoor, kPortcullis, kLancet, kSlit, kCross, kRose };

  Kind kind = Kind::kArch;
  /// Along the wall from its start, or the turn round a tower.
  float at = 0.0f;
  float width = 0.0f;
  float sill = 0.0f;
  float top = 0.0f;

  bool window() const {
    return kind == Kind::kLancet || kind == Kind::kSlit ||
           kind == Kind::kCross || kind == Kind::kRose;
  }
};

/// A straight wall, by the line along its middle.
struct CastleWall {
  enum class Kind { kWing, kPartition, kRampart, kParapet, kRail };

  Kind kind = Kind::kWing;
  Place from;
  Place to;
  float thickness = 0.0f;
  float low = 0.0f;
  float high = 0.0f;
  /// Whether the open air is to the left and to the right, going along it.
  bool left_out = false;
  bool right_out = false;
  /// Its place in the castle's list, or -1.
  int wing = -1;
  std::vector<CastleOpening> openings;

  float length() const;
};

/// A tower's wall.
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
  /// Away from the wall.
  castle::Side side = castle::NORTH;
  float width = 0.0f;
  float depth = 0.0f;
  float low = 0.0f;
  float high = 0.0f;
  /// How far out the pier of a flying one is, or 0.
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
};

struct CastlePlan {
  StoreyPlan walk;
  std::vector<CastleWall> walls;
  std::vector<CastleRing> rings;
  std::vector<CastleButtress> buttresses;
  std::vector<CastleFitting> fittings;
  /// Of the courts over the sea.
  float ground = 0.0f;
};

/// The same on all machines, from the land's middle.
CastlePlan PlanOf(const castle::Castle& castle);

/// Over the sea, of a storey's floor.
float FloorOf(const castle::Castle& castle, int storey);

/// Over the sea, of a wing's walls under its roof.
float EavesOf(const castle::Castle& castle, const castle::Wing& wing);

/// The turn of a compass's degrees, as TurnOf has it.
float TurnAt(float degrees);

/// The unit way a side faces.
Place WayOf(castle::Side side);

Crag CragOf(const castle::Castle& castle);

/// Ground to level at the end of the bridge.
std::vector<Pad> PadsOf(const castle::Castle& castle);

absl::Status CheckCastle(const castle::Castle& castle, std::string_view land);

}  // namespace nanommo

#endif  // NANOMMO_COMMON_CONTENT_CASTLE_H_
