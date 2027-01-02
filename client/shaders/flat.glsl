// Flat color, as a film drawn by hand has it. A surface has the color of the
// light or that of the shade, with a crisp edge between them that follows the
// shape's rounded normal, and the shade is a separate color. The light takes
// most of a figure from where the camera stands.

// How much of the sun's light reaches a place, by one read of the shadow map,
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

// The share of the sun or the moon that a lamp beside the place leaves.
float flatLeft = 1.0;

// The light of a fire, a lamp or a glow on a white surface, which thins out
// evenly over the reach. Close by, past `hot`, it grows like that of the lamp.
vec3 FlatGlow(vec3 lamps) {
  float much = StyleLuma(lamps);
  // By night a pool is most of the light there is, and stands out further.
  float dark = 1.0 - smoothstep(0.35, 0.8, flatLeft * StyleLuma(styleLight));
  float most = mix(0.15, 1.15, dark);
  // A print lets a lamp's glass burn.
  float hot = Printed() ? 0.45 : 1.0;
  float kept = most * much / (much + 0.4) +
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

// The share of the light in the open that a place gets, from what the shadows
// leave of the sun there. Under a ceiling of cloud a sixth of a shadow is left,
// while a room keeps all of it.
float FlatOpen(float sunny) {
  return mix(smoothstep(0.42, 0.58, sunny), 1.0,
             0.84 * styleSoft * (1.0 - styleIndoors));
}

// The shade of a color next to the light, which is closer to it the less of the
// light comes from one side.
vec3 FlatShade(vec3 shade, vec3 light) {
  return mix(shade, 0.9 * light, 0.55 * styleSoft * (1.0 - styleIndoors));
}

// The ground's tone at a place, in broad patches of three, which the grass on
// it shares. They're twice as strong by moonlight, where dark tones lie close.
float FlatPatch(vec2 at) {
  float broad = FlatNoise(at / 13.0) + 0.45 * FlatNoise(at / 4.7 + 11.0);
  return 1.0 + (1.0 + stylePrint.w) *
                   (0.075 * smoothstep(0.93, 0.95, broad) -
                    0.085 * (1.0 - smoothstep(0.52, 0.54, broad)));
}

// A color in the light at a place, under broken clouds that drift over the
// land, with pools of light some 30 m wide between them. The sun comes through
// in warm ones, and the moon in silver over a land in deep blue. Snow and
// plaster get no brighter than `most` in them.
vec3 FlatPools(vec3 light, vec2 at) {
  if (stylePools.x + stylePools.y <= 0.0) {
    return light;
  }
  vec2 over = at - styleClock * vec2(0.55, 0.25);
  float broad =
      0.7 * FlatNoise(over / 34.0) + 0.3 * FlatNoise(over / 11.0 + 7.0);
  vec3 sunny = mix(vec3(0.66, 0.75, 0.86), vec3(1.17, 1.11, 1.0),
                   smoothstep(0.42, 0.52, broad));
  vec3 silver = mix(vec3(0.6, 0.68, 0.84), vec3(1.0),
                    smoothstep(0.36, 0.46, broad));
  silver = mix(silver, vec3(1.62, 1.6, 1.5), smoothstep(0.54, 0.6, broad));
  float most = mix(0.95, 0.8, stylePrint.w);
  most = max(1.0, most / max(max(light.r, light.g), max(light.b, 0.01)));
  return light * mix(vec3(1.0), min(sunny, vec3(most)), stylePools.x) *
         mix(vec3(1.0), min(silver, vec3(most)), stylePools.y);
}

// How much hue a color of the ground has, from 0 for stone and planks, which
// have separate tones, to 1 for turf, earth and sand.
float FlatHued(vec3 own) {
  float most = max(own.r, max(own.g, own.b));
  float least = min(own.r, min(own.g, own.b));
  return smoothstep(0.18, 0.4, (most - least) / max(most, 1e-3));
}

// A color in the light of the sky, beside a lamp that adds `glow`. Stone and
// plaster take the hue of the lamp, since a blue night and orange would add up
// to pink. Cloth and paint keep most of their color.
vec3 FlatBeside(vec3 shown, vec3 own, vec3 glow) {
  float much = StyleLuma(glow);
  vec3 lit = own * glow;
  lit *= StyleLuma(shown) / max(StyleLuma(lit), 1e-4);
  return mix(shown, lit,
             0.65 * (1.0 - 0.7 * FlatHued(own)) * much / (much + 0.25));
}

// What makes the edges on the ground uneven, from -0.5 to 0.5, as bays some
// 1.7 m wide and as tongues of 40 cm.
vec2 FlatEdges(vec2 at) {
  return vec2(FlatNoise(at / 1.7 + 31.0),
              FlatNoise(at * vec2(2.3, 3.1) + 3.0)) - 0.5;
}

// The ground's color without the fades, which are 2 m wide or more since the
// corners of the mesh hold it. Earth ends on turf at a line, and gets lighter
// in five steps for each doubling. `away` is in meters from the camera, where
// the edges are as soft as a pixel is wide.
vec3 FlatSteps(vec3 own, vec2 edges, float away) {
  const float kSteps = 5.0;
  float hued = FlatHued(own);
  if (hued <= 0.0) {
    return own;
  }
  float luma = max(StyleLuma(own), 0.01);

  // From about -0.4 on turf over 0.2 on sand to 0.6 on earth.
  float earthy = (own.r - own.g) / luma;
  float blur = clamp(0.002 * away, 0.006, 0.3);
  float side = smoothstep(-blur, blur, earthy + 0.16 * (edges.x + edges.y));
  float fading = hued * max(1.0 - abs(earthy) / 0.16, 0.0);
  // Red against green, which leaves the lightness as it is.
  own += 0.1 * luma * fading * (2.0 * side - 1.0) * vec3(1.0, -0.5, 0.0);

  float bare = hued * smoothstep(0.0, 0.08, own.r - own.g);
  if (bare <= 0.0) {
    return own;
  }
  float light = kSteps * log2(luma);
  float ragged = light + dot(edges, vec2(0.9, 0.5));
  float soft = clamp(0.006 * away, 0.01, 0.5);
  float stepped =
      floor(ragged) + smoothstep(0.5 - soft, 0.5 + soft, fract(ragged));
  return own * mix(1.0, exp2((stepped - light) / kSteps), bare);
}

// Damp and dry patches of bare ground and turf, which multiply their color, and
// on earth the grit within some meters of the camera. An ink is one tone for
// the whole land without them.
vec3 FlatGround(vec3 own, vec2 at, vec2 edges, float away) {
  float hued = FlatHued(own);
  if (hued <= 0.0) {
    return vec3(1.0);
  }
  float bare = smoothstep(0.0, 0.08, own.r - own.g);
  float broad = FlatNoise(at / 7.3 + 5.0);
  float tone = 0.62 * broad + 0.19 + dot(edges, vec2(0.38, 0.1));
  vec3 damp = mix(vec3(0.87, 0.94, 0.92), vec3(0.78, 0.74, 0.76), bare);
  vec3 dry = mix(vec3(1.11, 1.05, 0.94), vec3(1.13, 1.11, 1.06), bare);
  float soft = clamp(away / 900.0, 0.006, 0.1);
  vec3 tint =
      mix(damp, vec3(1.0), smoothstep(0.34 - soft, 0.34 + soft, tone));
  tint = mix(tint, dry, smoothstep(0.66 - soft, 0.66 + soft, tone));
  float near = bare * (1.0 - smoothstep(10.0, 30.0, away));
  if (near > 0.0) {
    // Two noises across each other, whose heights have ragged outlines.
    float grain = 0.6 * FlatNoise(at * 5.1) +
                  0.4 * FlatNoise(vec2(at.y - at.x, at.x + at.y) * 8.7 + 13.0);
    float stones = smoothstep(0.76, 0.78, grain);
    float holes = 1.0 - smoothstep(0.215, 0.235, grain);
    tint *= 1.0 + near * (0.17 * stones - 0.2 * holes);
  }
  return mix(vec3(1.0), tint, hued);
}

// The strands of hair in two tones, which multiply the color `own`. `at` and
// `away` are as Wear takes them, `lock` is the brightness of the lock there
// and `across` goes from 0 at one edge of the lock to 1 at the other.
vec3 FlatHair(vec3 own, vec3 at, float lock, float across, float away) {
  float seed = dot(own, vec3(61.0, 37.0, 23.0));
  // They keep their place in a lock, which bends them as it bends.
  float strand =
      0.6 * StyleNoise(vec3(across * 5.0 + seed, at.y * 3.1, at.x * 4.0)) +
      0.4 * StyleNoise(vec3(across * 15.0 + seed, at.y * 5.3, at.z * 6.0));
  float near = 1.0 - smoothstep(10.0, 24.0, away);
  float dark = 1.0 - smoothstep(0.38, 0.42, strand);
  float pale = smoothstep(0.6, 0.64, strand);
  // The edges of a lock are drawn, which tells it from the next.
  float edge = min(across, 1.0 - across);
  float line = 1.0 - smoothstep(0.03, 0.09, edge);
  vec3 tone = vec3(1.0) - vec3(0.16, 0.17, 0.12) * dark +
              vec3(0.1, 0.09, 0.06) * pale;
  tone *= 1.0 - 0.3 * line;
  return mix(vec3(1.0), tone, near) * lock;
}

// Of the hue of leaves and turf, how much their ink keeps.
const float kOwnHue = 0.6;

// How light a creature's color gets.
const float kMostMatte = 0.86;

// The share of the light that the light side of a figure keeps in a shadow,
// for it to stand out from the ground there.
const float kFigureInShade = 0.5;

// How much fresher the green of a crown is.
const vec3 kFresh = vec3(0.9, 1.06, 0.88);

// The same of an autumn crown's, whose accent is a red as loud as a flag's.
const float kRust = 0.85;

// How much brighter the ink of ivy is by day than the leaf, which is how
// bright a lamp shows it.
const float kLampOnIvy = 2.5;

// The inks of a crown in the light and in the shade. An autumn crown is the
// accent's, and the rest are the foliage's.
void FlatCrown(vec3 own, out vec3 light, out vec3 shade) {
  // By moonlight, which shows little color, it's nearly as dark as they are.
  float turned_red =
      smoothstep(0.0, 0.25, own.r - own.g) * (1.0 - 0.85 * stylePrint.w);
  vec3 red;
  vec3 red_shade;
  PrintInk(own, kFoliage, stylePrint.x, light, shade);
  light = PrintHue(light, own, kFoliage, kOwnHue);
  shade = PrintHue(shade, own, kFoliage, kOwnHue);
  PrintInk(own, kAccent, stylePrint.x, red, red_shade);
  red = PrintHue(red, own, kAccent, kRust);
  red_shade = PrintHue(red_shade, own, kAccent, kRust);
  light = mix(light, red, turned_red);
  shade = mix(shade, red_shade, turned_red);
}

// `own` is the surface's color unlit, as it is among the neighbors, `lamps`
// is the light on it that isn't the sun's or the sky's, `aglow` is what it
// shines with, `facing` is what it is lit by, `sunny` is what the shadows
// leave of the sun there, `sheen` is a lock's color as a share of the hair's
// mean on hair and under 0 on paper, by the light it lets through, `dulled` is
// what a figure loses of what blooms, and `worn` is what Wear gave.
vec3 FlatSurface(vec3 own, vec3 lamps, vec3 aglow, vec3 at, vec3 facing,
                 float sunny, float sheen, float dulled, vec3 worn,
                 float kind) {
  vec3 sun = normalize(styleFrom);
  vec3 view = normalize(styleEye - at);
  // The light a shape is drawn by, which leans to the camera on a figure and
  // to the sky on a tree, while the land keeps that of the sun.
  vec3 key = sun;
  vec3 turned = facing;
  float past = 0.02;
  float away = distance(at, styleEye);
  // How far it's drawn as ground, which steep land and the floor of a room
  // aren't.
  float level =
      kind == kLand ? smoothstep(0.6, 0.8, facing.y) * (1.0 - styleIndoors)
                    : 0.0;
  vec2 edges = level > 0.0 ? FlatEdges(at.xz) : vec2(0.0);
  if (kind == kFigure) {
    // From the side, which runs the shade down a face and not across it.
    key = normalize(vec3(sun.x, 0.0, sun.z) + 0.75 * vec3(view.x, 0.0, view.z) +
                    vec3(0.0, 0.25, 0.0));
    turned = normalize(vec3(facing.x, 0.45 * facing.y, facing.z));
    past = 0.24;
    // Whether it stands in the sun, from past the limbs and hair.
    sunny = FlatCast(at + sun * 0.7);
  } else if (kind == kBark && Printed()) {
    // From the side, for the shade to run down a trunk.
    key = normalize(vec3(sun.x, 0.0, sun.z) + 0.95 * vec3(view.x, 0.0, view.z) +
                    vec3(0.0, 0.2, 0.0));
    turned = normalize(vec3(facing.x, 0.3 * facing.y, facing.z));
    past = 0.22;
    sunny = 1.0;
  } else if (kind == kLeaves || kind == kBark || kind == kSnowed) {
    key = normalize(0.6 * sun + 0.35 * view + vec3(0.0, 1.0, 0.0));
    past = 0.1;
    sunny = 1.0;
    if (kind == kLeaves) {
      // A crown's edge between light and shade is clumped, as the leaves are,
      // and the green is fresher.
      past += 0.55 * (StyleNoise(at * 0.8) - 0.5);
      own *= kFresh;
    }
  } else {
    if (facing.y > 0.75 && styleIndoors < 0.5) {
      own *= FlatPatch(at.xz);
    }
    if (level > 0.0) {
      own = mix(own, FlatSteps(own, edges, away), level);
    }
    if (Printed()) {
      // The ground is in the light for as long as the sun is up. A moon comes
      // in lower, for hills to have a dark side.
      key = normalize(
          vec3(sun.x, max(sun.y, mix(0.45, 0.28, stylePrint.w)), sun.z));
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
  vec3 light = own * styleLight;
  vec3 shade = own * StyleShade();
  if (Printed()) {
    // Strokes cut across the edge of the shade. The land has none, since the
    // shade of a cloud or an island ends so softly that they'd be meters long,
    // and a figure has none, since they'd be loose spots on the folds of a
    // cloak.
    bool cut = kind != kLand && kind != kClimbed && kind != kCreeper &&
               kind != kFigure;
#ifdef BARK
    cut = cut && (kind != kBark || barkGrain.x < 0.5);
#endif
    if (cut) {
      form -= PrintCut(kind == kLeaves ? (at.x + at.z) * 1.9 : at.y * 2.6,
                       smoothstep(30.0, 80.0, away));
    }
    if (kind == kLeaves) {
      FlatCrown(own, light, shade);
    } else if (kind == kCreeper) {
      PrintInk(own, kFoliage, stylePrint.x, light, shade);
      light = PrintHue(light, own, kFoliage, kOwnHue);
      shade = PrintHue(shade, own, kFoliage, kOwnHue);
      own *= kLampOnIvy;
    } else {
      PrintInks(own, kind == kFigure ? stylePrint.y : stylePrint.x, light,
                shade);
    }
  }
  light *= worn;
  shade *= worn;
  if (stylePools.x + stylePools.y > 0.0) {
    // A figure takes less of it, and stays readable in the dark.
    light = mix(light, FlatPools(light, at.xz), kind == kFigure ? 0.3 : 1.0);
  }
  if (level > 0.0) {
    vec3 ground = mix(vec3(1.0), FlatGround(own, at.xz, edges, away), level);
    light *= ground;
    shade *= ground;
  }
  if (dulled > 0.0) {
    // Under what blooms, which leaves pale bone and shell without a halo.
    float most = max(light.r, max(light.g, light.b));
    light *= mix(1.0, min(1.0, kMostMatte / max(most, 1e-3)), dulled);
  }
  shade = mix(shade, light, max(-sheen, 0.0));
  shade = FlatShade(shade, light);
  float open = FlatOpen(sunny);
  if (kind == kFigure) {
    open = mix(kFigureInShade, 1.0, open);
  }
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
    // Hair is lighter and darker by the lock.
    if (sheen > 0.0) {
      shown *= clamp(sheen, 0.6, 1.3);
    }
  }
  if (Printed()) {
    // What gives off light, such as a lit window, a bulb or a star, is left
    // as the game has it, since it's light and none of the inks.
    shown = mix(shown, own * styleLight,
                smoothstep(0.03, 0.15, StyleLuma(aglow)));
  }
  vec3 glow = FlatGlow(lamps);
  return FlatBeside(shown, own, glow) + own * glow + aglow;
}

// A leaf of a crown, in one tone but for the fold. `stands` is as foliage.vert
// has it, and `snow` is the color of the snow and whether it lies there.
vec3 FlatLeaf(vec3 own, vec4 stands, vec4 lamps, vec4 snow) {
  own = mix(own * kFresh, snow.rgb, snow.a);
  vec3 light = own * styleLight;
  vec3 shade = own * StyleShade();
  if (Printed()) {
    if (snow.a > 0.5) {
      PrintInks(own, stylePrint.x, light, shade);
    } else {
      FlatCrown(own, light, shade);
    }
  }
  shade = FlatShade(shade, light);
  float form = stands.x;
  float tone = smoothstep(-0.02, 0.02, form);
  // The leaves on top catch the most light, and those underneath the least.
  light *= 1.0 + 0.15 * smoothstep(0.86, 0.9, form) + 0.35 * stands.w;
  shade *= 1.0 - 0.18 * smoothstep(0.3, 0.34, -form);
  vec3 shown = mix(shade, light, tone);
  // Darker toward the foot, which the leaves above it shade.
  shown *= mix(0.8, 1.05, smoothstep(0.05, 0.6, stands.z));
  shown *= stands.y < 0.0 ? 1.05 : 0.95;
  // An autumn crown has gold among the red.
  float turned_red = smoothstep(0.0, 0.25, own.r - own.g);
  shown *= 1.0 + (1.0 - snow.a) * lamps.w *
                     mix(vec3(0.09, 0.05, -0.06), vec3(0.02, 0.34, 0.1), turned_red);
  return shown + own * FlatGlow(lamps.rgb);
}

// How much of the fog's color a place takes, from 0 to 1. `high` is how far
// over the sea the place is and `away` how far from the camera, in meters.
// The far land lies in flat layers, each lighter and bluer than the one before
// it.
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
// the blade the pixel is, a plant's color with 2, or under 0 on what keeps the color it
// was lit with, as a flower's head does. `lightly` is what the clouds and the
// shadows leave of the sun, and `lamps` the light of the fires on it.
vec3 FlatGrass(vec3 shown, vec3 blade, vec4 mass, float lightly, vec3 lamps,
               vec2 where) {
  if (mass.a < 0.0) {
    return shown;
  }
  float tone = FlatOpen(lightly);
  // A plant among the grass, in the color of the plant.
  if (mass.a > 1.5) {
    vec3 light = mass.rgb * styleLight;
    vec3 shade = mass.rgb * styleShade;
    if (Printed()) {
      // The leaves are the foliage's ink, and the flowers keep their color.
      float leafy = smoothstep(0.0, 0.12, mass.g - max(mass.r, mass.b));
      PrintInk(mass.rgb, kFoliage, stylePrint.x * leafy, light, shade);
      light = PrintHue(light, mass.rgb, kFoliage, kOwnHue * leafy);
      shade = PrintHue(shade, mass.rgb, kFoliage, kOwnHue * leafy);
    }
    return mix(FlatShade(shade, light), FlatPools(light, where), tone) +
           mass.rgb * FlatGlow(lamps);
  }
  vec3 turf = mass.rgb * FlatPatch(where);
  // That of the blade, which is the same all the way up it.
  float dice =
      abs(fract(dot(blade, vec3(71.3, 113.7, 57.1)) * 3.0) * 2.0 - 1.0);
  // The tips of one blade in three catch the light, and one in fourteen is
  // drawn whole, lighter.
  float tip = smoothstep(0.0, 0.04, mass.a - mix(0.9, 0.7, dice)) *
              smoothstep(0.64, 0.66, dice);
  float drawn = smoothstep(0.93, 0.95, dice);
  vec3 tipped = mix(turf, blade, 0.3) * 1.07;
  vec3 own = mix(turf, tipped, max(tip, drawn) * mix(0.4, 1.0, tone));
  // One in seven stands a little darker at the foot.
  own *= 1.0 - 0.07 * (1.0 - smoothstep(0.12, 0.14, dice)) *
                   (1.0 - smoothstep(0.3, 0.5, mass.a));
  vec3 light = own * styleLight;
  vec3 shade = own * styleShade;
  if (Printed()) {
    PrintInk(own, kGround, stylePrint.x, light, shade);
    light = PrintHue(light, own, kGround, kOwnHue);
    shade = PrintHue(shade, own, kGround, kOwnHue);
#ifdef JOINED
    // Dry grass on the way to another land isn't of the turf's ink.
    float dry = smoothstep(-0.03, 0.06, own.r - own.g);
    if (dry > 0.0) {
      vec3 dry_light;
      vec3 dry_shade;
      PrintInks(own, stylePrint.x, dry_light, dry_shade);
      light = mix(light, dry_light, dry);
      shade = mix(shade, dry_shade, dry);
    }
#endif
  }
  return mix(FlatShade(shade, light), FlatPools(light, where), tone) +
         own * FlatGlow(lamps);
}

// `water` is the color lit. Flat steps turn the light on it into shapes, with
// glints that each hold for a moment.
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

// How far the lumps of a cloud on the horizon swell from the discs, in radians.
const float kLumps = 0.034;

// How far a point is from the edge of a stack of discs, under 0 inside. `from`
// is from the middle of the top one. Those further down are wider, and lean out
// to one side and the other.
float FlatStack(vec2 from, float radius) {
  float apart = 1.15 * radius;
  float nth = max(floor(-from.y / apart), 0.0);
  float edge = 1.0;
  for (int i = 0; i < 2; ++i) {
    float lean = (mod(nth, 2.0) - 0.5) * 0.5 * min(nth, 1.0);
    vec2 spreadof = from + vec2(lean * radius, nth * apart);
    edge = min(edge, length(spreadof) - radius * min(1.0 + 0.1 * nth, 1.5));
    nth += 1.0;
  }
  return edge;
}

// Up to 1 on the middle of a lump of a cloud, and lower in the creases between,
// with `around` lumps round the horizon.
float FlatLumps(vec2 at, float around) {
  vec2 point = at * around / 6.2831853;
  vec2 cell = floor(point);
  float nearest = 1.0;
  for (int k = 0; k < 9; ++k) {
    vec2 next = cell + vec2(mod(float(k), 3.0), floor(float(k) / 3.0)) - 1.0;
    vec2 id = vec2(mod(next.x, around), next.y);
    vec2 middle = next + 0.2 + 0.6 * vec2(FlatDice(id), FlatDice(id + 17.0));
    vec2 from = point - middle;
    nearest = min(nearest, dot(from, from));
  }
  return 1.0 - sqrt(nearest);
}

// Swells the edge of a cloud, `edge` radians away, into lumps of two sizes.
float FlatBillow(float edge, vec2 at) {
  if (edge > kLumps) {
    return edge;
  }
  // Inside, away from the outline that the lumps cover.
  if (edge < 0.0) {
    return edge - kLumps;
  }
  return edge -
         kLumps * (0.65 * FlatLumps(at, 84.0) + 0.35 * FlatLumps(at, 210.0));
}

// In radians, how far a point of the sky is from the edge of the nearest
// cumulus of a bank along the horizon, under 0 inside one, and the same for the
// point moved by `moved`. `at` is in radians round the horizon and the tangent
// of the height. A cloud is a mound with a flat foot in one of `around`
// places, of discs that scallop the top and the sides.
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
    // The foot of a cloud is in the shade from side to side.
    cloud.y = min(cloud.y, max(cloud.x, at.y - foot - 0.1 * tall));
    cloud = vec2(FlatBillow(cloud.x, at), FlatBillow(cloud.y, at + moved));
    nearest = min(nearest, max(cloud, foot - vec2(at.y, at.y + moved.y)));
  }
  return nearest;
}

