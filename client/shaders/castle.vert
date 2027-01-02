#version 330
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec2 vertexTexCoord;
in vec2 vertexTexCoord2;
in vec4 vertexColor;
uniform mat4 mvp;
// Of a moving piece, or the identity.
uniform mat4 matModel;
uniform float clock;
// 1 while drawn into the shadow map, for the glass and flames to leave out.
uniform float casting;
out vec3 normal;
out vec4 color;
out float depth;
out vec3 world;
out vec3 local;
out vec3 extent;
out vec2 still;
// 1 at one corner of the triangle, for wires.glsl.
out vec3 corner;
// Meters along the wall and up it, and the light baked at the corner.
out vec2 uv;
out vec2 baked;

const float kGlass = 4.0;
const float kPane = 5.0;
const float kFlame = 12.0;
const float kStained = 18.0;
const float kStainedPane = 19.0;

bool Is(float stuff) {
  return abs(vertexColor.a * 255.0 - (8.0 * stuff + 4.0)) < 4.0;
}

void main() {
  vec3 at = vertexPosition;
  // A flame leans about by the height, which the uv has.
  if (Is(kFlame)) {
    float seed = at.x * 1.7 + at.z * 2.3;
    at.x += vertexTexCoord.y * vertexTexCoord.y * 0.05 *
            sin(clock * 7.0 + seed);
    at.z += vertexTexCoord.y * vertexTexCoord.y * 0.05 *
            sin(clock * 5.3 + seed * 1.3);
  }
  normal = mat3(matModel) * vertexNormal;
  color = vertexColor;
  local = at;
  extent = vec3(0.0);
  still = vec2(0.0);
  world = (matModel * vec4(at, 1.0)).xyz;
  uv = vertexTexCoord;
  baked = vertexTexCoord2;
  gl_Position = mvp * vec4(at, 1.0);
  depth = gl_Position.w;
  if (casting > 0.0 && (Is(kGlass) || Is(kPane) || Is(kFlame) ||
                        Is(kStained) || Is(kStainedPane))) {
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
  }
  int nth = gl_VertexID % 3;
  corner = vec3(nth == 0, nth == 1, nth == 2);
}
