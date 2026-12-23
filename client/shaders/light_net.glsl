// From 0 to 1, the lines of light that waves gather on a level plane, as a net
// of uneven cells.
float LightNet(vec2 at, float moment) {
  vec2 p = at + 0.4 * vec2(sin(at.y * 1.1 + moment * 0.5),
                           sin(at.x * 0.9 - moment * 0.4));
  float one = abs(sin(p.x * 1.5 + 1.3 * sin(p.y * 0.8 + moment * 0.3)));
  float two = abs(sin(p.y * 1.7 + 1.1 * sin(p.x * 1.0 - moment * 0.35)));
  float line = min(one, two);
  float soft = max(fwidth(line), 0.02);
  return 1.0 - smoothstep(0.13 - soft, 0.13 + soft, line);
}