// The two tones of a cumulus, in a bank along the horizon and over the land.
void FlatCumulus(vec3 horizon, vec3 clouds, out vec3 bright, out vec3 shade) {
  bright = min(styleLight * 0.97 +
                   0.12 * smoothstep(0.3, 0.8, StyleLuma(styleLight)),
               vec3(1.16));
  // Dim under a dark sky, however strong the sun.
  bright = min(bright, 2.2 * clouds);
  // One tone of shade, which is the light's turned to lavender.
  shade = bright * mix(vec3(0.81, 0.84, 0.99),
                       styleShade / max(styleLight, vec3(1e-3)), 0.3);
  if (Printed()) {
    // Bare paper by day, the sky's light turned to rose at dusk and at
    // night, and the shadow's ink thinned.
    bright = mix(horizon * vec3(1.2, 1.02, 1.0) + 0.02,
                 styleInks[kPaper] * 1.04,
                 smoothstep(0.2, 0.8, StyleLuma(styleLight)));
    shade = mix(bright, styleInks[kShadow], 0.36);
  }
  // Close to the gray of the ceiling, as far as that has closed.
  bright = mix(bright, 0.95 * horizon, 0.9 * styleSoft);
  shade = mix(shade, 0.8 * horizon, 0.9 * styleSoft);
}

