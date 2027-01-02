#version 330
// The tiles of a force field. ForceFields::Lay in force_fields.cc has the mesh,
// around the middle of the foot. A tile moves and turns as a whole.

in vec3 vertexPosition;
in vec3 vertexNormal;
in vec2 vertexTexCoord;
// The middle of the tile, and the share of the health that it needs.
in vec4 vertexTangent;
uniform mat4 mvp;
uniform mat4 matModel;
uniform float height;
// From 0 to 1, how far up the wall has risen.
uniform float risen;
// Seconds since it broke, or 0.
uniform float burst;
// Where a hit landed, from the middle of the foot, and the age from 0 to 1.
uniform vec4 rings[4];
out vec3 world;
out vec3 normal;
out vec2 within;
out float depth;
// From 0 at the foot to 1 at the top.
flat out float up;
flat out float dice;
// How bright the hits and the rise make it, and from 1 to 0 as it goes out.
flat out float flash;
flat out float left;

const float kTurn = 6.2831853;

float Dice(float n) {
  return fract(sin(n * 12.9898) * 43758.5453);
}

void main() {
  vec3 middle = vertexTangent.xyz;
  dice = vertexTangent.w;
  up = middle.y / height;
  within = vertexTexCoord;
  vec3 off = vertexPosition - middle;
  vec3 out_ = normalize(vec3(middle.x, 0.0, middle.z));

  // A tile unfolds as the edge of the rise goes over it.
  float open = smoothstep(0.0, 0.1, risen * 1.1 - up);
  flash = open * (1.0 - smoothstep(0.1, 0.35, risen * 1.1 - up)) *
          step(risen, 0.999);
  // The rings widen over 9 m, and push the tiles in where they pass.
  float pushed = 0.0;
  for (int k = 0; k < 4; ++k) {
    float age = rings[k].w;
    float away = distance(middle, rings[k].xyz);
    float ring = exp(-1.6 * abs(away - 9.0 * age)) * max(1.0 - age, 0.0);
    flash += ring;
    pushed += ring;
  }

  // Broken, a tile waits for a moment that goes up the wall, and then flies.
  float wait = 0.25 * up + 0.12 * Dice(dice + 3.0);
  float flown = max(burst - wait, 0.0);
  left = 1.0 - smoothstep(0.35, 1.0 + 0.2 * Dice(dice + 5.0), flown);
  flash += step(0.0001, burst) * exp(-7.0 * flown);
  float spin = flown * (2.0 + 6.0 * Dice(dice + 7.0));
  vec3 axis = normalize(vec3(Dice(dice + 1.0), Dice(dice + 2.0), Dice(dice)) -
                        0.5);
  off = off * cos(spin) + cross(axis, off) * sin(spin) +
        axis * dot(axis, off) * (1.0 - cos(spin));
  vec3 way = out_ * (2.5 + 4.0 * Dice(dice + 9.0)) +
             vec3(Dice(dice + 11.0) - 0.5, 1.2 * Dice(dice + 13.0),
                  Dice(dice + 15.0) - 0.5) * 3.0;
  middle += flown * way - vec3(0.0, 4.9 * flown * flown, 0.0) -
            0.18 * pushed * out_;
  middle.y = max(middle.y, 0.15);

  vec3 at = middle + open * off;
  world = (matModel * vec4(at, 1.0)).xyz;
  normal = vertexNormal;
  gl_Position = mvp * vec4(at, 1.0);
  depth = gl_Position.w;
}
