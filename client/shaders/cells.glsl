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
// Of the draw call, from 0 to 1, for no two to change at once.
uniform float phase;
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

// Seconds between two changes, and the length of a change in steps of kStep.
const float kStill = 5.5;
const float kStep = 1.0 / 12.0;
const float kSteps = 2.0;

float CellRoll(float seed, float n) {
  return fract(sin(seed * 127.1 + n * 11.7) * 4375.85);
}

// Pitches that a cell is out by. A row sinks by one, and a single cell slides
// out by one.
float CellOut(float row, float own, float n) {
  return step(CellRoll(own, n), 0.006) - step(CellRoll(row, n), 0.07);
}

vec3 PlacedCell() {
  float own = vertexBoneWeights.x;
  float pitch = vertexTangent.w;
  vec3 middle = vertexTangent.xyz;
  vec3 off = vertexPosition - middle;
  float nth = abs(vertexBoneWeights.z);
  vec3 outward = sign(vertexBoneWeights.z) *
                 vec3(nth < 1.5, nth > 1.5 && nth < 2.5, nth > 2.5);
  // Rows are 5 pitches wide and 20 long.
  vec3 side = abs(outward.yzx);
  vec3 third = abs(outward.zxy);
  float row = floor(dot(middle, side) / (5.0 * pitch)) +
              13.0 * floor(dot(middle, third) / (20.0 * pitch));
  row = fract(0.37 * row) + 0.01 * row;
  float t = clock / kStill + phase;
  float n = floor(t);
  float moved = min(floor(fract(t) * kStill / kStep) + 1.0, kSteps) / kSteps;
  middle += outward * pitch *
            mix(CellOut(row, own, n - 1.0), CellOut(row, own, n), moved);
  float risen = clamp((grown * 1.06 - vertexBoneWeights.y) / 0.06, 0.0, 1.0);
  risen = floor(risen * 3.0) / 3.0;
  if (risen <= 0.0 || own < dissolve) {
    return vec3(0.0, -1e4, 0.0);
  }
  middle -= outward * (1.0 - risen) * vertexBoneWeights.w;
  return middle + off;
}

void Cell(mat4 skin) {
  vec4 at = skin * vec4(PlacedCell(), 1.0);
  normal = mat3(matNormal) * mat3(skin) * vertexNormal;
  world = (matModel * at).xyz;
  face = vertexTexCoord;
  extent = vertexTexCoord2;
  color = vertexColor;
  dice = vertexBoneWeights.x;
  gl_Position = mvp * at;
  depth = gl_Position.w;
  gl_Position += sink;
}
