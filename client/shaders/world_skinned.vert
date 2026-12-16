#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexBoneIndices;
in vec4 vertexBoneWeights;
in vec4 vertexColor;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform mat4 boneMatrices[128];
out vec3 normal;
out vec4 color;
out float depth;
out vec3 world;
// Left at none, as a figure is never cut stone.
out vec3 local;
out vec3 extent;

void main() {
  mat4 skin = boneMatrices[int(vertexBoneIndices.x)] * vertexBoneWeights.x
            + boneMatrices[int(vertexBoneIndices.y)] * vertexBoneWeights.y
            + boneMatrices[int(vertexBoneIndices.z)] * vertexBoneWeights.z
            + boneMatrices[int(vertexBoneIndices.w)] * vertexBoneWeights.w;
  normal = mat3(matNormal) * mat3(skin) * vertexNormal;
  color = vertexColor;
  local = vec3(0.0);
  extent = vec3(0.0);
  world = (matModel * skin * vec4(vertexPosition, 1.0)).xyz;
  gl_Position = mvp * skin * vec4(vertexPosition, 1.0);
  depth = gl_Position.w;
}
