#version 330
// A gate's magic in three flat tones with an edge of ink. It gives its own light,
// which leaves it the same by day and by night.

in vec3 world;
in vec3 normal;
in vec3 where;
in vec3 corner;
in float depth;
flat in float part;
uniform vec3 tint;
uniform vec3 shade;
uniform vec3 spark;
uniform vec3 eye;
uniform vec3 chest;
uniform float opens;
uniform float phase;
uniform float anger;
uniform float hot;
uniform vec3 fogColor;
uniform float fogNear;
uniform float fogFar;
out vec4 pixel;

#include "wires.glsl"

#include "style.glsl"

const float kWhip = 1.0;
const float kCore = 2.0;
const float kShard = 3.0;

void main() {
  // Triangles across the opening, such as those of a bolt.
  vec3 way = chest - eye;
  float far = max(length(way), 0.01);
  float along = dot(world - eye, way) / far;
  float gap = opens * smoothstep(0.4, 1.6, far - along);
  if (length(world - eye - way * along / far) < 0.6 * gap) {
    discard;
  }
  vec3 facing = normalize(normal);
  vec3 view = normalize(eye - world);
  float toward = dot(facing, view);
  vec3 ink = 0.25 * shade;
  vec3 color;
  float mark = 1.0;
  if (part <= kWhip) {
    // Tones whose edges run along the strand, as a knife cuts them.
    float cut = StyleNoise(vec3(26.0 * where.x, 2.6 * where.y, 7.0 * part)) - 0.5;
    float light = 0.5 * facing.y + 0.25 * toward + 0.45 * where.z +
                  0.3 * where.y + 0.5 * cut;
    color = mix(shade, tint, step(0.16, light));
    color = mix(color, spark, step(0.92, light));
    color = mix(ink, color, step(0.22, toward));
  } else if (part == kCore) {
    // Cracks of light that run over the dark.
    vec3 at = 5.0 * facing + vec3(0.0, 0.0, 0.7 * phase);
    float vein = abs(StyleNoise(at) - 0.5) + 0.25 * abs(StyleNoise(2.0 * at) - 0.5);
    vec3 body = mix(ink, 1.35 * mix(tint, spark, step(0.35, toward)), step(0.5, hot));
    color = mix(body, spark, 1.0 - step(0.035 + 0.03 * anger, vein));
  } else if (part == kShard) {
    color = facing.y > 0.0 ? spark : tint;
  } else {
    color = 1.25 * spark;
  }
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  fog = StyledFog(fog, world.y, depth);
  vec3 shown = Wired(mix(color, fogColor, fog), tint, corner,
                     Behind(world.xz), fog);
  pixel = vec4(shown, mark);
}
