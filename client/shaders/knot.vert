#version 330
// The strands, core, shards and bolts of a gate's magic. Knots in knots.cc
// builds one mesh for all gates, and this places it anew on each frame.

// Strand:  how far along its tongue, then the cosine and sine round it. The
//          second tongue has 0.5 more for its number.
// Core:    a direction. Shard: a corner. Bolt: how far along it, and a side.
in vec3 vertexPosition;
// The part, as below, and its number.
in vec2 vertexTexCoord;
in vec4 vertexTangent;
uniform mat4 mvp;
uniform mat4 matModel;
// Seconds of movement, which run faster with `anger`.
uniform float phase;
// From 0 to 1, by how close a player is and by how much of a figure is inside.
uniform float anger;
uniform float gulp;
// The camera and the direction of the figure going in, relative to the knot.
uniform vec3 eyeAt;
uniform vec3 toward;
// The player's chest, relative to the knot. How far a knot between the camera and
// the chest opens, in meters, 0 for not at all.
uniform vec3 chestAt;
uniform float opens;
out vec3 world;
out vec3 normal;
// How far along a strand, how far across it, and how near to the camera from the
// middle of the knot, in meters.
out vec3 where;
out vec3 corner;
out float depth;
flat out float part;

const float kStrand = 0.0;
const float kWhip = 1.0;
const float kCore = 2.0;
const float kShard = 3.0;
const float kBolt = 4.0;

const float kTurn = 6.2831853;
// Thickness of a strand by its width.
const float kFlat = 0.36;
// In meters. A crystal is this far across and up from the knot's middle.
const vec3 kCrystal = vec3(3.0, 2.55, 3.0);

float Dice(float n) {
  return fract(sin(n * 12.9898) * 43758.5453);
}

vec3 Way(float n) {
  float up = 2.0 * Dice(n) - 1.0;
  float round = kTurn * Dice(n + 5.3);
  return vec3(sqrt(1.0 - up * up) * vec2(cos(round), sin(round)), up).xzy;
}

// Meters to keep clear round the line from the camera to the chest, and `off`, the
// way from the line to `at`.
float Gap(vec3 at, out vec3 off) {
  vec3 way = chestAt - eyeAt;
  float far = max(length(way), 0.01);
  way /= far;
  float along = dot(at - eyeAt, way);
  off = at - eyeAt - along * way;
  return opens * smoothstep(0.4, 1.6, far - along) * smoothstep(0.0, 1.0, along);
}

vec3 Aside(vec3 at) {
  vec3 off;
  float gap = Gap(at, off);
  return at + off * (sqrt(1.0 + gap * gap / max(dot(off, off), 1e-6)) - 1.0);
}

// Share of the width that is left close to the camera.
float Clear(vec3 at) {
  return smoothstep(0.7, 2.6, distance(at, eyeAt));
}

// Bends a height that would go under the platform to stay above it.
float Over(float y) {
  const float kFloor = -1.75;
  const float kSoft = 0.5;
  return kFloor + kSoft * log(1.0 + exp((y - kFloor) / kSoft));
}

// How far out a strand or a whip is over one beat, with a fast start and a slow
// return.
float Thrown(float age) {
  return smoothstep(0.0, 0.14, age) * (1.0 - smoothstep(0.38, 0.86, age));
}

