#version 330
// Lit by the sun face by face, from the faces' own slopes, as everything else
// in the world is low-poly too, and fading into the horizon far away.

in vec3 world;
uniform vec3 eye;
uniform vec3 sun;
uniform vec3 clouds;
uniform vec3 horizon;
uniform float fadeNear;
uniform float fadeFar;
out vec4 pixel;

void main() {
  // A face too small for a pixel has no slope to speak of, and normalizing
  // nothing gives NaN, which the bloom would spread over the whole picture.
  vec3 across = cross(dFdx(world), dFdy(world));
  float size = length(across);
  vec3 normal = size > 1e-10 ? across / size : vec3(0.0, 1.0, 0.0);
  float sunlit = max(dot(normal, normalize(sun)), 0.0);
  vec3 color = clouds * (0.62 + 0.1 * normal.y + 0.42 * sunlit);
  float far = smoothstep(fadeNear, fadeFar, length(world.xz - eye.xz));
  pixel = vec4(mix(color, horizon, far), 1.0);
}
