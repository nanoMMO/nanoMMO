#ifndef NANOMMO_CLIENT_SCENERY_PAVING_H_
#define NANOMMO_CLIENT_SCENERY_PAVING_H_

#include <vector>

#include <raylib.h>

#include "client/scenery/carpentry.h"
#include "common/content/world.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Where a town's lanes and squares lie, with their bends rounded. A lane that
/// ends in the open goes on for kFrays meters, where it narrows and thins out.
class Paved {
 public:
  explicit Paved(const world::Paving& paving);
  /// The town's paving, and the platform of the crossing with the steps.
  explicit Paved(const world::Land& own);

  bool empty() const { return lanes_.empty() && squares_.empty(); }

  /// In meters from the paving's edge, over 0 on it and under 0 off it.
  float Inside(float x, float z) const;

  static constexpr float kFrays = 8.0f;

  struct Way {
    float half = 1.0f;
    std::vector<Vector2> route;
    /// Half the width at each place of the route.
    std::vector<float> wide;
  };
  const std::vector<Way>& lanes() const { return lanes_; }
  struct Round {
    Vector2 at{};
    float radius = 1.0f;
  };
  const std::vector<Round>& squares() const { return squares_; }

  static float InLane(const Way& way, Vector2 at);

  /// How far the paving has thinned out at a place, [0, 1].
  float Frayed(float x, float z) const;

 private:
  void Add(const Round& round);
  void Fray(Way& way) const;
  bool OnAnother(const Way& way, Vector2 at) const;

  std::vector<Way> lanes_;
  std::vector<Round> squares_;
  Vector2 least_{1e9f, 1e9f};
  Vector2 most_{-1e9f, -1e9f};
};

/// In meters, how far the ground lies under the tops of the cobbles, which are
/// as high as the terrain says.
inline constexpr float kBedDepth = 0.08f;

/// Of the ground at a place, for the mesh to leave room for the cobbles.
float SunkFor(const Paved& paved, float x, float z);

/// The shape of cobbles, in shares of their width.
struct CobbleCut {
  /// What the corners have lost.
  float corners = 0.13f;
  /// Of the flat top, whose sides slope down to the joints.
  float top = 0.72f;
};

/// What cobbles lie on.
class CobbleBed {
 public:
  virtual ~CobbleBed() = default;

  /// Of the tops of the cobbles.
  virtual float Height(float x, float z) const = 0;
  /// Whether something hides the cobbles of a place.
  virtual bool Covered(Vector2 at) const = 0;
  virtual CobbleCut Cut() const { return {}; }
  /// The color of a stone, which is that of the paving by default.
  virtual Color StoneAt(Vector2 /*at*/, Color usual) const { return usual; }
  /// The share of stones with moss on them, on top of the ones at the edges.
  virtual float Moss(Vector2 /*at*/) const { return 0.0f; }
  /// By the distance in meters to the paving's edge.
  virtual bool Snowed(Vector2 /*at*/, float /*edge*/) const { return false; }
};

/// The cobbles in squares of kPatch meters, as their fine parts, with a plain
/// bed under them for afar as the trim.
inline constexpr float kPatch = 16.0f;
std::vector<Raised> LayCobbles(const CobbleBed& bed,
                               const world::Paving& paving, const Paved& paved);
std::vector<Raised> LayCobbles(const Terrain& terrain,
                               const world::Paving& paving, const Paved& paved,
                               float snow);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_PAVING_H_
