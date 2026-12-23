// Flat color, as a film drawn by hand has it. A surface is its own color in the
// light or in the shade, with a crisp edge between the two that follows the
// shape's rounded normal, and the shade is a separate color. The light takes
// most of a figure from where the camera stands.

// What the sun leaves of its light at a place, by one read of the shadow map,
// for a shader that has one.
#ifdef STYLE_CASTS
float FlatCast(vec3 at) {
  if (shadowStrength <= 0.0) {
    return 1.0;
  }
  vec4 seen = lightSpace * vec4(at, 1.0);
  vec3 map = seen.xyz / seen.w * 0.5 + 0.5;
  vec2 edge = abs(map.xy - 0.5) * 2.0;
  if (max(edge.x, edge.y) > 0.9 || map.z >= 1.0) {
    return 1.0;
  }
  return mix(1.0, texture(shadowMap, vec3(map.xy, map.z - 0.03 / shadowDepth)),
             shadowStrength);
}
#else
float FlatCast(vec3 at) {
  return 1.0;
}
#endif

// The light of a fire, a lamp or a glow on a white surface, as a pool of two
// flat steps with a faint outer one. Close by, past the second, it grows as
// the lamp's own does.
vec3 FlatGlow(vec3 lamps) {
  float much = StyleLuma(lamps);
  // By night a pool is most of the light there is, and stands out further.
  float dark = 1.0 - smoothstep(0.35, 0.8, StyleLuma(styleLight));
  float outer = mix(0.13, 0.2, dark);
  float inner = mix(0.3, 0.62, dark);
  // A print lets a lamp's own glass burn.
  float hot = Printed() ? 0.45 : 1.0;
  float kept = outer * smoothstep(0.06, 0.075, much) +
               inner * smoothstep(0.4, 0.43, much) +
               max(much - hot, 0.0) * smoothstep(hot, 1.3 * hot, much);
  return lamps * (kept / max(much, 1e-4));
}

float FlatDice(vec2 cell) {
  vec3 p = fract(vec3(cell.xyx) * vec3(0.1031, 0.1030, 0.0973));
  p += dot(p, p.yzx + 33.33);
  return fract((p.x + p.y) * p.z);
}

// Value noise over the ground, from 0 to 1.
float FlatNoise(vec2 p) {
  vec2 i = floor(p);
  vec2 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(FlatDice(i), FlatDice(i + vec2(1.0, 0.0)), f.x),
             mix(FlatDice(i + vec2(0.0, 1.0)), FlatDice(i + vec2(1.0)), f.x),
             f.y);
}

// The ground's tone at a place, in broad patches of three, which the grass on
// it shares.
float FlatPatch(vec2 at) {
  float broad = FlatNoise(at / 13.0) + 0.45 * FlatNoise(at / 4.7 + 11.0);
  return 1.0 + 0.075 * smoothstep(0.93, 0.95, broad) -
         0.085 * (1.0 - smoothstep(0.52, 0.54, broad));
}

