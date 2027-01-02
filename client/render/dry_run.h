#ifndef NANOMMO_CLIENT_RENDER_DRY_RUN_H_
#define NANOMMO_CLIENT_RENDER_DRY_RUN_H_

#include <initializer_list>

#include <raylib.h>

#include "client/render/program.h"

namespace nanommo {

/// Draws with shaders before a frame needs them. Until it ends, draws go to a
/// small target with the formats of PostProcess's frame.
///
/// A driver finishes a shader at the first draw, and once more for another
/// blending, color mask or format of the target. With Chrome on an M4 Pro that
/// takes 20 to 250 ms a time, in a process that works while the page goes on
/// to build the land.
class DryRun {
 public:
  DryRun();
  ~DryRun();

  DryRun(const DryRun&) = delete;
  DryRun& operator=(const DryRun&) = delete;

  /// A triangle without an area with each of them, with the blending and the
  /// mask of the moment. They need their samplers set, since two kinds of
  /// sampler on one slot would keep a shader from drawing.
  static void Draw(std::initializer_list<const Program*> programs);

 private:
  RenderTexture2D target_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_DRY_RUN_H_
