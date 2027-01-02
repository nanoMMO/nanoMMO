#version 330
// Figures under water, seen from over it. A corner keeps the same place in the
// picture, with a wobble, and takes the depth of the surface over it, for what
// stands before the water to hide it.

in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
// As client/figures/corner_marks.h has it.
in vec4 vertexTangent;
uniform mat4 mvp;
uniform vec3 eye;
uniform float seconds;
// In meters, the waves' and the liquid's.
uniform float height;
out vec3 world;
out vec3 normal;
out vec3 own;
// In meters, how far under the surface.
out float under;
// How far behind the surface, as a share of the way from the eye to it.
out float behind;
// The z of the eye, which the z of a place tends to as the w does to 0.
flat out float nearest;

#include "instances.glsl"

// The mark of steel, and the mean of what SteelWear() in wear.glsl leaves.
const float kSteelMark = 6.0;
const float kDull = 0.62;
// What is left of a color that is burnt to coal.
const float kBurnt = 0.15;

void main() {
  Placed place = InstancePlace();
  world = PlaceAt(place, vertexPosition);
  normal = PlaceNormal(place, PlaceSize(place), vertexNormal);
  float charred = InstanceTexel(2).z;
  own = vertexColor.rgb * InstanceTexel(0).rgb * mix(1.0, kBurnt, charred) *
        (vertexTangent.w == kSteelMark ? kDull : 1.0);
  vec3 seen = world;
  vec3 water = InstanceTexel(3).xyz;
  under = dot(water, vec3(world.x, 1.0, world.z)) - world.y;
  float sway = 0.07 * clamp(under, 0.0, 1.5);
  seen.xz += sway * vec2(sin(world.z * 3.1 + seconds * 2.1),
                         sin(world.x * 2.7 - seconds * 1.7));
  gl_Position = mvp * vec4(seen, 1.0);
  behind = (height - seen.y) / max(eye.y - height, 0.05);
  nearest = (mvp * vec4(eye, 1.0)).z;
  // The z of a place is steep * w + nearest, which for a place on the surface
  // is linear in `seen`, and right between the corners too. By the matrix alone
  // it would lose the steps between skin and cloth to rounding.
  float steep = length(vec3(mvp[0].z, mvp[1].z, mvp[2].z)) /
                length(vec3(mvp[0].w, mvp[1].w, mvp[2].w));
  gl_Position.z = steep * gl_Position.w + nearest * (1.0 + behind);
}