vec3 FlatSurface(vec3 own, vec3 lamps, vec3 aglow, vec3 at, vec3 anchor,
                 vec3 facing, float sunny, float sheen, float kind) {
  vec3 sun = normalize(styleFrom);
  vec3 view = normalize(styleEye - at);
  // The light a shape is drawn by, which leans to the camera on a figure and
  // to the sky on a tree, while the land keeps the sun's own.
  vec3 key = sun;
  vec3 turned = facing;
  float past = 0.02;
  if (kind == kFigure) {
    // From the side, which runs the shade down a face and not across it.
    key = normalize(vec3(sun.x, 0.0, sun.z) + 0.75 * vec3(view.x, 0.0, view.z) +
                    vec3(0.0, 0.25, 0.0));
    turned = normalize(vec3(facing.x, 0.45 * facing.y, facing.z));
    past = 0.24;
    // Whether it stands in the sun, from past its own limbs and hair.
    sunny = FlatCast(at + sun * 0.7);
  } else if (kind == kBark && Printed()) {
    // From the side, for the shade to run down a trunk.
    key = normalize(vec3(sun.x, 0.0, sun.z) + 0.95 * vec3(view.x, 0.0, view.z) +
                    vec3(0.0, 0.2, 0.0));
    turned = normalize(vec3(facing.x, 0.3 * facing.y, facing.z));
    past = 0.22;
    sunny = 1.0;
  } else if (kind == kLeaves || kind == kBark) {
    key = normalize(0.6 * sun + 0.35 * view + vec3(0.0, 1.0, 0.0));
    past = 0.1;
    sunny = 1.0;
    if (kind == kLeaves) {
      // A crown's edge between light and shade is clumped, as its leaves are,
      // and its green is fresher.
      past += 0.55 * (StyleNoise(at * 0.8) - 0.5);
      own *= vec3(0.9, 1.06, 0.88);
    }
  } else {
    if (facing.y > 0.75) {
      own *= FlatPatch(at.xz);
    }
    if (Printed()) {
      // The ground is in the light for as long as the sun is up.
      key = normalize(vec3(sun.x, max(sun.y, 0.45), sun.z));
    }
  }
  float form = dot(turned, key) + past;
#ifdef BARK
  if (kind == kBark) {
    own *= 1.0 + 0.08 * barkHere.tone;
    // The edge of the shade runs along the ridges.
    form -= 0.14 * barkHere.tone * stylePrint.x;
  }
#endif
  float away = distance(at, styleEye);
  // A figure on a painted land keeps more of its own colors than the land
  // does, with half of the sun's tint.
  vec3 sunned = mix(styleLight, vec3(dot(styleLight, vec3(0.3, 0.59, 0.11))),
                    0.5 * stylePaint);
  vec3 light = own * sunned;
  vec3 shade = own * styleShade;
  if (Printed()) {
    // Strokes cut across the edge of the shade, which stay where they are on
    // what stands still, and at their height on what walks.
    if (kind == kLand || kind == kClimbed || kind == kCreeper) {
      // The edge of a shadow that's cast, cut along the way the sun shines.
      float along = dot(at.xz, normalize(vec2(-sun.z, sun.x) + 1e-4)) * 1.5 +
                    at.y * 0.9;
      sunny -= 0.5 * PrintCut(along, smoothstep(30.0, 80.0, away));
    } else if (kind == kFigure) {
      form -= PrintCut(anchor.y * 13.0, smoothstep(9.0, 26.0, away));
#ifdef BARK
    } else if (kind != kBark || barkGrain.x < 0.5) {
#else
    } else {
#endif
      form -= PrintCut(kind == kLeaves ? (at.x + at.z) * 1.9 : at.y * 2.6,
                       smoothstep(30.0, 80.0, away));
    }
    if (kind == kLeaves) {
      // An autumn crown is the accent's, and the rest are the foliage's.
      float turned_red = smoothstep(0.0, 0.25, own.r - own.g);
      vec3 red;
      vec3 red_shade;
      PrintInk(own, kFoliage, stylePrint.x, light, shade);
      PrintInk(own, kAccent, stylePrint.x, red, red_shade);
      light = mix(light, red, turned_red);
      shade = mix(shade, red_shade, turned_red);
    } else if (kind == kCreeper) {
      PrintInk(own, kFoliage, stylePrint.x, light, shade);
    } else {
      PrintInks(own, kind == kFigure ? stylePrint.y : stylePrint.x, light,
                shade);
    }
  }
  shade = mix(shade, light, max(-sheen, 0.0));
  float open = smoothstep(0.42, 0.58, sunny);
  float tone = smoothstep(-0.012, 0.012, form) * open;
  // Far off, a hill is one color.
  tone = mix(tone, 0.8, 0.85 * smoothstep(90.0, 260.0, away));
  vec3 shown = mix(shade, light, tone);
#ifdef BARK
  if (kind == kBark) {
    vec3 cut = Printed() ? mix(mix(shade, styleInks[kKey], 0.35),
                               mix(shade, styleInks[kKey], 0.7), 1.0 - tone)
                         : mix(shade * 0.8, shade * 0.72, 1.0 - tone);
    shown = mix(shown, cut, (Printed() ? 0.9 : 0.75) * barkHere.cut);
    shown *= 1.0 + 0.14 * barkHere.edge;
  }
#endif
  if (kind == kFigure) {
    // A thin edge of light, wider against the sun.
    float edge = 1.0 - max(dot(facing, view), 0.0);
    float against = max(dot(-view, sun), 0.0);
    float side = smoothstep(
        0.0, 0.3, dot(facing, normalize(sun + vec3(0.0, 0.5, 0.0))));
    float rim = smoothstep(0.0, 0.03, edge - mix(0.8, 0.6, against)) * side *
                (Painted() ? 0.0 : 1.0);
    vec3 bright = light * 1.3 + 0.1 * styleLight;
    shown = mix(shown, bright, rim * open);
    // A band of light round the hair, with a ragged edge.
    if (sheen > 0.5) {
      float turn = atan(facing.z, facing.x);
      float ragged = 0.035 * sin(turn * 17.0) + 0.02 * sin(turn * 41.0 + 1.7);
      float band =
          smoothstep(0.0, 0.015, facing.y - 0.36 - ragged) *
          (1.0 - smoothstep(0.0, 0.015, facing.y - 0.53 - 0.5 * ragged));
      float lit_side = smoothstep(-0.1, 0.25, dot(turned, key));
      shown = mix(shown, bright, 0.8 * band * lit_side * open);
    }
  }
  if (Printed()) {
    // What gives off light, such as a lit window, a bulb or a star, is left
    // as the game has it, since it's light and none of the inks.
    shown = mix(shown, own * styleLight,
                smoothstep(0.03, 0.15, StyleLuma(aglow)));
  }
  return shown + own * FlatGlow(lamps) + aglow;
}

