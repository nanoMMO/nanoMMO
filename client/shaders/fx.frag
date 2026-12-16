#version 330
// Light is brighter than white, so that it blooms, and fades into the fog.

in vec4 color;
in float depth;
uniform float fogNear;
uniform float fogFar;
out vec4 pixel;

const float kBright = 3.0;

void main() {
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  pixel = vec4(color.rgb * kBright, color.a * (1.0 - fog));
}
