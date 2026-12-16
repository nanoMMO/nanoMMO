#version 330
in vec4 color;
in float glow;
in float depth;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
uniform float added;
out vec4 pixel;

void main() {
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  vec3 lit = color.rgb * glow;
  if (added > 0.5) {
    pixel = vec4(lit * (1.0 - fog) * color.a, 1.0);
  } else {
    pixel = vec4(mix(lit, fogColor, fog), color.a);
  }
}
