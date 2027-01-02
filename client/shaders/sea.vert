#version 330
// Three waves raise and lower each corner of the sea, less where it's shallow.

in vec3 vertexPosition;
uniform mat4 matModel;
uniform mat4 matView;
uniform mat4 matProjection;
uniform vec3 eye;
uniform sampler2D ground;
// Of the land.
uniform vec2 northwest;
uniform float cell;
// Whether necks and dykes go up to the terrain's edge.
uniform bool joined;
// The borders to the west, north, east and south, far out where it's open.
uniform vec4 territory;
// The borders at which the waves end, and the meters over which they go down.
uniform vec4 stilled;
uniform float stills;
out vec3 world;
out float depth;
// From the ground up to the water.
out float gap;
// Of the still sea.
out float under;
// From 0 at the bottom of the wave to 1 at the top.
flat out float crest;
out vec3 corner;

// Meters from the edge of a joined land, where a dyke can end, over which the
// bottom goes down to kOpen.
const float kSinks = 4.0;
const float kOpen = -12.0;

#include "waves.glsl"

void main() {
  world = (matModel * vec4(vertexPosition, 1.0)).xyz;
  // The next land's sea goes on from the border.
  world.xz = clamp(world.xz, territory.xy, territory.zw);
  // The ground's corner under this one, or the terrain's edge past it.
  int cells = textureSize(ground, 0).x - 1;
  vec2 corners = (world.xz - northwest) / cell;
  ivec2 nearest = clamp(ivec2(round(corners)), 0, cells);
  float bottom = texelFetch(ground, nearest, 0).r;
  if (joined) {
    vec2 past = max(-corners, corners - float(cells)) * cell;
    bottom = mix(bottom, kOpen, smoothstep(0.0, kSinks, max(past.x, past.y)));
  }
  under = world.y - bottom;
  // Far away, waves that small would flicker.
  float calm = 1.0 - smoothstep(40.0, 100.0, distance(world.xz, eye.xz));
  calm *= mix(0.25, 1.0, smoothstep(0.0, 2.5, under));
  vec4 away = vec4(world.xz - stilled.xy, stilled.zw - world.xz);
  calm *= smoothstep(0.0, stills, min(min(away.x, away.y),
                                      min(away.z, away.w)));
#ifdef JOINED
  vec3 shares = SharesAt(world.z);
  float wave = 0.0;
  float lift = 0.0;
  for (int i = 0; i < 3; ++i) {
    if (shares[i] > 0.0) {
      float one = WaveOf(world.xz, swells[i].y, swells[i].z);
      wave += shares[i] * one;
      lift += shares[i] * swells[i].x * one;
    }
  }
  world.y += calm * lift;
#else
  float wave = WaveOf(world.xz, wavelength, pace);
  world.y += height * calm * wave;
#endif
  crest = 0.5 + 0.5 * wave;
  gap = world.y - bottom;
  gl_Position = matProjection * matView * vec4(world, 1.0);
  depth = gl_Position.w;
  int nth = gl_VertexID % 3;
  corner = vec3(nth == 0, nth == 1, nth == 2);
}
