#version 330
uniform mat4 mvp;
#include "instances.glsl"
#include "cells.glsl"

void main() {
  // As CellLook() in corruption.cc packs them.
  vec4 traits = InstanceTexel(1);
  // The weights of a cell's bones are in the color.
  Placed place = WeightedPlace(
      vec4(1.0 - dot(vertexColor.rgb, vec3(1.0)), vertexColor.rgb));
  vec3 at = PlaceAt(place, PlacedCell(traits.x, 1.0, traits.z));
  gl_Position = mvp * vec4(at, 1.0);
  Cell(at, PlaceNormal(place, vec3(1.0), vertexNormal), vec3(1.0));
}
