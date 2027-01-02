// What a castle's walls, floors, roofs and windows look like, for world.frag
// with MASONRY defined.

in vec2 uv;
in vec2 baked;
// Noise that wraps round, of four sizes.
uniform sampler2D texture1;
// Of the courts, over the sea.
uniform float courts;
uniform vec3 mossTint;
uniform vec3 torchTint;

struct Stonework {
  vec3 facing;
  vec3 color;
  // The light it gives off, or for `own` at 0 a share of the sky's.
  vec3 glow;
  float own;
  float sky;
  vec3 torchlight;
  // The share of the light of lanterns and torches, in the open.
  float lanterns;
  float outdoors;
  float gloss;
};

float Dice(vec2 p) {
  vec3 q = fract(vec3(p.xyx) * 0.1031);
  q += dot(q, q.yzx + 33.33);
  return fract((q.x + q.y) * q.z);
}

struct Block {
  // In meters to the nearest joint, and the way there.
  float edge;
  vec2 way;
  vec2 number;
};

// Courses of four heights, with blocks as long as each course's dice say.
Block BlockAt(vec2 at) {
  float lift = floor(at.y / 1.6);
  float y = at.y - lift * 1.6;
  vec3 course = y < 0.34   ? vec3(0.0, 0.0, 0.34)
                : y < 0.80 ? vec3(1.0, 0.34, 0.80)
                : y < 1.16 ? vec3(2.0, 0.80, 1.16)
                           : vec3(3.0, 1.16, 1.6);
  float row = lift * 4.0 + course.x;
  float wide = mix(0.58, 1.05, Dice(vec2(row, 17.0)));
  float x = at.x / wide + 7.0 * Dice(vec2(row, 5.0));
  float k = floor(x);
  float left = k + 0.36 * (Dice(vec2(k, row)) - 0.5);
  float right = k + 1.0 + 0.36 * (Dice(vec2(k + 1.0, row)) - 0.5);
  if (x < left) {
    right = left;
    k -= 1.0;
    left = k + 0.36 * (Dice(vec2(k, row)) - 0.5);
  } else if (x > right) {
    left = right;
    k += 1.0;
    right = k + 1.0 + 0.36 * (Dice(vec2(k + 1.0, row)) - 0.5);
  }
  vec4 far = vec4((x - left) * wide, (right - x) * wide, y - course.y,
                  course.z - y);
  Block block;
  block.edge = min(min(far.x, far.y), min(far.z, far.w));
  block.way = far.x == block.edge   ? vec2(-1.0, 0.0)
              : far.y == block.edge ? vec2(1.0, 0.0)
              : far.z == block.edge ? vec2(0.0, -1.0)
                                    : vec2(0.0, 1.0);
  block.number = vec2(k, row);
  return block;
}

#include "stained.glsl"

bool Is(float stuff) { return abs(floor(color.a * 255.0 / 8.0) - stuff) < 0.5; }

vec3 Bent(vec3 facing, vec3 across, vec3 up, vec2 lean) {
  return normalize(facing + across * lean.x + up * lean.y);
}

// The light of the torches on the stones of a room, from gold beside a flame to
// embers at the end of its reach. It falls off steeply in between, since the
// torches on both walls of a hall add up to one even light.
vec3 Firelight(float reaches) {
  float close = smoothstep(0.2, 0.85, reaches);
  vec3 hue = mix(vec3(0.92, 0.66, 0.62), vec3(1.0, 1.1, 1.2), close);
  return 0.92 * torchTint * hue * reaches * mix(0.24, 1.0, close);
}

