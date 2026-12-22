#version 330
// Cuts a picture as a woodcut, with its outline and shade in ink.

in vec2 fragTexCoord;
uniform sampler2D texture0;
uniform vec4 ink;
uniform vec4 body;
// How much of the picture's own color goes on the body.
uniform float tint;
// As shares of the picture: half a line, the way between two cuts, and the
// block left standing round it.
uniform float line;
uniform float gap;
uniform float around;
uniform float margin;
out vec4 finalColor;

const vec3 luma = vec3(0.299, 0.587, 0.114);
const int kWays = 16;

float Hash(vec2 at) {
  return fract(sin(dot(at, vec2(127.1, 311.7))) * 43758.5453);
}

float Wander(vec2 at) {
  vec2 cell = floor(at);
  vec2 in_cell = fract(at);
  in_cell = in_cell * in_cell * (3.0 - 2.0 * in_cell);
  return mix(mix(Hash(cell), Hash(cell + vec2(1.0, 0.0)), in_cell.x),
             mix(Hash(cell + vec2(0.0, 1.0)), Hash(cell + vec2(1.0)), in_cell.x),
             in_cell.y);
}

vec2 Way(int i) {
  float turn = 6.2831853 * float(i) / float(kWays);
  return vec2(cos(turn), sin(turn));
}

vec4 At(vec2 at) {
  vec2 inside = step(vec2(0.0), at) * step(at, vec2(1.0));
  return texture(texture0, at) * inside.x * inside.y;
}

void main() {
  vec2 at = (fragTexCoord - 0.5) * (1.0 + 2.0 * margin) + 0.5 + 0.5 * line *
            (vec2(Wander(fragTexCoord * 19.0), Wander(fragTexCoord * 23.0 + 7.0)) - 0.5);
  float here = At(at).a;
  float in_reach = here;
  float all_round = here;
  float block = here;
  vec4 flat_color = At(at);
  vec3 brightest = vec3(0.0);
  vec3 darkest = vec3(1.0);
  for (int i = 0; i < kWays; ++i) {
    vec2 way = Way(i);
    float near = At(at + way * line).a;
    in_reach = max(in_reach, near);
    all_round = min(all_round, near);
    block = max(block, At(at + way * around).a);
    block = max(block, At(at + way * around * 0.5).a);
    vec4 beside = At(at + way * line * 0.7);
    if (beside.a > 0.5) {
      brightest = max(brightest, beside.rgb);
      darkest = min(darkest, beside.rgb);
    }
    flat_color += At(at + way * line * 1.6);
  }
  flat_color.rgb /= max(flat_color.a, 0.001);

  float light = dot(flat_color.rgb, luma);
  float most = max(flat_color.r, max(flat_color.g, flat_color.b));
  float least = min(flat_color.r, min(flat_color.g, flat_color.b));
  vec3 own = flat_color.rgb / max(most, 0.05);
  float colorful = smoothstep(0.12, 0.45, (most - least) / max(most, 0.05));
  vec3 cloth = mix(body.rgb, own * mix(0.62, 0.86, smoothstep(0.15, 0.7, most)), tint * colorful);

  // Cuts at a slant, wider where it's darker, and none in the light.
  vec2 slant = vec2(0.81, 0.59);
  float along = dot(at, vec2(-slant.y, slant.x));
  float over = dot(at, slant) + 0.25 * gap * (Wander(vec2(along * 26.0, 3.0)) - 0.5);
  float cut = abs(fract(over / gap) - 0.5) * 2.0;
  float dark = 1.0 - smoothstep(0.10, 0.46, light);
  float shade = smoothstep(-0.12, 0.12, dark * 1.15 - (1.0 - cut) - 0.12);
  shade = max(shade, 1.0 - smoothstep(0.035, 0.075, light));

  vec3 change = brightest - darkest;
  float edge = smoothstep(0.26, 0.42, max(change.r, max(change.g, change.b)));

  float outline = smoothstep(0.35, 0.65, in_reach) *
                  (1.0 - smoothstep(0.35, 0.65, all_round));
  float inside = smoothstep(0.35, 0.65, here);
  float inked = max(outline, inside * max(shade, edge));
  vec3 color = mix(cloth, ink.rgb, inked);
  color = mix(ink.rgb, color, max(inside, outline));
  finalColor = vec4(color, smoothstep(0.35, 0.65, max(in_reach, block)));
}