// The far land in flat layers, each lighter and bluer than the one before it.
// A print has fewer of them, with mist lying at the foot of what's far.
float FlatFog(float fog, float high, float away) {
  float layers = Printed() ? 4.0 : 6.0;
  float nth = fog * layers;
  float stepped = (floor(nth) + smoothstep(0.4, 0.6, fract(nth))) / layers;
  float layered = mix(fog, stepped, smoothstep(0.06, 0.2, fog));
  if (Printed()) {
    float lying = (1.0 - smoothstep(0.5, 6.0, high)) *
                  smoothstep(70.0, 170.0, away);
    layered = 1.0 - (1.0 - layered) * (1.0 - 0.5 * lying);
  }
  return layered;
}

// `mass` is the color of the turf that the blade is a part of with how far up
// the blade the pixel is, a plant's own color with 2, or under 0 on what keeps the color it
// was lit with, as a flower's head does. `lightly` is what the clouds and the
// shadows leave of the sun, and `lamps` the light of the fires on it.
vec3 FlatGrass(vec3 shown, vec3 blade, vec4 mass, float lightly, vec3 lamps,
               vec2 where) {
  if (mass.a < 0.0) {
    return shown;
  }
  float tone = smoothstep(0.42, 0.58, lightly);
  // A plant among the grass, in its own color.
  if (mass.a > 1.5) {
    vec3 light = mass.rgb * styleLight;
    vec3 shade = mass.rgb * styleShade;
    if (Printed()) {
      // Its leaves are the foliage's ink, and its flowers stay their own.
      float leafy = smoothstep(0.0, 0.12, mass.g - max(mass.r, mass.b));
      PrintInk(mass.rgb, kFoliage, stylePrint.x * leafy, light, shade);
    }
    return mix(shade, light, tone) + mass.rgb * FlatGlow(lamps);
  }
  vec3 turf = mass.rgb * FlatPatch(where);
  // The blade's own, which is the same all the way up it.
  float dice =
      abs(fract(dot(blade, vec3(71.3, 113.7, 57.1)) * 3.0) * 2.0 - 1.0);
  // The tips of one blade in three catch the light, and one in fourteen is
  // drawn whole, lighter.
  float tip = smoothstep(0.0, 0.04, mass.a - mix(0.9, 0.7, dice)) *
              smoothstep(0.64, 0.66, dice);
  float drawn = smoothstep(0.93, 0.95, dice);
  vec3 tipped = mix(turf, blade, 0.3) * 1.07;
  vec3 own = mix(turf, tipped, max(tip, drawn) * mix(0.4, 1.0, tone));
  // One in seven stands a little darker at its foot.
  own *= 1.0 - 0.07 * (1.0 - smoothstep(0.12, 0.14, dice)) *
                   (1.0 - smoothstep(0.3, 0.5, mass.a));
  if (Painted()) {
    // Yellower in some places and bluer in others, as a painted field is.
    own *= mix(vec3(0.8, 0.94, 0.98), vec3(0.98, 0.97, 0.8),
               FlatNoise(where * 0.09 + 5.0)) *
           (0.94 + 0.12 * FlatNoise(where * 0.7));
  }
  vec3 light = own * styleLight;
  vec3 shade = own * styleShade;
  if (Printed()) {
    PrintInk(own, kGround, stylePrint.x, light, shade);
  }
  return mix(shade, light, tone) + own * FlatGlow(lamps);
}

