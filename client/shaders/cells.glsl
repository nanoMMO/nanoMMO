// Places a cell of the corruption. The mesh has a box per cell, with the state
// in the attributes that a mesh without blended bones leaves free.

in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
// On the face, from the middle.
in vec2 vertexTexCoord;
// Half the size of the face.
in vec2 vertexTexCoord2;
// Middle of the cell and the grid pitch.
in vec4 vertexTangent;
// Random number, growth at which it appears, the outward axis from 1 to 3 with
// a sign, plus 3 for a loose cell, and the distance that it comes out as it
// appears.
// in vec4 vertexBoneWeights, from the including file.
uniform float clock;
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

// Pitches that a cell is out by. A block of cells comes out by one, and so does
// a single cell.
float CellOut(float block, float own, float n) {
  return step(CellRoll(own, n), 0.006) + step(CellRoll(block, n), 0.06);
}

// The position in the mesh. `phase` is an offset in time, for no two bodies to
// change at once. All are from 0 to 1.
vec3 PlacedCell(float phase, float grown, float dissolve) {
  float own = vertexBoneWeights.x;
  float pitch = max(vertexTangent.w, 1e-3);
  vec3 middle = vertexTangent.xyz;
  vec3 off = vertexPosition - middle;
  float nth = abs(vertexBoneWeights.z);
  bool loose = nth > 3.5;
  nth -= loose ? 3.0 : 0.0;
  vec3 outward = sign(vertexBoneWeights.z) *
                 vec3(nth < 1.5, nth > 1.5 && nth < 2.5, nth > 2.5);
  if (loose) {
    middle += outward * pitch *
              floor(1.8 * sin(0.4 * clock + 40.0 * own) + 0.5);
  } else {
    // Blocks are 8 pitches wide and 16 long.
    float block = floor(dot(middle, abs(outward.yzx)) / (8.0 * pitch)) +
                  13.0 * floor(dot(middle, abs(outward.zxy)) / (16.0 * pitch));
    block = fract(0.37 * block) + 0.01 * block;
    float t = clock / kStill + phase;
    float n = floor(t);
    float moved =
        min(floor(fract(t) * kStill / kStep) + 1.0, kSteps) / kSteps;
    middle += outward * vertexTangent.w *
              mix(CellOut(block, own, n - 1.0), CellOut(block, own, n), moved);
  }
  float risen = clamp((grown * 1.06 - vertexBoneWeights.y) / 0.06, 0.0, 1.0);
  risen = floor(risen * 3.0) / 3.0;
  if (risen <= 0.0 || own < dissolve) {
    return vec3(0.0, -1e4, 0.0);
  }
  middle -= outward * (1.0 - risen) * vertexBoneWeights.w;
  return middle + off;
}

// After gl_Position is set.
void Cell(vec3 at, vec3 along, vec3 tint) {
  normal = along;
  world = at;
  face = vertexTexCoord;
  extent = vertexTexCoord2;
  color = vec4(vertexColor.rgb * tint, vertexColor.a);
  dice = vertexBoneWeights.x;
  depth = gl_Position.w;
}