// One of two tongues that follow each other round a closed loop, broad near the
// head, with a tail that bends outward. One stretch of the loop at a time leaves
// the knot. `w` is half the width.
vec4 Strand(float number, float tail) {
  float i = floor(number);
  float u = fract(number) + 0.5 * tail;
  float t = phase + 0.4 * sin(phase * 2.3 + i * 1.9);
  float turn = kTurn * u;
  float hand = mod(i, 2.0) < 0.5 ? 1.0 : -1.0;
  float a = turn * (1.0 + mod(i, 2.0)) + hand * (0.8 + 0.13 * i) * t + i * 1.3;
  float b = turn * (2.0 + mod(i, 2.0)) + 0.9 * t + i * 2.1;
  float ring = 0.84 + 0.22 * cos(b);
  vec3 at = vec3(ring * cos(a), 0.34 * sin(b), ring * sin(a));
  float roll = i * 1.05 + 0.5 * sin(0.7 * t + i);
  float tip = i * 0.9 + 0.31 * t;
  at.yz = mat2(cos(roll), sin(roll), -sin(roll), cos(roll)) * at.yz;
  at.xy = mat2(cos(tip), sin(tip), -sin(tip), cos(tip)) * at.xy;
  float wild = 0.07 + 0.08 * anger;
  at += wild * vec3(sin(3.0 * turn + 2.9 * t + i),
                    sin(2.0 * turn - 3.7 * t + 2.0 * i),
                    cos(3.0 * turn + 3.3 * t + 3.0 * i));
  at *= 1.0 + (0.3 + 0.35 * anger) * tail * tail * tail;
  float beat = 0.5 * phase + 7.0 * Dice(i + 1.0);
  float apart = abs(fract(u - Dice(3.1 * floor(beat) + i) + 0.5) - 0.5);
  float torn = Thrown(fract(beat));
  at *= 1.0 + (0.55 + 0.45 * anger) * torn * exp(-60.0 * apart * apart);
  float wide = 0.34 * sin(0.5 * kTurn * pow(tail, 0.6));
  wide *= 0.85 + 0.2 * sin(5.0 * turn - 4.0 * t + i);
  at *= vec3(1.12, 1.28, 1.12) * (1.0 + 0.25 * gulp);
  at.y = Over(at.y);
  at = Aside(at);
  return vec4(at, wide * Clear(at));
}

// An arm that shoots out of the core, comes loose at its foot and returns.
vec4 Whip(float i, float u) {
  float beat = (0.62 + 0.09 * i) * phase + 0.37 * i;
  float nth = floor(beat);
  float age = fract(beat);
  vec3 way = Way(17.0 * i + nth);
  way.y = abs(way.y) * 0.9 - 0.25;
  way = normalize(mix(normalize(way), toward, 0.85 * gulp));
  float out_to = Thrown(age) * (1.1 + 0.55 * anger + 0.3 * Dice(nth + i));
  out_to = mix(out_to, 1.9 * smoothstep(0.0, 0.3, gulp), step(0.01, gulp));
  vec3 side = normalize(cross(way, vec3(0.31, 0.9, 0.29)));
  vec3 over = cross(side, way);
  float lash = 0.34 * u * u * (1.0 - 0.6 * gulp);
  vec3 at = way * (0.42 + out_to * u) +
            side * lash * sin(5.5 * u - 9.0 * age + i) +
            over * lash * cos(4.5 * u - 7.0 * age + 2.0 * i);
  at.y = Over(at.y);
  at = Aside(at);
  float loose = smoothstep(0.42, 0.7, age) * (1.0 - gulp);
  float thick = 0.2 * pow(1.0 - u, 0.65) * smoothstep(0.05, 0.4, out_to) *
                smoothstep(0.55 * loose - 0.08, 0.55 * loose + 0.1, u + 0.02);
  return vec4(at, thick * Clear(at));
}