Stonework Lay(vec3 facing, vec3 world, vec3 eye, vec3 sun) {
  // Before the branches, where they'd be unknown.
  vec2 dx = dFdx(uv);
  vec2 dy = dFdy(uv);
  vec3 wx = dFdx(world);
  vec3 wy = dFdy(world);
  vec4 grain = texture(texture1, uv * 0.31);
  vec4 fine = texture(texture1, uv * 1.37 + 0.37);
  vec4 broad = texture(texture1, uv * 0.047 + 0.11);
  vec4 streak = texture(texture1, vec2(uv.x * 0.21, uv.y * 0.016));
  float soft = max(length(dx), length(dy));
  float turned = dx.x * dy.y - dx.y * dy.x;
  float way = turned < 0.0 ? -1.0 : 1.0;
  vec3 across = normalize((wx * dy.y - wy * dx.y) * way + vec3(1e-9));
  vec3 up = normalize((wy * dx.x - wx * dy.x) * way + vec3(1e-9));

  Stonework work;
  work.facing = facing;
  work.color = color.rgb;
  work.glow = vec3(0.0);
  work.own = 1.0;
  work.sky = baked.x;
  work.outdoors = step(0.995, baked.x);
  work.gloss = 0.0;
  work.torchlight = Firelight(baked.y) * (1.0 - work.outdoors);
  // Held back close to a torch, where pale stone would burn out.
  work.lanterns = baked.y / (baked.y + 0.75) * work.outdoors;

  if (Is(17.0)) {
    // One stone of a mesh, whose joints and tones are in its corners.
    return work;
  }
  bool wall = Is(0.0);
  bool flags = Is(1.0);
  if (wall || flags) {
    float size = flags ? 0.62 : 1.0;
    Block block = BlockAt(uv * size);
    float edge = block.edge / size;
    float seen = 1.0 - smoothstep(0.06, 0.26, soft);
    float dice = Dice(block.number + 3.0);
    float hue = Dice(block.number + 11.0);
    // Each block in one tone, as the stones that are in a mesh.
    vec3 tone = mix(vec3(0.93, 0.96, 1.0), vec3(1.07, 1.01, 0.92), hue) *
                mix(0.84, 1.11, dice);
    tone = mix(vec3(0.97), tone, mix(0.35, 1.0, seen));
    float rough = 0.018;
    float joint = 1.0 - smoothstep(rough, rough + max(0.012, soft), edge);
    float bevel = 1.0 - smoothstep(0.02, 0.075, edge);
    vec2 tilt = (vec2(Dice(block.number + 19.0), Dice(block.number + 23.0)) -
                 0.5) * (flags ? 0.05 : 0.14);
    work.facing = Bent(facing, across, up,
                       (block.way * bevel * (flags ? 0.35 : 0.6) + tilt) * seen);
    work.color = color.rgb * tone;
    work.color = mix(work.color, color.rgb * vec3(0.6, 0.57, 0.53), 0.85 * joint * seen);
    if (flags) {
      // Paler where feet have worn it, by its tint, and dark at the joints.
      work.color *= 0.9 + 0.22 * broad.g;
      work.gloss = 0.05;
      float green = work.outdoors * smoothstep(0.55, 0.8, broad.b + 0.25 * joint - 0.12);
      work.color = mix(work.color, mossTint * (0.6 + 0.6 * fine.g), 0.55 * green * (0.35 + 0.65 * joint));
    } else if (work.outdoors > 0.5) {
      // Rain's dark runs, lichen, and moss from the ground up.
      float run = smoothstep(0.5, 0.85, streak.g) * (0.4 + 0.6 * broad.r);
      work.color *= 1.0 - 0.24 * run;
      float pale = smoothstep(0.72, 0.8, grain.b) * smoothstep(0.45, 0.7, broad.g);
      work.color = mix(work.color, vec3(0.62, 0.61, 0.52), 0.35 * pale);
      float low = 1.0 - smoothstep(0.0, 3.6, world.y - courts);
      float green = smoothstep(0.55, 0.95, 0.5 * broad.b + 0.3 * grain.g + 0.42 * low - 0.06 + 0.2 * joint);
      work.color = mix(work.color, mossTint * (0.55 + 0.6 * fine.r), 0.75 * green);
    }
    return work;
  }
  if (Is(2.0)) {
    // Slates, each laid over the tops of two.
    const float kRow = 0.27;
    float row = floor(uv.y / kRow);
    float f = fract(uv.y / kRow);
    float x = uv.x / 0.34 + 0.5 * mod(row, 2.0) + 0.3 * Dice(vec2(row, 3.0));
    float k = floor(x);
    float g = fract(x);
    float seen = 1.0 - smoothstep(0.05, 0.24, soft);
    float dice = Dice(vec2(k, row));
    float hue = Dice(vec2(k, row) + 7.0);
    vec3 tone = mix(vec3(0.84, 0.92, 1.06), vec3(1.12, 1.0, 0.92), hue) *
                mix(0.72, 1.2, dice);
    tone = mix(vec3(0.96), tone, mix(0.3, 1.0, seen));
    float under = smoothstep(0.72, 1.0, f);
    float side = 1.0 - smoothstep(0.03, 0.03 + max(0.05, soft * 3.0), min(g, 1.0 - g));
    work.facing = Bent(facing, across, up,
                       vec2(dice - 0.5, 0.25 + 0.3 * (hue - 0.5)) * 0.4 * seen);
    work.color = color.rgb * tone * (0.84 + 0.3 * grain.r);
    work.color *= 1.0 - (0.5 * under + 0.35 * side) * seen;
    float old = smoothstep(0.6, 0.82, broad.g * 0.7 + 0.3 * grain.g);
    work.color = mix(work.color, mossTint * (0.6 + 0.4 * fine.g), 0.36 * old);
    float run = smoothstep(0.5, 0.9, texture(texture1, vec2(uv.x * 0.13, uv.y * 0.012)).r);
    work.color *= 1.0 - 0.22 * run;
    work.gloss = 0.22 * (0.4 + dice);
    return work;
  }
  if (Is(3.0)) {
    float k = floor(uv.y / 0.24);
    float g = fract(uv.y / 0.24);
    float dice = Dice(vec2(k, 2.0));
    float streaks = texture(texture1, vec2(uv.x * 0.07 + dice * 5.0, uv.y * 1.3)).r;
    float seen = 1.0 - smoothstep(0.03, 0.14, soft);
    float gap = 1.0 - smoothstep(0.02, 0.02 + max(0.06, soft * 5.0), min(g, 1.0 - g));
    work.color = color.rgb * mix(0.94, 0.72 + 0.5 * dice, seen) * (0.66 + 0.62 * streaks);
    work.color *= 1.0 - 0.6 * gap * seen;
    return work;
  }
  if (Is(4.0) || Is(5.0)) {
    // Panes in lead, leaning a little each a different way.
    vec2 at = vec2(uv.x + uv.y * 0.62, uv.x - uv.y * 0.62) / 0.3;
    vec2 pane = floor(at);
    vec2 f = fract(at);
    vec2 from = min(f, 1.0 - f);
    float seen = 1.0 - smoothstep(0.05, 0.2, soft);
    float lead = (1.0 - smoothstep(0.05, 0.05 + max(0.05, soft * 4.0), min(from.x, from.y))) * seen;
    float dice = Dice(pane + 1.0);
    float hue = Dice(pane + 9.0);
    vec3 stain = color.rgb;
    stain *= mix(1.0, 0.7 + 0.6 * dice, seen);
    vec3 view = normalize(eye - world);
    if (Is(4.0)) {
      work.facing = Bent(facing, across, up, (vec2(dice, hue) - 0.5) * 0.16 * seen);
      float glance = pow(1.0 - clamp(dot(work.facing, view), 0.0, 1.0), 3.0);
      work.color = mix(vec3(0.05, 0.065, 0.08) + 0.1 * stain, vec3(0.42, 0.5, 0.6), 0.25 + 0.6 * glance);
      work.gloss = 1.6;
      // Lit from inside once it's dark, behind some windows more than others.
      work.glow = stain * lamplight * (1.0 - lead) * baked.y * (0.75 + 0.4 * grain.g);
      work.torchlight = vec3(0.0);
      work.lanterns = 0.0;
      work.sky = 1.0;
      work.outdoors = 1.0;
      work.color *= 1.0 - 0.75 * lead;
    } else {
      work.color = vec3(0.03);
      work.glow = stain * (1.0 - 0.93 * lead) * 0.85;
      work.own = 0.0;
      work.sky = 1.0;
      work.torchlight = vec3(0.0);
      work.lanterns = 0.0;
    }
    return work;
  }
  if (Is(18.0) || Is(19.0)) {
    vec3 far_off;
    Pane pane = Glazing(uv, color.rgb, far_off);
    float seen = 1.0 - smoothstep(0.045, 0.16, soft);
    float lead = (1.0 - smoothstep(0.011, 0.011 + max(0.007, 1.2 * soft), pane.edge)) * seen;
    // Blown by hand, which leaves a piece lighter and darker in places.
    vec3 stain = pane.stain * mix(0.8, 1.16, pane.dice) * (0.9 + 0.22 * grain.r);
    stain = mix(far_off, stain, seen);
    if (Is(18.0)) {
      vec3 view = normalize(eye - world);
      work.facing = Bent(facing, across, up, (vec2(pane.dice, fract(7.0 * pane.dice)) - 0.5) * 0.12 * seen);
      float glance = pow(1.0 - clamp(dot(work.facing, view), 0.0, 1.0), 3.0);
      work.color = mix(vec3(0.03, 0.04, 0.05) + 0.34 * stain, vec3(0.42, 0.5, 0.6), 0.08 + 0.55 * glance);
      work.color *= 1.0 - 0.85 * lead;
      work.gloss = 1.2;
      work.glow = 1.15 * stain * lamplight * (1.0 - lead) * baked.y;
      work.torchlight = vec3(0.0);
      work.lanterns = 0.0;
      work.outdoors = 1.0;
    } else {
      // Dim in the light of the torches once it's dark out.
      work.color = mix(0.16 * stain, vec3(0.02), lead);
      work.glow = 0.9 * stain * (1.0 - 0.97 * lead);
      work.own = 0.0;
      work.torchlight = 0.4 * torchTint;
      work.lanterns = 0.0;
    }
    work.sky = 1.0;
    return work;
  }
  if (Is(6.0)) {
    work.color = color.rgb * (0.86 + 0.14 * grain.r + 0.12 * broad.g);
    work.facing = Bent(facing, across, up, (vec2(grain.r, grain.g) - 0.5) * 0.18);
    return work;
  }
  if (Is(7.0)) {
    float along = uv.x / 1.1 + 0.5;
    float joint = 1.0 - smoothstep(0.012, 0.012 + max(0.012, soft), abs(fract(along - 0.5) - 0.5) * 1.1);
    joint *= 1.0 - smoothstep(0.04, 0.12, soft);
    float dice = Dice(vec2(floor(along), 29.0));
    work.color = color.rgb * mix(1.0, 0.92 + 0.13 * dice, 1.0 - smoothstep(0.06, 0.26, soft)) *
                 (1.0 - 0.4 * joint);
    if (work.outdoors > 0.5) {
      work.color *= 1.0 - 0.3 * smoothstep(0.45, 0.8, broad.r + 0.3 * (streak.g - 0.5));
      float green = smoothstep(0.62, 0.9, 0.6 * broad.b + 0.4 * grain.g + 0.16 * facing.y);
      work.color = mix(work.color, mossTint * (0.6 + 0.6 * fine.r), 0.6 * green);
    }
    return work;
  }
  if (Is(8.0)) {
    work.color = color.rgb * (0.8 + 0.4 * fine.g);
    // The sun comes through a leaf a little.
    work.facing = normalize(facing + 0.35 * normalize(sun));
    return work;
  }
  if (Is(9.0)) {
    float bed = texture(texture1, vec2(uv.x * 0.02, uv.y * 0.11)).r;
    work.color = color.rgb * (0.62 + 0.4 * bed + 0.24 * grain.r + 0.12 * fine.r);
    work.facing = Bent(facing, across, up, (vec2(grain.r, bed) - 0.5) * 0.5);
    float green = smoothstep(0.62, 0.9, 0.5 * broad.b + 0.3 * grain.g + 0.3 * facing.y);
    work.color = mix(work.color, mossTint * (0.6 + 0.6 * fine.r), 0.7 * green * work.outdoors);
    return work;
  }
  if (Is(10.0)) {
    work.color = color.rgb * (0.7 + 0.4 * grain.r);
    work.gloss = 0.9;
    return work;
  }
  if (Is(11.0)) {
    float weave = 0.5 + 0.5 * sin(uv.x * 160.0) * sin(uv.y * 160.0);
    weave = mix(weave, 0.5, smoothstep(0.004, 0.012, soft));
    work.color = color.rgb * (0.78 + 0.16 * weave + 0.2 * broad.g);
    return work;
  }
  if (Is(12.0)) {
    // Its uv goes up from 0 at the wick to 1 at the tip.
    work.color = vec3(0.0);
    float heart = (1.0 - smoothstep(0.0, 0.42, abs(uv.x))) * (1.0 - smoothstep(0.25, 0.8, uv.y));
    work.glow = mix(color.rgb * vec3(1.0, 0.62, 0.4), vec3(1.0, 0.86, 0.52), heart) *
                mix(1.5, 2.3, heart) * (0.9 + 0.15 * sin(clock * 11.0 + world.x * 3.0 + world.z));
    return work;
  }
  if (Is(13.0)) {
    vec2 drift = vec2(clock * 0.05, clock * 0.034);
    vec4 a = texture(texture1, uv * 0.6 + drift);
    vec4 b = texture(texture1, uv * 0.9 - drift.yx);
    work.facing = normalize(facing + vec3(a.r - 0.5, 0.0, b.r - 0.5) * 0.35);
    work.color = color.rgb;
    work.gloss = 2.0;
    return work;
  }
  if (Is(14.0)) {
    work.color = color.rgb * (0.78 + 0.3 * grain.r + 0.2 * broad.g);
    return work;
  }
  if (Is(15.0)) {
    // Books, six shelves to a case, standing with different widths and heights.
    float shelf = floor(uv.y / 0.4);
    float y = fract(uv.y / 0.4) * 0.4;
    float x = uv.x / 0.055 + 9.0 * Dice(vec2(shelf, 1.0));
    float k = floor(x);
    float dice = Dice(vec2(k, shelf));
    float hue = Dice(vec2(k, shelf) + 5.0);
    float tall = 0.24 + 0.1 * dice;
    float board = step(0.365, y);
    float gone = step(0.93, Dice(vec2(floor(k / 4.0), shelf + 40.0)));
    float spine = abs(fract(x) - 0.5) * 2.0;
    vec3 cover = hue < 0.3   ? vec3(0.36, 0.13, 0.1)
                 : hue < 0.5 ? vec3(0.16, 0.22, 0.17)
                 : hue < 0.7 ? vec3(0.17, 0.19, 0.3)
                 : hue < 0.9 ? vec3(0.4, 0.29, 0.16)
                             : vec3(0.5, 0.44, 0.34);
    cover *= 0.7 + 0.6 * dice;
    float band = step(0.75, fract(y * 9.0 + dice)) * step(0.45, dice);
    cover = mix(cover, vec3(0.62, 0.47, 0.2), 0.6 * band);
    cover *= 1.0 - 0.6 * smoothstep(0.65, 1.0, spine);
    vec3 dark = vec3(0.025, 0.02, 0.016);
    vec3 shown = mix(cover, dark, max(step(tall, y), gone));
    shown = mix(shown, color.rgb, board);
    work.color = mix(shown, vec3(0.13, 0.1, 0.08), smoothstep(0.03, 0.12, soft));
    return work;
  }
  work.color = vec3(0.012);
  work.torchlight = vec3(0.0);
  work.lanterns = 0.0;
  return work;
}

