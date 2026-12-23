// How a tree or a building gives way to the camera, as Parting::Left has it.

uniform vec3 lens;
// The way to the player's chest and how many meters it is, and what's up on
// the screen.
uniform vec4 toPlayer;
uniform vec3 upward;
// In meters from the lens, where they're gone and where they're whole, and at
// the player, half the width and half the height of the thinned part, 0 for
// none.
uniform vec4 leavesGive;
uniform vec4 woodGives;

// From 0, gone, to 1, whole.
float LeftBy(vec3 at, vec4 gives) {
  vec3 apart = at - lens;
  float near = smoothstep(gives.x, gives.y, length(apart));
  float along = dot(apart, toPlayer.xyz);
  if (along <= 0.0 || gives.z <= 0.0) {
    return near;
  }
  // Where the player's own distance would show it.
  vec3 seen = (apart / max(along, 0.01) - toPlayer.xyz) * toPlayer.w;
  float up = dot(seen, upward);
  float aside = sqrt(max(dot(seen, seen) - up * up, 0.0));
  float off = length(vec2(aside, up) / gives.zw);
  float covers = 0.55 * (1.0 - smoothstep(0.7, 1.6, off)) *
                 smoothstep(0.25, 0.9, toPlayer.w - along);
  return min(near, 1.0 - covers);
}

// Of leaves, or of bark, whose boughs up among the leaves go with them.
float Left(vec3 at, vec4 color) {
  bool bark = abs(color.a * 255.0 - 253.0) < 0.5;
  float over = at.y - lens.y - toPlayer.y * toPlayer.w;
  return LeftBy(at, mix(woodGives, leavesGive,
                        bark ? smoothstep(4.0, 9.0, over) : 1.0));
}

// Whether a pixel is one of the dots that are gone. They keep their place on
// the screen and lie evenly at each share.
bool Parted(float left) {
  return left <= fract(dot(floor(gl_FragCoord.xy),
                           vec2(0.75487767, 0.56984029)));
}
