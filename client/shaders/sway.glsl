// What hangs in the wind, as the cloth and the lanterns of Chunks do.

// How far along its swing the wind is, in radians, and its strength.
uniform vec2 swing;

// A corner that the wind swings by this many meters east and south.
vec3 Swayed(vec3 at, vec2 by) {
  float turn = swing.x + dot(at.xz, vec2(0.31, 0.47));
  at.xz += by * swing.y * (sin(turn) + 0.4 * sin(2.3 * turn));
  return at;
}
