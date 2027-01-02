#include "client/render/renderer_programs.h"

namespace nanommo {

void RendererPrograms::Reload() {
  for (Program* program :
       {&surface, &bark, &parting, &land_depth, &instanced, &instanced_depth,
        &submerged, &instanced_cells, &cells}) {
    program->Reload();
  }
}

}  // namespace nanommo
