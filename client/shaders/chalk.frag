#version 330
// Announcements, drawn in chalk on drifting smoke. In points from their
// corner of the screen, with y down.

in vec2 fragTexCoord;
in vec4 fragColor;
uniform sampler2D texture0;
// The corner in pixels from the bottom left of the frame, and a point's pixels.
uniform vec3 corner;
// How far down and across the smoke goes, in points.
uniform vec2 room;
// In seconds, since it was announced.
uniform float seconds;
// How much of the smoke is there, from 0 to 1, and how much of it has blown off.
uniform vec2 mist;
// How far the chalk has got, in points across.
uniform float drawn;
// 1 to draw the smoke, 0 for what's written on it.
uniform float wash;
// 1 under a panel, 0 at the top of the screen.
uniform float below;
uniform vec3 smoke;
uniform vec3 chalk;
out vec4 pixel;

// Drawn anew this many times a second, as a pencil film is.
const float kRedrawn = 7.0;

float Hash(vec2 p) {
  p = fract(p * vec2(0.1031, 0.1030));
  p += dot(p, p.yx + 33.33);
  return fract((p.x + p.y) * p.x * 43.7);
}

float Noise(vec2 p) {
  vec2 cell = floor(p);
  vec2 f = fract(p);
  f = f * f * (3.0 - 2.0 * f);
  return mix(mix(Hash(cell), Hash(cell + vec2(1.0, 0.0)), f.x),
             mix(Hash(cell + vec2(0.0, 1.0)), Hash(cell + vec2(1.0, 1.0)),
                 f.x), f.y);
}

float Cloud(vec2 p) {
  float sum = 0.0;
  float share = 0.5;
  for (int octave = 0; octave < 4; ++octave) {
    sum += share * Noise(p);
    p = mat2(1.6, 1.2, -1.2, 1.6) * p + 7.3;
    share *= 0.5;
  }
  return sum / 0.9375;
}

// How dark one layer of strokes is, `apart` points from each other.
float Strokes(vec2 p, vec2 along, float apart, float seed) {
  vec2 across = vec2(-along.y, along.x);
  float u = dot(p, along);
  float v = dot(p, across);
  v += 1.6 * (Noise(vec2(u * 0.018, v * 0.03) + seed) - 0.5) * apart;
  float line = floor(v / apart);
  float own = Hash(vec2(line, seed));
  float off = abs(fract(v / apart) - 0.5 - 0.3 * (own - 0.5));
  float thick = 0.12 + 0.2 * Noise(vec2(u * 0.045 + own * 40.0, line));
  // A stroke is lifted now and then.
  float down = smoothstep(0.22, 0.42, Noise(vec2(u * 0.014 + own * 90.0,
                                                 line * 1.7 + seed)));
  return down * (1.0 - smoothstep(thick - 0.1, thick + 0.12, off));
}

// The tooth of the board, which a light hand leaves bare.
float Tooth(vec2 p) {
  return 0.6 * Noise(p * 1.35) + 0.4 * Noise(p * 2.9 + 11.0);
}

void main() {
  vec2 at = vec2(gl_FragCoord.x - corner.x, corner.y - gl_FragCoord.y) /
            corner.z;
  float redraw = floor(seconds * kRedrawn);
  vec2 shaken = at + 1.1 * vec2(Hash(vec2(redraw, 1.0)),
                                Hash(vec2(redraw, 2.0)));
  const vec2 kSlant = vec2(0.82, -0.57);

  if (wash > 0.5) {
    vec2 share = at / room;
    vec2 drift = at * vec2(0.0052, 0.0092) - vec2(0.13, 0.02) * seconds;
    float warp = Cloud(drift * 0.7 + 3.0);
    float body = Cloud(drift * 1.6 + 2.2 * vec2(warp, 1.0 - warp));
    // Thickest behind the words, and gone in wisps before the room's edges.
    float away = length((share - vec2(0.24, 0.34)) / vec2(0.72, 0.6));
    away += 1.5 * (warp - 0.5) + 0.8 * (body - 0.5);
    float thick = 1.0 - smoothstep(0.1, 1.05, away);
    thick *= (1.0 - smoothstep(0.72, 1.0, share.x)) *
             (1.0 - smoothstep(0.7, 1.0, share.y));
    // The edge of the screen cuts it, and a panel thins it out.
    thick *= mix(1.0, smoothstep(0.0, 0.3, share.y + 0.5 * (warp - 0.5)),
                 below);
    float there = smoothstep(1.0 - 1.3 * mist.x, 1.4 - 1.3 * mist.x,
                             0.6 * body + 0.5 * thick);
    float gone = smoothstep(mist.y * 1.25 - 0.3, mist.y * 1.25, body);
    float amount = thick * (0.5 + 0.8 * body) * there * gone;

    // Shaded as with the side of the chalk, most where it thins out.
    float shade = smoothstep(0.03, 0.22, amount) *
                  (1.0 - 0.8 * smoothstep(0.2, 0.62, amount));
    float strokes = Strokes(shaken, kSlant, 5.5, 3.0);
    strokes = max(strokes, smoothstep(0.46, 0.56, warp) *
                  Strokes(shaken, normalize(vec2(0.95, -0.3)), 7.0, 17.0));
    strokes *= shade * smoothstep(0.25, 0.6, Tooth(shaken));
    float cover = 0.95 * smoothstep(0.0, 0.6, amount) * (0.72 + 0.4 * body);
    vec3 color = mix(smoke * (0.7 + 0.6 * body), chalk, 0.3 * strokes);
    pixel = vec4(color, clamp(cover + 0.2 * strokes, 0.0, 1.0) * fragColor.a);
    return;
  }

  vec2 texel = 1.0 / vec2(textureSize(texture0, 0));
  float inside = texture(texture0, fragTexCoord).a;
  float around = min(
      min(texture(texture0, fragTexCoord + vec2(texel.x, 0.0)).a,
          texture(texture0, fragTexCoord - vec2(texel.x, 0.0)).a),
      min(texture(texture0, fragTexCoord + vec2(0.0, texel.y)).a,
          texture(texture0, fragTexCoord - vec2(0.0, texel.y)).a));
  float outline = inside * (1.0 - around);
  // The hand goes over the words from the left, slanted as it holds the chalk.
  float hand = at.x + 0.35 * at.y + 14.0 * (Noise(at * 0.09) - 0.5);
  float reached = 1.0 - smoothstep(drawn - 26.0, drawn, hand);
  float filled = 1.0 - smoothstep(drawn - 170.0, drawn - 90.0, hand);
  float shading = max(Strokes(shaken, kSlant, 3.1, 29.0),
                      0.8 * Strokes(shaken, kSlant.yx * vec2(-1.0, 1.0), 4.3,
                                    41.0));
  float tooth = smoothstep(0.12, 0.5, Tooth(shaken));
  float body = inside * filled * (0.5 + 0.42 * shading) * (0.55 + 0.45 * tooth);
  float edge = outline * (0.72 + 0.28 * tooth);
  float gone = smoothstep(mist.y * 1.3 - 0.35, mist.y * 1.3,
                          Cloud(at * 0.02 - 0.2 * seconds));
  float amount = max(body, edge) * reached * gone;
  pixel = vec4(fragColor.rgb, amount * fragColor.a);
}
