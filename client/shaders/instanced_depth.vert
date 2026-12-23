#version 330
in vec3 vertexPosition;
uniform mat4 mvp;

#include "instances.glsl"

void main() {
  gl_Position =
      mvp * vec4(PlaceAt(InstancePlace(), vertexPosition), 1.0);
}
