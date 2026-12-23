#version 330
uniform mat4 boneMatrices[128];
#include "cells.glsl"

void main() {
  Cell(boneMatrices[int(vertexBoneIndices.x)]);
}
