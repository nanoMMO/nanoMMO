#version 330
// Lit face by face, as the rest of the world is low-poly too.

in vec3 world;
in vec3 corner;
in vec3 puffed;
uniform vec3 eye;
uniform vec3 sun;
uniform vec3 clouds;
// From below, by a low sun or by lava.
uniform vec3 under;
uniform vec3 horizon;
uniform float fadeNear;
uniform float fadeFar;
out vec4 pixel;

#include "wires.glsl"
#include "style.glsl"

void main() {
  // A face too small for a pixel gives NaN, which the bloom would spread.
  vec3 across = cross(dFdx(world), dFdy(world));
  float size = length(across);
  vec3 normal = size > 1e-10 ? across / size : vec3(0.0, 1.0, 0.0);
  float sunlit = max(dot(normal, normalize(sun)), 0.0);
  vec3 color = clouds * (0.62 + 0.1 * normal.y + 0.42 * sunlit);
  color = StyledCloud(color, clouds, puffed, normalize(sun));
  float below = max(dot(normal, normalize(vec3(sun.x, -0.6, sun.z))), 0.0);
  color += under * (0.12 + 0.75 * below);
  float far = smoothstep(fadeNear, fadeFar, length(world.xz - eye.xz));
  pixel = vec4(Wired(mix(color, horizon, far), clouds, corner,
                     Behind(world.xz), far),
               1.0);
}
