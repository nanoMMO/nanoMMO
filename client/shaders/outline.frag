#version 330
// Nearly black, into the fog like the rest of the world.

in float depth;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
out vec4 pixel;

void main() {
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  pixel = vec4(mix(vec3(0.05), fogColor, fog), 1.0);
}
