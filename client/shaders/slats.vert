#version 330
// Fog over corrupted ground. Upright slats that turn to the camera about the
// vertical, and shift along the grid in steps.

// Middle of a slat.
in vec3 vertexPosition;
// Corner from the middle, in meters.
in vec2 vertexTexCoord;
// Half the size.
in vec2 vertexTexCoord2;
// Random number, and growth at which it appears.
in vec3 vertexNormal;
uniform mat4 mvp;
uniform vec3 eye;
uniform float clock;
uniform float grown;
out vec2 face;
out vec2 extent;
out float depth;
flat out float dice;

const float kPitch = 0.25;

void main() {
  dice = vertexNormal.x;
  float share = clamp((grown - vertexNormal.y) / 0.12, 0.0, 1.0);
  share = floor(share * 4.0) / 4.0;
  vec3 at = vertexPosition;
  float shift = floor(2.6 * sin(0.21 * clock + 40.0 * dice) + 0.5);
  if (fract(dice * 7.0) < 0.5) {
    at.x += kPitch * shift;
  } else {
    at.z += kPitch * shift;
  }
  vec2 toward = normalize(eye.xz - at.xz + vec2(1e-4, 0.0));
  extent = vec2(vertexTexCoord2.x * share, vertexTexCoord2.y);
  face = vec2(vertexTexCoord.x * share, vertexTexCoord.y);
  at += face.x * vec3(toward.y, 0.0, -toward.x) + vec3(0.0, face.y, 0.0);
  gl_Position = mvp * vec4(at, 1.0);
  depth = gl_Position.w;
}
