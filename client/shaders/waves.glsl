// Three waves of the sea, for sea.vert and sea.frag. With JOINED, the sea is
// mixed from up to three waters by the shares of BlendAt().

const vec2 kWays[3] = vec2[](vec2(1.0, 0.35), vec2(-0.45, 1.0),
                             vec2(0.6, -0.8));
// As shares of the longest's.
const float kLengths[3] = float[](1.0, 0.71, 0.53);

uniform float seconds;
uniform float height;
uniform float wavelength;
uniform float pace;

// From -1 to 1. At a pace of 1, a wave is as fast as one of that length
// in deep water.
float WaveOf(vec2 at, float wavelength, float pace) {
  float wave = 0.0;
  for (int i = 0; i < 3; ++i) {
    vec2 way = normalize(kWays[i]);
    float k = 6.2831853 / (wavelength * kLengths[i]);
    wave += sin(dot(way, at) * k + seconds * pace * sqrt(9.8 * k)) / 3.0;
  }
  return wave;
}

vec2 SlopeOf(vec2 at, float height, float wavelength, float pace) {
  vec2 slope = vec2(0.0);
  for (int i = 0; i < 3; ++i) {
    vec2 way = normalize(kWays[i]);
    float k = 6.2831853 / (wavelength * kLengths[i]);
    slope += way * k * cos(dot(way, at) * k + seconds * pace * sqrt(9.8 * k));
  }
  return slope * (height / 3.0);
}

#ifdef JOINED
// Of the northern water, that of the land and the southern one. Height, length
// and pace of the waves, and glint.
uniform vec4 swells[3];
// Of the seams to the north and to the south.
uniform vec2 seams;
uniform float band;

// Shares of the three waters.
vec3 SharesAt(float z) {
  vec2 south = smoothstep(-0.5, 0.5, (z - seams) / band);
  return vec3(1.0 - south.x, south.x - south.y, south.y);
}
#endif
