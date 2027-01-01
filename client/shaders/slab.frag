#version 330
// The charred wood of a window. In points from the top left of the screen.

in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
// Tiling noise, four octaves in red and one in green.
uniform sampler2D noise;
// Height of the frame in pixels, and the pixels of a point.
uniform vec2 screen;
// Top left and size.
uniform vec4 box;
// Offset into the noise, which gives a window a different grain.
uniform vec2 plank;
// Strength of the light on the title, from 0 to 1.
uniform float lit;
out vec4 pixel;

const vec3 kChar = vec3(0.075, 0.056, 0.048);
const vec3 kGroove = vec3(0.034, 0.024, 0.021);
const vec3 kRidge = vec3(0.196, 0.142, 0.110);
const vec3 kWorn = vec3(0.400, 0.302, 0.222);
const vec3 kEmber = vec3(0.340, 0.105, 0.034);

float Cloud(vec2 p) { return texture(noise, p / 8.0).r; }

float Noise(vec2 p) { return texture(noise, p / 32.0).g; }

void main() {
  vec2 at = vec2(gl_FragCoord.x, screen.x - gl_FragCoord.y) / screen.y - box.xy;
  vec2 far = min(at, box.zw - at);
  float inside = min(far.x, far.y);

  // The rings are contours of a height that is stretched along the plank.
  vec2 along = at * vec2(0.0021, 0.0135) + plank;
  float height = 15.0 * Cloud(along) + 0.5 * Noise(at * vec2(0.03, 0.4));
  float ring = fract(height);
  float soft = clamp(fwidth(height), 0.02, 0.5);
  float groove = 1.0 - smoothstep(0.1, 0.1 + 1.5 * soft, abs(ring - 0.5));
  float ridge = 1.0 - smoothstep(0.05, 0.05 + 1.5 * soft, abs(ring - 0.72));
  // Pores along the grain.
  float pores = smoothstep(0.66, 0.9, Noise(at * vec2(0.05, 1.1) + plank * 9.0));

  // The words are in the middle, where the grain is faint.
  float border = 1.0 - smoothstep(6.0, 74.0, inside);
  float patchy = 0.45 + 0.9 * Cloud(at * 0.006 + plank.yx);
  float cut = (0.26 + 0.74 * border) * patchy;
  vec3 color = kChar * (0.8 + 0.42 * Cloud(at * vec2(0.004, 0.02) + plank));
  color = mix(color, kGroove, 0.85 * cut * max(groove, 0.6 * pores));
  color = mix(color, kRidge, 0.42 * cut * ridge);
  color *= mix(1.0, 0.62, border * smoothstep(3.0, 22.0, inside));

  // Light from the corner of the title.
  float glow = exp(-dot(at / vec2(250.0, 120.0), at / vec2(250.0, 120.0)));
  color += lit * kEmber * glow * (0.35 + 0.4 * ridge + 0.25 * Cloud(at * 0.01));

  // The rim is worn, most along the top.
  float wear = Cloud(at * 0.035 + plank);
  float rim = 1.0 - smoothstep(0.6, 1.2 + 2.6 * wear, inside);
  float above = 1.0 - smoothstep(0.0, 6.0, at.y);
  color = mix(color, kWorn, rim * smoothstep(0.3, 0.62, wear) *
                                (0.5 + 0.35 * above));
  pixel = vec4(color, fragColor.a);
}
