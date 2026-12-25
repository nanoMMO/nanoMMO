#version 330
// Ridges, furrows and strokes of foam on water, and plates of crust on lava and
// ooze.

in vec3 world;
in vec3 normal;
in vec3 aside;
in vec2 flow;
in float fallen;
in float side;
in float spring;
in float thinned;
in float foot;
in float depth;
in vec3 corner;
uniform vec4 deep;
uniform vec4 shallow;
uniform vec4 edge;
uniform vec3 sun;
uniform vec3 sunlight;
uniform vec3 ambient;
uniform vec3 fogColor;
uniform vec3 zenith;
uniform float fogNear;
uniform float fogFar;
uniform float glint;
uniform float emission;
uniform float seconds;
uniform vec4 crust;
uniform float plate;
uniform vec4 seam;
uniform float seamGlow;
out vec4 pixel;

#include "wires.glsl"
#include "fall.glsl"

// An edge that stays sharp however near it's seen, and soft far away.
float Cut(float at, float value) {
  float soft = clamp(fwidth(value), 0.01, 0.2);
  return smoothstep(at - soft, at + soft, value);
}

void main() {
  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  // When this pixel's water left the source, which the strokes move by.
  float carried = flow.x - seconds;
  vec2 at = vec2(flow.y * 4.4, carried * 1.6);
  float streak = 0.65 * Noise(at) + 0.35 * Noise(at * 2.3 + 7.0);
  // Shorter strokes for the fast water far down, which would stretch them.
  vec2 fast = at * vec2(1.0, 4.5);
  streak = mix(streak, 0.65 * Noise(fast) + 0.35 * Noise(fast * 2.3 + 7.0),
               smoothstep(0.05, 0.3, thinned));
  float height = Strands(flow, seconds);

  float body = (1.0 - Cut(0.85, side)) * spring;
  if (thinned > 0.0) {
    // It parts into strands, and those into drops.
    float strands = Noise(vec2(flow.y * 2.1 + 11.0, carried * 0.5));
    float drops = Noise(vec2(flow.y * 5.0, carried * 7.0) + 5.0);
    float left = mix(strands, drops, 0.2 + 0.4 * thinned);
    body *= Cut(mix(-0.15, 0.88, pow(thinned, 1.4)), left);
  }
  // The foot frays into tongues of foam.
  body *= 1.0 - Cut(1.0 - 0.45 * Noise(vec2(flow.y * 4.5, carried * 3.0)),
                    foot);
  if (body < 0.3) {
    discard;
  }

  // The slope of the ridges turns the normal of the body.
  float slope = (Strands(flow + vec2(0.0, 0.12), seconds) -
                 Strands(flow - vec2(0.0, 0.12), seconds)) /
                0.24;
  vec3 facing = normalize(normal);
  if (!gl_FrontFacing) {
    facing = -facing;
  }
  facing = normalize(facing - 0.9 * fallen * slope * aside);
  float sunlit = max(dot(facing, normalize(sun)), 0.0);
  vec3 light = ambient + sunlight * (0.35 + 0.65 * sunlit);
  float shaded =
      fallen * max(1.0 - Cut(0.36, height), 0.85 * (1.0 - Cut(0.16, sunlit)));
  vec3 color;
  float alpha;
  if (plate > 0.0) {
    float crusted = smoothstep(0.5 + 0.2 * fallen, 0.68 + 0.2 * fallen,
                               streak) * crust.a;
    float hot = Noise(at * vec2(1.0, 0.6) + 21.0);
    vec3 molten = seam.rgb * mix(0.6, seamGlow, hot * hot);
    color = mix(molten * mix(1.0, 0.7, shaded), crust.rgb * light, crusted);
    alpha = body;
  } else {
    // The sky comes back off the water, as off the sea.
    vec3 water = mix(shallow.rgb, deep.rgb, 0.6) * light +
                 emission * shallow.rgb + 0.6 * glint * zenith;
    water = mix(water, 0.68 * water, shaded);
    // Strokes on the ridges, and foam all over at the foot.
    float crest = smoothstep(0.42, 0.72, height);
    float bar = mix(0.64, 0.55 - 0.3 * crest, fallen) - 0.8 * foot * foot;
    float foam = Cut(bar, streak);
    vec3 white = min(1.2 * edge.rgb * light, vec3(1.0));
    color = mix(water, mix(white, 0.7 * white + 0.25 * zenith, shaded), foam);
    alpha = body * mix(mix(0.92, 1.0, fallen), 1.0, foam);
  }
  vec3 falling = Wired(mix(color, fogColor, fog), shallow.rgb, corner,
                       Behind(world.xz), fog);
  pixel = vec4(falling, max(mix(alpha, 0.12, wired.y), wired.x));
}
