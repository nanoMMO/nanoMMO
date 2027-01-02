#ifndef NANOMMO_CLIENT_RENDER_BODY_BATCH_H_
#define NANOMMO_CLIENT_RENDER_BODY_BATCH_H_

#include <functional>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/render/instances.h"

namespace nanommo {

/// The figures, pets and mounts of a frame, posed once for all the passes.
///
/// ```
///   Clear()
///   Add()             per figure, which poses it into a group
///     |               one that crumbles gets a second group for the shadow
///   Send()
///     |
///     |--> Draw()              the shadow, reflection and main passes
///     |--> DrawBlended()       swimmers under water
/// ```
class BodyBatch {
 public:
  enum class Kind { kFigure, kPet };
  enum class Pass { kColor, kShadow };

  using Shown = std::function<bool(const Figure&)>;
  /// Adds the meshes of a figure to `bodies`, and the corruption to `cells`.
  using Pose = std::function<void(const Figure& figure, Instances& bodies,
                                  Instances& cells)>;

  void Clear();

  /// The figure has to stay where it is until the next Clear(). Leaves out one
  /// that is gone.
  void Add(const Figure& figure, Kind kind, const Pose& pose);

  /// For the shadow pass alone, of what the caller draws another way.
  void AddShadow(const Figure& figure, Kind kind, const Pose& pose);

  void Send();

  /// Returns the number of figures that `shown` let through, without pets.
  int Draw(Shader shader, Shader cells, Pass pass, const Shown& shown) const;

  /// With the caller's blending, and without the cells.
  void DrawBlended(Shader shader, const Shown& shown) const;

 private:
  /// A group of bodies_ and of cells_.
  struct Body {
    const Figure* figure = nullptr;
    Kind kind = Kind::kFigure;
    /// The depth pass can't dissolve a figure. One that crumbles has a second
    /// body for the shadow, whole and lowered into the ground.
    bool seen = true;
    bool casts = true;
  };

  void Begin(const Body& body);

  std::vector<Body> groups_;
  Instances bodies_;
  Instances cells_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_BODY_BATCH_H_
