#version 330
// Flat, with ends that break up into squares.

in vec2 face;
in vec2 extent;
in float depth;
flat in float dice;
uniform float fogNear;
uniform float fogFar;
out vec4 pixel;

const float kSquare = 0.125;

void main() {
  vec2 square = floor(face / kSquare);
  float left = (extent.x - abs((square.x + 0.5) * kSquare)) / extent.x;
  float roll = fract(sin(dot(square, vec2(12.99, 78.23)) + 91.0 * dice) *
                     4375.85);
  if (left < 0.0 || roll > 3.0 * left + 0.1) {
    discard;
  }
  float far = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  pixel = vec4(vec3(0.05, 0.05, 0.065), mix(0.5, 0.68, step(0.5, dice)) *
                                            (1.0 - far));
}
