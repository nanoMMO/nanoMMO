#version 330
// Prints a model for a dark ground, with a light line round it, and ink where
// the parts meet and in cuts down the side that's turned from the light.

in vec2 fragTexCoord;
// The colors, unlit, and how deep it is in widths of the picture.
uniform sampler2D texture0;
uniform sampler2D depths;
uniform float deepest;
uniform vec4 ink;
// As shares of the picture: half the line round it, half the ones inside it,
// and the way between two cuts.
uniform float outer;
uniform float inner;
uniform float gap;
out vec4 finalColor;

const int kWays = 16;
const vec3 kLight = vec3(-0.55, 0.62, 0.56);
const vec3 kPaper = vec3(0.984, 0.925, 0.850);
const vec3 kEdge = vec3(0.830, 0.729, 0.573);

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

float Deep(vec2 at) {
  return texture(depths, at).r * deepest;
}

// From the lesser of the two slopes beside it, which keeps to one part.
vec3 Facing(vec2 at) {
  const float kStep = 0.005;
  float here = Deep(at);
  float left = here - Deep(at - vec2(kStep, 0.0));
  float right = Deep(at + vec2(kStep, 0.0)) - here;
  float down = here - Deep(at - vec2(0.0, kStep));
  float up = Deep(at + vec2(0.0, kStep)) - here;
  return normalize(vec3(abs(left) < abs(right) ? left : right,
                        abs(down) < abs(up) ? down : up, kStep));
}

// Light enough for ink to show on it, with as much color as it had. Black
// comes out as a dark gray.
vec3 Lifted(vec3 color) {
  float most = max(color.r, max(color.g, color.b));
  float least = min(color.r, min(color.g, color.b));
  float rich = (most - least) / max(most, 0.02);
  vec3 hue = color / max(most, 0.02);
  hue = mix(vec3(1.0), hue, min(1.0, rich < 0.25 ? 1.4 : 0.94));
  return hue * mix(0.36, 0.97, smoothstep(0.03, 0.7, most)) *
         mix(kPaper, vec3(1.0), smoothstep(0.1, 0.5, rich));
}

void main() {
  vec2 at = fragTexCoord +
            0.6 * outer * (vec2(Wander(fragTexCoord * 17.0),
                                Wander(fragTexCoord * 21.0 + 7.0)) - 0.5);
  float here = texture(texture0, at).a;
  float reached = here;
  vec4 color = texture(texture0, at) * step(0.5, here);
  float deep = Deep(at);
  float step_down = 0.0;
  float change = 0.0;
  vec3 facing = vec3(0.0);
  for (int i = 0; i < kWays; ++i) {
    vec2 way = Way(i);
    reached = max(reached, texture(texture0, at + way * outer).a);
    reached = max(reached, texture(texture0, at + way * outer * 0.5).a);
    vec2 close = at + way * inner;
    vec4 beside = texture(texture0, close);
    if (beside.a > 0.5 && here > 0.5) {
      step_down = max(step_down, abs(Deep(close) - deep));
      vec3 apart = abs(beside.rgb - color.rgb);
      float bright = max(max(beside.r, beside.g), max(beside.b, 0.12));
      change = max(change, max(apart.r, max(apart.g, apart.b)) /
                               max(bright, max(color.r, max(color.g, color.b))));
    }
    vec2 round_it = at + way * 0.014;
    if (texture(texture0, round_it).a > 0.5) {
      facing += Facing(round_it);
    }
  }
  facing = normalize(facing + vec3(0.0, 0.0, 0.001));

  // The edge away from the light is in shade on a flat thing as well.
  float light = dot(facing, normalize(kLight));
  float brink = 1.0 - texture(texture0, at + vec2(0.6, -0.7) * 0.075).a;
  float shade = max(1.0 - smoothstep(0.08, 0.52, light), 0.62 * brink);
  vec2 slant = vec2(-0.6, 0.8);
  float along = dot(at, vec2(-slant.y, slant.x));
  float over = dot(at, slant) + 0.3 * gap * (Wander(vec2(along * 22.0, 3.0)) - 0.5);
  float from_cut = abs(fract(over / gap) - 0.5) * 2.0;
  float cut = smoothstep(-0.14, 0.14, shade * 0.66 - from_cut) *
              smoothstep(0.06, 0.2, shade);

  float line = max(smoothstep(0.05, 0.08, step_down),
                   smoothstep(0.22, 0.34, change));
  float inside = smoothstep(0.35, 0.65, here);
  vec3 printed = mix(Lifted(color.rgb), ink.rgb, max(line, cut));
  finalColor = vec4(mix(kEdge, printed, inside),
                    smoothstep(0.35, 0.65, reached));
}
