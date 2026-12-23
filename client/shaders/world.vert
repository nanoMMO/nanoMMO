#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
#ifdef BARK
// The place on a limb, for bark.glsl.
in vec2 vertexTexCoord;
#endif
// The lamplight on what stands still, how shut in from the sky it is, and how
// many meters east and south the wind swings it.
in vec4 vertexTangent;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
// How far along its swing the wind is, in radians, and its strength.
uniform vec2 swing;
out vec3 normal;
out vec4 color;
out float depth;
out vec3 world;
// Where in the model, which is a unit across, and how big it's drawn.
out vec3 local;
out vec3 extent;
// 1 at one corner of its triangle, for wires.glsl.
out vec3 corner;
out vec2 still;
// Over the shape's faces, for the looks of style.glsl that light by it.
out vec3 rounded;
out vec4 massed;
#ifdef BARK
out vec2 grain;
#endif

#include "round.glsl"

void main() {
  normal = mat3(matNormal) * vertexNormal;
  rounded = mat3(matNormal) * Rounded(vertexNormal);
  massed = Massed(vertexColor.rgb);
  color = vertexColor;
#ifdef BARK
  grain = vertexTexCoord;
#endif
  local = vertexPosition;
  extent = vec3(length(matModel[0].xyz), length(matModel[1].xyz),
                length(matModel[2].xyz));
  // A mesh that shares its corners says in its tangents which each is, with a
  // 2 that raylib's own tangents don't have.
  bool shares = vertexTangent.w > 1.5;
  still = shares ? vec2(0.0) : vertexTangent.xy;
  vec3 at = vertexPosition;
  if (!shares) {
    float turn = swing.x + dot(at.xz, vec2(0.31, 0.47));
    at.xz += vertexTangent.zw * swing.y * (sin(turn) + 0.4 * sin(2.3 * turn));
  }
  world = (matModel * vec4(at, 1.0)).xyz;
  gl_Position = mvp * vec4(at, 1.0);
  depth = gl_Position.w;
  int nth = gl_VertexID % 3;
  corner = shares
      ? vertexTangent.xyz
      : vec3(nth == 0, nth == 1, nth == 2);
}