// `clear` is the share of the sky that a ceiling of cloud leaves open.
// The sky in three clear steps, with two banks of cumulus along the horizon,
// each white where the sun is on it and in one tone of shade elsewhere.
vec3 FlatSky(vec3 sky, vec3 look, vec3 horizon, vec3 zenith, vec3 clouds,
             float clear) {
  float up = smoothstep(0.0, 0.6, max(look.y, 0.0));
  // Soft enough that a step doesn't show as a ring round the zenith.
  float stepped = 0.4 * smoothstep(0.04, 0.3, up) +
                  0.6 * smoothstep(0.26, 0.8, up);
  // A little paler below and deeper above than the sky, for the steps
  // to show.
  vec3 own = mix(horizon, zenith, up);
  vec3 color = sky + (mix(horizon * 1.03 + 0.02, zenith * 0.9, stepped) - own);
  if (Printed()) {
    color = PrintSky(sky, own, look, clear);
  }
  float level = max(length(look.xz), 0.05);
  float high = look.y / level;
  if (high < -0.03 || high > 0.7 || clear <= 0.0) {
    return color;
  }
  float turn = styleClock * 0.003;
  vec2 at = vec2(atan(look.z, look.x) + turn, high);
  float pixel = 0.75 * max(fwidth(at.y), 1e-4);
  float sun_turn = atan(styleSun.z, styleSun.x) + turn;
  // The way to the sun across the sky, by which a cloud's lit side is found
  // as what the shape, moved from the sun, leaves bare.
  float across = sin(sun_turn - at.x);
  vec2 light = normalize(vec2(across, 0.9));
  vec3 bright;
  vec3 shade;
  FlatCumulus(horizon, clouds, bright, shade);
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

// A cumulus over the land, in the tones of the banks. `spreadof` is the normal,
// `view` the way to the eye, and `under` a light from below, which the shade
// takes the most of.
vec3 FlatCloud(vec3 horizon, vec3 clouds, vec3 under, vec3 spreadof, vec3 view,
               vec3 toward) {
  vec3 bright;
  vec3 shade;
  FlatCumulus(horizon, clouds, bright, shade);
  // From above and from the sun's side, as on a bank.
  vec2 beside = toward.xz / max(length(toward.xz), 1e-3);
  vec3 light = normalize(vec3(0.8 * beside.x, 0.7, 0.8 * beside.y));
  // The tops alone would be in one tone from above.
  float lit = dot(normalize(spreadof), light) + 0.12 - 0.9 * max(view.y, 0.0);
  float soft = max(fwidth(lit), 1e-4);
  return mix(shade + 0.2 * under, bright + 0.05 * under,
             smoothstep(-soft, soft, lit));
}
