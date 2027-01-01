#include "client/figures/held_pass.h"

namespace nanommo {

HeldPass::HeldPass(const Uniforms& surface) : surface_(surface) {
  surface_.Set("rimmed", 1.0f);
}

HeldPass::~HeldPass() { surface_.Set("rimmed", 0.0f); }

void HeldPass::Light(float emission) const {
  surface_.Set("emission", emission);
}

}  // namespace nanommo