void main() {
  part = vertexTexCoord.x;
  float i = vertexTexCoord.y;
  vec3 at;
  where = vec3(0.0);
  if (part == kStrand || part == kWhip) {
    float u = vertexPosition.x;
    const float kNear = 0.012;
    vec4 here = part == kStrand ? Strand(i, u) : Whip(i, u);
    vec3 ahead = part == kStrand
                     ? Strand(i, u + kNear).xyz - here.xyz
                     : Whip(i, min(u + kNear, 1.0)).xyz -
                           Whip(i, u - kNear).xyz;
    ahead = normalize(ahead + vec3(0.0, 1e-5, 0.0));
    vec3 beside = normalize(cross(ahead, here.xyz + vec3(0.013, 0.0, 0.021)));
    vec3 over = cross(beside, ahead);
    // A ribbon with its broad side out, which rolls as it goes.
    float roll = 0.7 * sin(9.0 * u + 1.3 * phase + i);
    vec3 broad = cos(roll) * beside + sin(roll) * over;
    vec3 thin = cos(roll) * over - sin(roll) * beside;
    normal = normalize(kFlat * vertexPosition.y * broad + vertexPosition.z * thin);
    at = here.xyz + here.w * (vertexPosition.y * broad +
                              kFlat * vertexPosition.z * thin);
    where = vec3(u, vertexPosition.y, 0.0);
  } else if (part == kCore) {
    // Spikes, in new places nine times a second.
    vec3 way = vertexPosition;
    float beat = floor(9.0 * phase);
    float spike = pow(Dice(dot(way, vec3(17.0, 59.0, 83.0)) + beat), 5.0);
    float swell = sin(5.0 * way.x + 3.0 * phase) * sin(4.0 * way.y - 2.3 * phase);
    normal = way;
    at = way * (0.56 + 0.07 * swell + 0.42 * spike + 0.12 * anger + 0.5 * gulp);
    // Shrinks to nothing on the line to the chest.
    vec3 off;
    float gap = Gap(vec3(0.0), off);
    at *= 1.0 - gap / max(opens, 0.01) * (1.0 - smoothstep(0.8, 2.4, length(off)));
    at *= Clear(vec3(0.0));
  } else if (part == kShard) {
    float beat = (0.45 + 0.4 * Dice(i)) * phase + Dice(i + 9.0);
    float age = fract(beat);
    vec3 way = Way(3.0 * i + floor(beat));
    float round = 2.4 * age * (way.y > 0.0 ? 1.0 : -1.0);
    way.xz = mat2(cos(round), sin(round), -sin(round), cos(round)) * way.xz;
    float size = 0.24 * (0.5 + Dice(i + 2.0)) * smoothstep(0.0, 0.1, age) *
                 (1.0 - age);
    float tilt = 7.0 * age + i;
    vec3 own = vertexPosition * vec3(0.75, 1.4, 0.75);
    own.xy = mat2(cos(tilt), sin(tilt), -sin(tilt), cos(tilt)) * own.xy;
    normal = normalize(vertexPosition);
    at = Aside(way * (0.7 + (1.0 + 0.5 * anger) * age) * (1.0 - 0.8 * gulp) +
               vec3(0.0, 0.5 * age * age, 0.0));
    at += size * Clear(at) * own;
  } else {
    float u = vertexPosition.x;
    float beat = (0.55 + 0.5 * anger) * 0.9 * phase + 0.41 * i;
    float nth = floor(beat) + 13.0 * i;
    float age = fract(beat);
    // Two in three light up and reach a crystal over a pillar.
    float lit = step(age, 0.13) * step(0.33, Dice(nth));
    vec3 end = kCrystal * vec3(Dice(nth + 1.0) < 0.5 ? -1.0 : 1.0, 1.0,
                               Dice(nth + 2.0) < 0.5 ? -1.0 : 1.0);
    float joint = floor(u * 9.0 + 0.5) + 31.0 * nth + 7.0 * floor(age * 24.0);
    vec3 jag = vec3(Dice(joint), Dice(joint + 0.3), Dice(joint + 0.7)) - 0.5;
    at = end * u + 0.75 * jag * sin(3.1416 * u);
    vec3 wide = normalize(cross(end, eyeAt - at));
    at += wide * vertexPosition.y * lit * 0.1 * (1.15 - u) * Clear(at);
    at = mix(vec3(0.0), at, lit);
    normal = normalize(eyeAt - at);
  }
  where.z = dot(at, normalize(eyeAt));
  world = (matModel * vec4(at, 1.0)).xyz;
  normal = mat3(matModel) * normal;
  gl_Position = mvp * vec4(at, 1.0);
  depth = gl_Position.w;
  corner = vertexTangent.xyz;
}