// In flat steps, which turns the light on it into shapes, with glints that
// each hold for a moment.
vec3 FlatWater(vec3 water, vec3 at) {
  float full = max(StyleLuma(styleFull), 1e-3);
  if (Printed()) {
    return PrintWater(water, at, full);
  }
  float much = StyleLuma(water) / full;
  float level = 0.11 + 0.13 * smoothstep(0.165, 0.18, much) +
                0.19 * smoothstep(0.335, 0.35, much) +
                0.25 * smoothstep(0.575, 0.59, much) +
                max(much - 0.68, 0.0) * step(0.95, much);
  // Part of the way, which keeps what the water mirrors in one piece.
  vec3 stepped = mix(water, water * (level / max(much, 1e-3)), 0.4);
  // Short dashes of white across the way the camera looks, more of them where
  // the sun comes off the water.
  vec3 view = normalize(styleEye - at);
  vec3 sun = normalize(styleSun);
  vec2 ahead = normalize(at.xz - styleEye.xz + 1e-4);
  vec2 cells = at.xz * 0.9;
  vec2 cell = floor(cells);
  vec2 inside = fract(cells) - 0.5 -
                0.25 * (vec2(FlatDice(cell + 3.0), FlatDice(cell + 9.0)) - 0.5);
  float held = floor(styleClock * 2.5 + 7.0 * FlatDice(cell + 21.0));
  float chance = FlatDice(cell + 13.0 * held);
  float off_sun =
      pow(max(dot(reflect(-sun, vec3(0.0, 1.0, 0.0)), view), 0.0), 5.0);
  float often = (0.035 + 0.5 * off_sun) * smoothstep(0.0, 0.12, sun.y);
  float dash = abs(dot(inside, vec2(-ahead.y, ahead.x))) * 1.6 +
               abs(dot(inside, ahead)) * 6.0;
  float size = 0.16 + 0.2 * FlatDice(cell + 5.0);
  float glint = step(1.0 - often, chance) *
                (1.0 - smoothstep(size, size + 0.03, dash));
  float away = distance(at, styleEye);
  glint *= 1.0 - smoothstep(60.0, 110.0, away);
  return mix(stepped, min(styleLight * 1.25 + 0.15, vec3(1.6)), glint);
}

// How far a point is from the edge of a stack of discs, under 0 inside. `from`
// is from the middle of the top one. Those further down are wider, and lean out
// to one side and the other.
float FlatStack(vec2 from, float radius) {
  float apart = 1.15 * radius;
  float nth = max(floor(-from.y / apart), 0.0);
  float edge = 1.0;
  for (int i = 0; i < 2; ++i) {
    float lean = (mod(nth, 2.0) - 0.5) * 0.5 * min(nth, 1.0);
    vec2 out_of = from + vec2(lean * radius, nth * apart);
    edge = min(edge, length(out_of) - radius * min(1.0 + 0.1 * nth, 1.5));
    nth += 1.0;
  }
  return edge;
}

