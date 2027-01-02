#ifndef NANOMMO_CLIENT_RENDER_RENDERER_PROGRAMS_H_
#define NANOMMO_CLIENT_RENDER_RENDERER_PROGRAMS_H_

#include "client/render/program.h"

namespace nanommo {

/// Shaders of the renderer, most of which the lands share.
struct RendererPrograms {
  /// world.frag, on what a land is built of.
  Program surface{"world.vert", "world.frag"};
  /// With bark.glsl, for the bark at the front of a chunk's mesh. The other
  /// surfaces go without that cost.
  Program bark{"bark.vert", "bark.frag"};
  /// With a discard, for geometry that Parting dissolves.
  Program parting{"bark.vert", "parting.frag"};
  /// For a land in the shadow map, where the crowns of trees let light through.
  Program land_depth{"land_depth.vert", "land_depth.frag"};
  /// For Instances, in the view and in the shadow map.
  Program instanced{"instanced.vert", "instanced.frag"};
  Program instanced_depth{"instanced_depth.vert", "depth.frag"};
  /// For what of a swimmer is under water.
  Program submerged{"submerged.vert", "submerged.frag"};
  /// For the cells of figures, and for still ones.
  Program instanced_cells{"cells_instanced.vert", "cells.frag"};
  Program cells{"cells.vert", "cells.frag"};

  /// See Program::Reload().
  void Reload();
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_RENDERER_PROGRAMS_H_
