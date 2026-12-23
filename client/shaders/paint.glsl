// A painted land's part of flat color, which is all in how a surface is
// colored where it stands: wear, stones lit at their edges, crowns in dabs of
// leaves. The paint is fixed to the world and still when the camera moves.
// Figures keep flat color's own shading, which sets them apart from it.

// A crown as dabs of leaves, each in one of three tones, with gaps of deep
// shade among them and more of those where a face turns from the camera. The
// gaps stand for holes, which the world's shader can't open, since it's
// drawn without `discard`.
vec3 PaintCrown(vec3 own, vec3 lamps, vec3 at, vec3 facing, vec3 built,
                vec3 view, vec3 sun, float away) {
  // Across the face as it's built, for the dabs to lie flat on it.
  vec3 size = abs(built);
  vec2 p = (size.y > max(size.x, size.z) ? at.xz
                                         : size.x > size.z ? at.zy : at.xy) *
           4.4;
  vec2 corner = floor(p - 0.5);
  float nearest = 9.0;
  vec2 dab = corner;
  for (int j = 0; j < 2; ++j) {
    for (int i = 0; i < 2; ++i) {
      vec2 cell = corner + vec2(float(i), float(j));
      vec2 moved = vec2(FlatDice(cell + 3.0), FlatDice(cell + 17.0)) - 0.5;
      vec2 from = p - (cell + 0.5 + 0.5 * moved);
      // Longer one way than the other, as a leaf is.
      float turn = 6.2831853 * FlatDice(cell + 29.0);
      vec2 along = vec2(cos(turn), sin(turn));
      float apart = length(vec2(dot(from, along) * 0.72,
                                dot(from, vec2(-along.y, along.x)) * 1.4));
      if (apart < nearest) {
        nearest = apart;
        dab = cell;
      }
    }
  }
  float dice = FlatDice(dab + 41.0);
  float far = smoothstep(45.0, 100.0, away);
  float rim = 1.0 - abs(dot(built, view));
  float gaps = (0.09 + 0.5 * smoothstep(0.5, 0.95, rim)) * (1.0 - far);
  float gap = step(FlatDice(dab + 67.0), gaps);
  // Lit from over the sun's shoulder, with each dab on its own side of the
  // edges between the tones.
  vec3 key = normalize(0.75 * sun + 0.2 * view + vec3(0.0, 0.8, 0.0));
  float lit = dot(facing, key) + 0.75 * (dice - 0.5) * (1.0 - far);
  vec3 bright = own * styleLight * vec3(1.12, 1.05, 0.82);
  vec3 middle = own * styleLight * vec3(0.9, 0.84, 0.72);
  vec3 deep = own * styleShade * vec3(1.0, 0.66, 0.62) * 0.78;
  vec3 shown = mix(deep, middle, smoothstep(-0.2, -0.16, lit));
  shown = mix(shown, bright, smoothstep(0.3, 0.34, lit));
  shown *= 0.93 + 0.14 * FlatDice(dab + 53.0);
  shown = mix(shown, deep * 0.62, gap);
  return shown + own * lamps;
}

// `shut` is from 0 to 1, how shut in from the sky a place is, which the foot
// of a wall in a street is more than its top.
vec3 PaintSurface(vec3 own, vec3 lamps, vec3 aglow, vec3 at, vec3 facing,
                  float sunny, float shut, float kind) {
  vec3 sun = normalize(styleFrom);
  vec3 view = normalize(styleEye - at);
  float away = distance(at, styleEye);
  // The face as it's built, which the rounded normal leans from at the edges
  // of a stone.
  vec3 crossed = cross(dFdx(at), dFdy(at));
  vec3 built = dot(crossed, crossed) > 1e-20 ? normalize(crossed) : facing;
  if (kind == kClimbed) {
    built = facing;
  }
  if (kind == kLeaves) {
    return PaintCrown(own, lamps, at, facing, built, view, sun, away);
  }
  // Worn paint, in broad patches and in finer ones that run down a wall.
  float flat_on = step(0.7, abs(built.y));
  float broad = StyleNoise(at * 0.45) - 0.5;
  // Finer on the ground, where it has to show inside a paving stone.
  float grit = mix(2.4, 5.2, flat_on);
  float fine = StyleNoise(vec3(at.x * grit, at.y * mix(0.4, 2.4, flat_on),
                               at.z * grit) + 7.0) - 0.5;
  float near = 1.0 - smoothstep(60.0, 140.0, away);
  float worn = 1.0 + stylePaint * near *
                         (0.3 * broad + mix(0.22, 0.34, flat_on) * fine);
  // Warm where it's stained and cool where it's bare, and deeper and warmer
  // toward the foot of a wall.
  vec3 paint = own * worn *
               mix(vec3(0.9, 0.97, 1.12), vec3(1.1, 1.0, 0.84),
                   smoothstep(-0.25, 0.25, broad - 0.6 * fine)) *
               mix(vec3(1.0), vec3(0.86, 0.74, 0.7), stylePaint * shut);
  vec3 key = normalize(vec3(sun.x, max(sun.y, 0.3), sun.z));
  float past = 0.02;
  if (kind == kBark) {
    key = normalize(vec3(sun.x, 0.0, sun.z) + 0.6 * vec3(view.x, 0.0, view.z) +
                    vec3(0.0, 0.2, 0.0));
    facing = normalize(vec3(facing.x, 0.3 * facing.y, facing.z));
    past = 0.15;
    sunny = 1.0;
#ifdef BARK
    paint *= (1.0 + 0.16 * barkHere.tone) *
             mix(vec3(1.0), vec3(0.52, 0.44, 0.46), barkHere.cut) *
             (1.0 + 0.22 * barkHere.edge);
#endif
  }
  // A wall is in the light or out of it as a whole, by the way it's built,
  // while the ground turns from the light as smoothly as it rolls.
  float form =
      dot(kind == kBark ? facing : mix(built, facing, flat_on), key) + past;
  // A cast shadow is a clear shape with a soft edge.
  float open = smoothstep(0.15, 0.85, sunny);
  float turn = mix(0.07, 0.3, flat_on);
  float tone = smoothstep(-turn, turn, form) * open;
  tone = mix(tone, 0.8, 0.85 * smoothstep(90.0, 260.0, away));
  // A stone is lighter at the edge that leans to the sun, and darker at the
  // one that leans away.
  float lean = clamp(dot(facing - built, key), -0.4, 0.4) * near;
  // A shadow is laid in one color, which takes the hues of what's in it
  // nearer to one another. Leaves stay green in it.
  vec3 calm = mix(paint, vec3(dot(paint, vec3(0.3, 0.59, 0.11))),
                  (kind == kCreeper ? 0.1 : 0.55) * stylePaint);
  vec3 shown = mix(calm * styleShade, paint * styleLight, tone) *
               (1.0 + 0.9 * lean * (0.45 + 0.55 * tone));
  return shown + paint * lamps + aglow;
}
