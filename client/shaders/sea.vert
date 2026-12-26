#version 330
// Three waves raise and lower each corner of the sea, less where it's shallow.

in vec3 vertexPosition;
uniform mat4 matModel;
uniform mat4 matView;
uniform mat4 matProjection;
uniform vec3 eye;
uniform float seconds;
uniform sampler2D ground;
// Of the land.
uniform vec2 northwest;
uniform float cell;
uniform float height;
uniform float wavelength;
uniform float pace;
out vec3 world;
out float depth;
// From the ground up to the water.
out float gap;
// Of the still sea.
out float under;
// From 0 at the bottom of its wave to 1 at the top.
flat out float crest;
out vec3 corner;

const vec2 kWays[3] = vec2[](vec2(1.0, 0.35), vec2(-0.45, 1.0),
                             vec2(0.6, -0.8));
// As shares of the longest's.
const float kLengths[3] = float[](1.0, 0.71, 0.53);

void main() {
  world = (matModel * vec4(vertexPosition, 1.0)).xyz;
  // The ground's corner under this one, or the terrain's edge past it.
  ivec2 nearest = clamp(ivec2(round((world.xz - northwest) / cell)), 0,
                       textureSize(ground, 0).x - 1);
  float bottom = texelFetch(ground, nearest, 0).r;
  under = world.y - bottom;
  // Far away, waves that small would flicker.
  float calm = 1.0 - smoothstep(40.0, 100.0, distance(world.xz, eye.xz));
  calm *= mix(0.25, 1.0, smoothstep(0.0, 2.5, under));
  float wave = 0.0;
  for (int i = 0; i < 3; ++i) {
    vec2 way = normalize(kWays[i]);
    float k = 6.2831853 / (wavelength * kLengths[i]);
    // As fast as a wave of its length goes in deep water, at its pace.
    float phase = dot(way, world.xz) * k + seconds * pace * sqrt(9.8 * k);
    wave += sin(phase) / 3.0;
  }
  crest = 0.5 + 0.5 * wave;
  world.y += height * calm * wave;
  gap = world.y - bottom;
  gl_Position = matProjection * matView * vec4(world, 1.0);
  depth = gl_Position.w;
  int nth = gl_VertexID % 3;
  corner = vec3(nth == 0, nth == 1, nth == 2);
}
