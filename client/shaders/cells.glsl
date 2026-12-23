// Places a cell of the corruption. The mesh has a box per cell, with its state
// in the attributes that a mesh without blended bones leaves free.

in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
// On the face, from its middle.
in vec2 vertexTexCoord;
// Half the size of the face.
in vec2 vertexTexCoord2;
// Middle of the cell and its grid pitch.
in vec4 vertexTangent;
in vec4 vertexBoneIndices;
// Random number, growth at which it appears, the outward axis from 1 to 3 with
// its sign, and the distance that it comes out as it appears.
in vec4 vertexBoneWeights;
uniform mat4 mvp;
uniform mat4 matModel;
uniform mat4 matNormal;
uniform vec4 sink;
uniform float clock;
// Both from 0 to 1.
uniform float grown;
uniform float dissolve;
out vec3 normal;
out vec3 world;
out vec2 face;
out vec2 extent;
out float depth;
flat out vec4 color;
flat out float dice;

// Seconds per slot, in which a few cells move, in steps of kStep.
const float kSlot = 1.9;
const float kStep = 1.0 / 12.0;

float CellRoll(float seed, float n) {
  return fract(sin(seed * 127.1 + n * 11.7) * 4375.85);
}

// Whether a cell stands one pitch further out during a slot.
float CellOut(float seed, float n) {
  return step(CellRoll(seed, n), 0.05);
}

vec3 PlacedCell(out vec3 facing) {
  float own = vertexBoneWeights.x;
  vec3 middle = vertexTangent.xyz;
  vec3 off = vertexPosition - middle;
  facing = vertexNormal;
  float nth = abs(vertexBoneWeights.z);
  vec3 outward = sign(vertexBoneWeights.z) *
                 vec3(nth < 1.5, nth > 1.5 && nth < 2.5, nth > 2.5);
  float t = clock / kSlot + 17.0 * own;
  float n = floor(t);
  float steps = floor(fract(t) * kSlot / kStep);
  middle += outward * vertexTangent.w * 0.5 *
            mix(CellOut(own, n - 1.0), CellOut(own, n),
                min(steps + 1.0, 3.0) / 3.0);
  // Half a turn about a side, after which the box is as it was.
  if (CellRoll(own, n + 0.5) < 0.012 && steps < 6.0) {
    float turn = 3.14159265 * (steps + 1.0) / 6.0;
    vec3 side = outward.yzx;
    vec3 third = cross(outward, side);
    vec2 way = vec2(cos(turn), sin(turn));
    vec3 was = vec3(dot(off, outward), dot(off, side), dot(off, third));
    off = outward * (way.x * was.x - way.y * was.z) + side * was.y +
          third * (way.y * was.x + way.x * was.z);
    vec3 faced =
        vec3(dot(facing, outward), dot(facing, side), dot(facing, third));
    facing = outward * (way.x * faced.x - way.y * faced.z) + side * faced.y +
             third * (way.y * faced.x + way.x * faced.z);
  }
  float risen = clamp((grown * 1.06 - vertexBoneWeights.y) / 0.06, 0.0, 1.0);
  risen = floor(risen * 3.0) / 3.0;
  if (risen <= 0.0 || own < dissolve) {
    return vec3(0.0, -1e4, 0.0);
  }
  middle -= outward * (1.0 - risen) * vertexBoneWeights.w;
  return middle + off;
}

void Cell(mat4 skin) {
  vec3 facing;
  vec4 at = skin * vec4(PlacedCell(facing), 1.0);
  normal = mat3(matNormal) * mat3(skin) * facing;
  world = (matModel * at).xyz;
  face = vertexTexCoord;
  extent = vertexTexCoord2;
  color = vertexColor;
  dice = vertexBoneWeights.x;
  gl_Position = mvp * at;
  depth = gl_Position.w;
  gl_Position += sink;
}