// In radians, how far a point of the sky is from the edge of the nearest
// cumulus of a bank along the horizon, under 0 inside one, and the same for the
// point moved by `moved`. `at` is in radians round the horizon and the tangent
// of the height. A cloud is a mound with a flat foot in one of `around`
// places, of discs that scallop its top and its sides.
vec2 FlatBank(vec2 at, vec2 moved, float around, float seed, float grown,
              float sun_turn) {
  vec2 nearest = vec2(1.0);
  // Higher than a cloud of the bank reaches.
  if (at.y > 0.66 * grown + 0.02) {
    return nearest;
  }
  float width = 6.2831853 / around;
  for (int k = -1; k <= 1; ++k) {
    float cell = floor(at.x / width) + float(k);
    vec2 id = vec2(mod(cell, around), seed);
    if (FlatDice(id) < 0.1) {
      continue;
    }
    float middle = (cell + 0.5 + 0.5 * (FlatDice(id + 1.0) - 0.5)) * width;
    // Out of the sun's way, which a sunset is for.
    float beside =
        abs(mod(middle - sun_turn + 3.14159265, 6.2831853) - 3.14159265);
    float size = grown * (0.7 + 0.45 * FlatDice(id + 2.0)) *
                 smoothstep(0.2, 0.6, beside);
    float wide = 0.3 * size * (0.7 + 0.5 * FlatDice(id + 3.0));
    float along = (at.x - middle) / (2.0 * wide) + 0.5;
    if (size <= 0.0 || along < -0.25 || along > 1.25) {
      continue;
    }
    float tall = 0.34 * size * (0.5 + 0.7 * FlatDice(id + 4.0));
    float foot = grown * 0.05 * FlatDice(id + 5.0);
    if (at.y > foot + tall + 0.3 * wide || at.y < foot - 0.02) {
      continue;
    }
    // Leans to one side, as a cloud that the wind has pushed does.
    float lean = 0.5 + 0.36 * (FlatDice(id + 7.0) - 0.5);
    vec2 cloud = vec2(1.0);
    for (int j = 0; j < 12; ++j) {
      float nth = (float(j) + 0.5) / 12.0 +
                  (FlatDice(id + 9.0 + float(j)) - 0.5) * 0.06;
      float from_peak = (nth - lean) / (nth < lean ? lean : 1.0 - lean);
      float hump = 1.0 - from_peak * from_peak;
      // A tall one, then a low one, which leaves a tower between two dips.
      float rise = mod(float(j), 3.0) < 0.5 ? 1.0 : 0.55;
      float radius = wide * (0.1 + 0.11 * hump) *
                     (0.75 + 0.5 * FlatDice(id + 31.0 + float(j)));
      float height = tall * (0.1 + 0.9 * hump) * rise *
                     (0.8 + 0.2 * FlatDice(id + 53.0 + float(j)));
      vec2 disc = vec2(middle + (nth - 0.5) * 2.0 * wide * 0.92,
                       foot + max(height, 0.7 * radius));
      // The stack, and a core down to the foot that leaves no gaps in it.
      vec2 from = at - disc;
      cloud.x = min(cloud.x, min(FlatStack(from, radius),
                                 max(abs(from.x) - 0.7 * radius, from.y)));
      from += moved;
      cloud.y = min(cloud.y, min(FlatStack(from, radius),
                                 max(abs(from.x) - 0.7 * radius, from.y)));
    }
    nearest = min(nearest, max(cloud, foot - vec2(at.y, at.y + moved.y)));
  }
  return nearest;
}

