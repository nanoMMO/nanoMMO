#include "client/figures/held_pass.h"

namespace nanommo {

HeldPass::HeldPass(const Program& program) : program_(program) {
  program_.uniforms.Set("rimmed", 1.0f);
}

HeldPass::~HeldPass() { program_.uniforms.Set("rimmed", 0.0f); }

void HeldPass::Light(float emission) const {
  program_.uniforms.Set("emission", emission);
}

}  // namespace nanommo
