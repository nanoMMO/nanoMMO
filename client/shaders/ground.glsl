// The map of a land's ground (ground_map.cc). Each place has how covered it is,
// how soon it has puddles, its height and how deep in a hollow it is.
uniform highp sampler2D groundMap;
// 0 without a land.
uniform float landHalf;
uniform vec2 landMiddle;

// In meters, from a place to the heights that give the slope of its hill.
const float kHillReach = 2.5;

vec2 OnGroundMap(vec2 at) {
  return (at - landMiddle) / (2.0 * landHalf) + 0.5;
}

vec4 GroundAt(vec2 at) {
  return textureLod(groundMap, OnGroundMap(at), 0.0);
}

// How squarely a light meets the hill at a place, whose ground is `height`
// high, or 1 off the ground. It goes by the heights around, since the triangles
// of a steep hill have creases between them.
float MeetsHill(vec3 at, float height, vec3 light) {
  float off = abs(at.y - height);
  if (off > 0.6) {
    return 1.0;
  }
  vec2 on = OnGroundMap(at.xz);
  float reach = kHillReach / (2.0 * landHalf);
  vec2 low = max(on - reach, 0.0);
  vec2 high = min(on + reach, 1.0);
  vec2 lean = vec2(textureLod(groundMap, vec2(low.x, on.y), 0.0).b -
                       textureLod(groundMap, vec2(high.x, on.y), 0.0).b,
                   textureLod(groundMap, vec2(on.x, low.y), 0.0).b -
                       textureLod(groundMap, vec2(on.x, high.y), 0.0).b) /
              (2.0 * landHalf * (high - low));
  return mix(dot(normalize(vec3(lean.x, 1.0, lean.y)), light), 1.0,
             smoothstep(0.3, 0.6, off));
}

// What a hillside leaves of the sun, which is as dark turned from it as the
// shadow at its foot.
float HillLeaves(float met, float strength) {
  return mix(1.0, smoothstep(0.02, 0.15, met), strength);
}
