#version 330
// Waves: three of them, each its own way and length, raise and lower each
// corner of the sea, less where it's shallow.

in vec3 vertexPosition;
uniform mat4 matModel;
uniform mat4 matView;
uniform mat4 matProjection;
uniform vec3 eye;
uniform float seconds;
uniform sampler2D ground;
uniform float halfSize;
uniform float cell;
uniform float height;
uniform float wavelength;
uniform float pace;
out vec3 world;
out float depth;
// From the ground up to the water, at each pixel.
out float gap;
// How deep the still sea is, at each pixel, as the ground under each triangle
// is flat.
out float under;
// How high up its wave that corner is, from 0 at the bottom to 1 at the top.
flat out float crest;

const vec2 kWays[3] = vec2[](vec2(1.0, 0.35), vec2(-0.45, 1.0),
                             vec2(0.6, -0.8));
// Each one's length, as a share of the longest's.
const float kLengths[3] = float[](1.0, 0.71, 0.53);

void main() {
  world = (matModel * vec4(vertexPosition, 1.0)).xyz;
  // The corner of the ground's cells under this corner of the sea, which is
  // the edge's past the edge of the terrain.
  ivec2 corner = clamp(ivec2(round((world.xz + halfSize) / cell)), 0,
                       textureSize(ground, 0).x - 1);
  float bottom = texelFetch(ground, corner, 0).r;
  under = world.y - bottom;
  // Far away, a cell is a few pixels, and waves that small only flicker.
  float calm = 1.0 - smoothstep(40.0, 100.0, distance(world.xz, eye.xz));
  // In the shallows, waves lap at the shore.
  calm *= mix(0.25, 1.0, smoothstep(0.0, 2.5, under));
  float wave = 0.0;
  for (int i = 0; i < 3; ++i) {
    vec2 way = normalize(kWays[i]);
    float k = 6.2831853 / (wavelength * kLengths[i]);
    // Each moves as fast as a wave of its length does at sea, at its pace.
    float phase = dot(way, world.xz) * k + seconds * pace * sqrt(9.8 * k);
    wave += sin(phase) / 3.0;
  }
  crest = 0.5 + 0.5 * wave;
  world.y += height * calm * wave;
  gap = world.y - bottom;
  gl_Position = matProjection * matView * vec4(world, 1.0);
  depth = gl_Position.w;
}
