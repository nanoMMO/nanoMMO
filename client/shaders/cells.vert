#version 330
in vec4 vertexBoneWeights;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform vec4 colDiffuse;
uniform float phase;
uniform float grown;
#include "cells.glsl"

void main() {
  vec4 at = vec4(PlacedCell(phase, grown, 0.0), 1.0);
  gl_Position = mvp * at;
  Cell((matModel * at).xyz, mat3(matNormal) * vertexNormal, colDiffuse.rgb);
}
