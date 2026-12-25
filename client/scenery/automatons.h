#ifndef NANOMMO_CLIENT_SCENERY_AUTOMATONS_H_
#define NANOMMO_CLIENT_SCENERY_AUTOMATONS_H_

#include <functional>
#include <map>
#include <string>
#include <vector>

#include <raylib.h>

#include "client/figures/rigged.h"
#include "client/render/instances.h"
#include "common/content/automatons.pb.h"
#include "common/content/castle.pb.h"
#include "common/content/monsters.pb.h"
#include "common/content/rig.pb.h"

namespace nanommo {

struct Placed;

/// Position in the program of a clockwork figure. Times are in seconds.
struct Cue {
  int act = 0;
  /// Since the act began.
  double since = 0.0;
  /// Clockwork time since the act began, at the act's rate and in steps.
  double ran = 0.0;
  /// Clockwork time since the start of the round.
  double wound = 0.0;
  /// Act before this one and the clockwork time it ended at. -1 for none.
  int before = -1;
  double before_ran = 0.0;
  /// Weight of this act against the one before, [0, 1].
  float share = 1.0f;
};

/// `seconds` since the program started. An hourly one stays at its end.
Cue CueAt(const automatons::Automaton& automaton, double seconds);

/// Loop to be heard at a place, `seconds` into it.
struct Playing {
  std::string name;
  Vector3 at{};
  double seconds = 0.0;
};

/// Those among the fittings of a castle.
std::vector<Placed> AutomatonsOf(const castle::Castle& castle);

/// Clockwork figures of a town or a castle, each a mesh with a bone per piece,
/// and one more for a figure with a body.
///
/// ```
///   clock --> CueAt() --> Cue --+--> Playing, for the sound
///                               |
///                               +--> moves of the act, spins
///                                              |
///                                              v
///                                      Rigging::Pose()
///                                              |
///                                              |  a matrix per joint
///                                              v
///   pieces --> Mesh ---------------------> Instances
/// ```
class Automatons {
 public:
  /// `bodies` is by name, as in the monsters file.
  Automatons(const automatons::Automatons& file, const rig::Rig& rig,
             const std::map<std::string, monsters::Body>& bodies,
             const std::vector<Placed>& placed);
  ~Automatons();

  Automatons(const Automatons&) = delete;
  Automatons& operator=(const Automatons&) = delete;

  /// The programs start and repeat by `clock`, in seconds. `day` goes from 0 at
  /// midnight to 1. Figures farther than kSeen from the eye keep their pose.
  void Update(double clock, float day, Vector3 eye);

  /// `shader` is one that Instances draws with. Figures farther than twice
  /// kSeen are left out.
  Instances::Drawn Draw(
      Shader shader,
      const std::function<bool(Vector3 at, float reach)>& shown) const;

  const std::vector<Playing>& playing() const { return playing_; }

  /// Meters.
  static constexpr float kSeen = 70.0f;

 private:
  struct Figure {
    automatons::Automaton automaton;
    Vector3 at{};
    float scale = 1.0f;
    /// With the mesh of the body, if it has one.
    Model skeleton{};
    Rigging rigging;
    /// Per act.
    std::vector<std::vector<RiggedMove>> moves;
    RiggedMove spins;
    /// The rig's stance on the bind pose.
    std::vector<Transform> standing;
    /// In the bind pose. Bone 0 is for what stands still, and the joints
    /// follow.
    Mesh mesh{};
    /// From the bind pose to the figure, per bone of the mesh.
    std::vector<Matrix> bones;
    /// From the figure to the world.
    Matrix place{};
    /// From `at`, over what stands with it.
    float reach = 0.0f;
    bool near = false;
    /// Clock at the last full hour, for an hourly figure.
    double struck = -1e12;
    /// What the bones are posed for.
    Cue cue;
    int minute = -1;
  };

  void Add(const automatons::Automatons& file, const rig::Rig& rig,
           const automatons::Automaton& automaton, const Placed& placed);
  static void Pose(Figure& figure, float day);

  std::vector<Figure> figures_;
  std::vector<Playing> playing_;
  /// A group per figure.
  Instances drawn_;
  /// Of the last update, -1 before the first.
  int hour_ = -1;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_AUTOMATONS_H_