// The tone of a room's stones by the light that reaches them, with the shadows
// of what stands there. The style's shade is one for the whole room.
vec3 InRoom(Stonework work) {
  float reaches = 0.55 * baked.x + baked.y;
  // By night the torches brighten the stones close to them without it.
  vec3 pool = vec3(1.13, 1.06, 0.96) * mix(1.0, 0.86, lamplight);
  // The blue of the night is what a dark corner is seen by.
  vec3 dark = mix(vec3(0.47, 0.475, 0.52), vec3(0.72, 0.78, 0.84), styleCold);
  vec3 tone = mix(dark, pool, smoothstep(0.05, 0.8, reaches));
  float burns = step(0.01, max(work.glow.r, max(work.glow.g, work.glow.b)));
  return mix(tone, vec3(1.0), max(work.outdoors, burns));
}

// The sun comes in by the shadow map, which ends a way off.
float Indoors(Stonework work, vec3 face, vec3 world, mat4 lightSpace,
              float strength) {
  if (work.outdoors > 0.5) {
    return 1.0;
  }
  vec4 seen = lightSpace * vec4(world, 1.0);
  vec2 edge = abs(seen.xy / seen.w);
  // Short of where the map's shadows fade out into sunlight, at its edge
  // and on faces edge-on to the sun.
  return strength * (1.0 - smoothstep(0.72, 0.88, max(edge.x, edge.y))) *
         smoothstep(0.25, 0.45, dot(face, shadowSun));
}
