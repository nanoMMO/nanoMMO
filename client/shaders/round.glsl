// A corner's rounded normal and its color among its neighbors', as
// PackRounded in triangles.cc packs them into the second texture coordinates,
// for the looks of style.glsl. A mesh without them has 0 there.

in vec2 vertexTexCoord2;

vec3 Rounded(vec3 flat_normal) {
  float code = abs(vertexTexCoord2.x);
  if (code < 4096.5) {
    return flat_normal;
  }
  vec2 folded =
      (vec2(floor(code / 4096.0), mod(code, 4096.0)) - 1.0) / 2047.0 - 1.0;
  vec3 unfolded = vec3(folded, 1.0 - abs(folded.x) - abs(folded.y));
  if (unfolded.z < 0.0) {
    unfolded.xy = (1.0 - abs(unfolded.yx)) *
                  vec2(unfolded.x >= 0.0 ? 1.0 : -1.0,
                       unfolded.y >= 0.0 ? 1.0 : -1.0);
  }
  return normalize(unfolded);
}

// The alpha is 1 for hair and what else takes a band of light. For what stands
// in the ground the color is the ground's, as PackGrounded packs it, and the
// alpha is 2.5 plus how high over it the corner is.
vec4 Massed(vec3 own) {
  if (abs(vertexTexCoord2.x) < 4096.5) {
    return vec4(own, 0.0);
  }
  float code = vertexTexCoord2.y;
  if (code < 0.0) {
    code = -code - 1.0;
    return vec4(mod(floor(code / 2048.0), 32.0) / 31.0,
                mod(floor(code / 32.0), 64.0) / 63.0, mod(code, 32.0) / 31.0,
                2.0 + floor(code / 65536.0) / 40.0);
  }
  return vec4(floor(code / 65536.0), mod(floor(code / 256.0), 256.0),
              mod(code, 256.0), vertexTexCoord2.x < 0.0 ? 255.0 : 0.0) / 255.0;
}
