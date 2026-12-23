#version 330
uniform mat4 mvp;
#include "instances.glsl"
#include "cells.glsl"

void main() {
  // As CellLook() in corruption.cc packs them.
  vec4 traits = InstanceTexel(1);
  Placed place = BonePlace(vertexBoneIndices.x);
  vec3 at = PlaceAt(place, PlacedCell(traits.x, 1.0, traits.z));
  gl_Position = mvp * vec4(at, 1.0);
  Cell(at, PlaceNormal(place, vec3(1.0), vertexNormal), InstanceTexel(0).rgb);
}
