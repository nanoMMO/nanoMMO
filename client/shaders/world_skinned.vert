#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexBoneIndices;
in vec4 vertexBoneWeights;
in vec4 vertexColor;
in vec4 vertexTangent;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
// How far down the screen it's drawn, for the shadow of a body that crumbles.
uniform vec4 sink;
uniform mat4 boneMatrices[128];
out vec3 normal;
out vec4 color;
out float depth;
out vec3 world;
// Left at zero, as a figure isn't cut stone.
out vec3 local;
out vec3 extent;
out vec3 corner;
out vec2 still;
out vec3 rounded;
out vec4 massed;

#include "round.glsl"

void main() {
  mat4 skin = boneMatrices[int(vertexBoneIndices.x)] * vertexBoneWeights.x
            + boneMatrices[int(vertexBoneIndices.y)] * vertexBoneWeights.y
            + boneMatrices[int(vertexBoneIndices.z)] * vertexBoneWeights.z
            + boneMatrices[int(vertexBoneIndices.w)] * vertexBoneWeights.w;
  normal = mat3(matNormal) * mat3(skin) * vertexNormal;
  rounded = mat3(matNormal) * mat3(skin) * Rounded(vertexNormal);
  massed = Massed(vertexColor.rgb);
  color = vertexColor;
  local = vec3(0.0);
  extent = vec3(0.0);
  still = vec2(0.0);
  world = (matModel * skin * vec4(vertexPosition, 1.0)).xyz;
  gl_Position = mvp * skin * vec4(vertexPosition, 1.0);
  depth = gl_Position.w;
  gl_Position += sink;
  int nth = gl_VertexID % 3;
  // A mesh that shares its corners says in its tangents which each is, with a
  // 2 that raylib's own tangents don't have.
  corner = vertexTangent.w > 1.5
      ? vertexTangent.xyz
      : vec3(nth == 0, nth == 1, nth == 2);
}
