#version 330
// Still smoke behind the HUD's text, shaded in chalk as in chalk.frag. In
// points from the top left of the screen.

in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
// Tiling noise, four octaves in red and one in green.
uniform sampler2D noise;
// Height of the frame in pixels, and the pixels of a point.
uniform vec2 screen;
// Top left and size.
uniform vec4 box;
// Center of the smoke as a share of the box.
uniform vec2 anchor;
out vec4 pixel;

const vec3 kSmoke = vec3(0.086, 0.067, 0.059);
const vec3 kChalk = vec3(0.95, 0.91, 0.83);

float Cloud(vec2 p) { return texture(noise, p / 8.0).r; }

float Noise(vec2 p) { return texture(noise, p / 32.0).g; }

float Strokes(vec2 p, vec2 along, float apart, float seed) {
  float u = dot(p, along);
  float v = dot(p, vec2(-along.y, along.x));
  v += 1.6 * (Noise(vec2(u * 0.018, v * 0.03) + seed) - 0.5) * apart;
  float line = floor(v / apart);
  float own = fract(sin(line * 12.9898 + seed) * 43.7585);
  float off = abs(fract(v / apart) - 0.5 - 0.3 * (own - 0.5));
  float thick = 0.12 + 0.2 * Noise(vec2(u * 0.045 + own * 40.0, line));
  float down = smoothstep(0.22, 0.42, Noise(vec2(u * 0.014 + own * 90.0,
                                                 line * 1.7 + seed)));
  return down * (1.0 - smoothstep(thick - 0.1, thick + 0.12, off));
}

void main() {
  vec2 at = vec2(gl_FragCoord.x, screen.x - gl_FragCoord.y) / screen.y;
  vec2 share = (at - box.xy) / box.zw;
  float out_by = length((share - anchor) / max(anchor, 1.0 - anchor));

  vec2 p = at * vec2(0.0052, 0.0092);
  float warp = Cloud(p * 0.7 + 3.0);
  float body = Cloud(p * 1.6 + 2.2 * vec2(warp, 1.0 - warp));
  // Whole at the center, behind the text, and ragged toward the edges.
  float ragged = smoothstep(0.1, 0.75, out_by);
  float away = 1.05 * out_by +
               ragged * (1.3 * (warp - 0.5) + 0.7 * (body - 0.5));
  float thick = (1.0 - smoothstep(0.25, 1.0, away)) *
                (1.0 - smoothstep(0.8, 1.0, out_by));
  float amount = thick * (0.5 + 0.8 * body);

  float shade = smoothstep(0.03, 0.22, amount) *
                (1.0 - 0.8 * smoothstep(0.2, 0.62, amount));
  float strokes = Strokes(at, vec2(0.82, -0.57), 5.5, 3.0);
  strokes = max(strokes, smoothstep(0.46, 0.56, warp) *
                Strokes(at, vec2(0.954, -0.3), 7.0, 17.0));
  strokes *= shade * smoothstep(0.25, 0.6, Noise(at * 1.35));
  float cover = smoothstep(0.0, 0.6, amount) * (0.72 + 0.4 * body);
  vec3 color = mix(kSmoke * (0.7 + 0.6 * body), kChalk, 0.3 * strokes);
  pixel = vec4(color, clamp(cover + 0.2 * strokes, 0.0, 1.0) * fragColor.a);
}