// The sky in three clear steps, with two banks of cumulus along the horizon,
// each white where the sun is on it and in one tone of shade elsewhere.
vec3 FlatSky(vec3 sky, vec3 look, vec3 horizon, vec3 zenith, float clear) {
  float up = smoothstep(0.0, 0.6, max(look.y, 0.0));
  float stepped = 0.4 * smoothstep(0.13, 0.16, up) +
                  0.6 * smoothstep(0.46, 0.5, up);
  // A little paler below and deeper above than the sky's own, for the steps
  // to show.
  vec3 own = mix(horizon, zenith, up);
  vec3 color = sky + (mix(horizon * 1.03 + 0.02, zenith * 0.9, stepped) - own);
  if (Printed()) {
    color = PrintSky(sky, own, look, clear);
  }
  if (Painted()) {
    // A deep blue overhead that pales to the horizon, laid on unevenly.
    float laid = StyleNoise(look * 3.0) - 0.5;
    vec3 deep = zenith * vec3(0.62, 0.86, 1.18);
    color = sky + (mix(horizon * vec3(0.96, 1.02, 1.08), deep,
                       smoothstep(0.02, 0.5, max(look.y, 0.0) + 0.06 * laid)) -
                   own) * clear;
  }
  float level = max(length(look.xz), 0.05);
  float high = look.y / level;
  if (high < -0.03 || high > 0.7 || clear <= 0.0) {
    return color;
  }
  float turn = styleClock * 0.003;
  vec2 at = vec2(atan(look.z, look.x) + turn, high);
  float pixel = 0.75 * max(fwidth(at.y), 1e-4);
  if (Painted()) {
    // Soft at the edge and uneven along it, as a cloud is painted.
    pixel = 0.016;
    at += 0.03 * (vec2(StyleNoise(look * 9.0), StyleNoise(look * 9.0 + 13.0)) -
                  0.5);
  }
  float sun_turn = atan(styleSun.z, styleSun.x) + turn;
  // The way to the sun across the sky, by which a cloud's lit side is found
  // as what its own shape, moved from the sun, leaves bare.
  float across = sin(sun_turn - at.x);
  vec2 light = normalize(vec2(across, 0.9));
  vec3 bright = min(styleLight * 0.97 +
                        0.12 * smoothstep(0.3, 0.8, StyleLuma(styleLight)),
                    vec3(1.16));
  // One tone of shade, which is the light's turned to lavender.
  vec3 shade = bright * mix(vec3(0.81, 0.84, 0.99),
                            styleShade / max(styleLight, vec3(1e-3)), 0.3);
  if (Printed()) {
    // Bare paper by day, the sky's own light turned to rose at dusk and at
    // night, and the shadow's ink thinned.
    bright = mix(horizon * vec3(1.2, 1.02, 1.0) + 0.02,
                 styleInks[kPaper] * 1.04,
                 smoothstep(0.2, 0.8, StyleLuma(styleLight)));
    shade = mix(bright, styleInks[kShadow], 0.36);
  }
  vec2 moved = at + vec2(0.37, 0.0);
  vec2 near = FlatBank(moved, 0.21 * light, 8.0, 2.0, 1.0, sun_turn + 0.37);
  // A far bank, small and pale, behind the near one.
  if (near.x > -pixel) {
    vec2 far = FlatBank(at, 0.1 * light, 13.0, 5.0, 0.5, sun_turn);
    if (far.x < pixel) {
      float lit = smoothstep(-pixel, pixel, far.y);
      vec3 cloud = mix(mix(shade, bright, lit), color, 0.4);
      color =
          mix(color, cloud, clear * (1.0 - smoothstep(-pixel, pixel, far.x)));
    }
  }
  if (near.x < pixel) {
    float lit = smoothstep(-pixel, pixel, near.y);
    vec3 cloud = mix(shade, bright, lit);
    // Thinner in the haze along the horizon.
    cloud = mix(cloud, color, 0.3 * (1.0 - smoothstep(0.0, 0.14, at.y)));
    color =
        mix(color, cloud, clear * (1.0 - smoothstep(-pixel, pixel, near.x)));
  }
  return color;
}

// One of the clouds that drift over the land, as a ball with a light side.
vec3 FlatCloud(vec3 own, vec3 out_of, vec3 toward) {
  vec3 facing = normalize(out_of);
  float sunlit = dot(facing, normalize(toward + vec3(0.0, 0.3, 0.0)));
  float tone = smoothstep(-0.42, -0.38, sunlit);
  vec3 ratio = styleShade / max(styleLight, vec3(1e-3));
  vec3 white = mix(own, vec3(max(own.r, max(own.g, own.b))), 0.5);
  return white * mix(mix(vec3(1.0), ratio, 0.5), vec3(1.08), tone);
}
