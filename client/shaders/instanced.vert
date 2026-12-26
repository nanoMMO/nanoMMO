#version 330
// Figures and small rigid meshes, for the varyings that world.frag reads.
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
in vec4 vertexTangent;
uniform mat4 mvp;
flat out vec4 colDiffuse;
// Emission, dissolve, rimmed and stone.
flat out vec4 traits;
// Wet, up to which height in the world, charred and matte.
flat out vec4 washed;
// The place on the mesh, before the bones.
out vec3 rest;
out vec3 normal;
out vec4 color;
out float depth;
out vec3 world;
out vec3 local;
out vec3 extent;
out vec3 corner;
out vec2 still;
out vec3 rounded;
out vec4 massed;

#include "instances.glsl"
#include "round.glsl"

void main() {
  colDiffuse = InstanceTexel(0);
  traits = InstanceTexel(1);
  washed = InstanceTexel(2);
  rest = vertexPosition;
  bool figure = traits.w < 0.0;
  Placed place = InstancePlace();
  // A figure is about as wide as it is modeled.
  vec3 size = figure ? vec3(1.0) : PlaceSize(place);
  normal = PlaceNormal(place, size, vertexNormal);
  rounded = PlaceNormal(place, size, Rounded(vertexNormal));
  massed = Massed(vertexColor.rgb);
  color = vertexColor;
  local = figure ? vec3(0.0) : vertexPosition;
  extent = figure ? vec3(0.0) : sqrt(size);
  still = vec2(0.0);
  world = PlaceAt(place, vertexPosition);
  gl_Position = mvp * vec4(world, 1.0);
  depth = gl_Position.w;
  int nth = gl_VertexID % 3;
  // A mesh that shares its corners says in its tangents which each is, with a
  // 2 that raylib's own tangents don't have.
  corner = vertexTangent.w > 1.5
      ? vertexTangent.xyz
      : vec3(nth == 0, nth == 1, nth == 2);
}
