#version 330
// Lets light through the crowns of trees, which are closed shapes, for spots of
// sun on the ground and an edge of leaves in place of a polygon's.
in vec2 crosses;
in float meets;
in float hem;
in float alpha;
// As in sway.glsl.
uniform vec2 swing;

// LeafGaps.
uniform sampler2D texture0;
// Meters after which it repeats.
const float kRepeats = 20.48;

void main() {
  // The alpha of leaves.
  if (abs(alpha * 255.0 - 252.0) < 0.5) {
    // The wind moves the gaps by up to 6 cm.
    vec2 at =
        crosses + 0.06 * swing.y * sin(0.6 * swing.x + 0.7 * crosses.yx);
    float gaps = textureLod(texture0, at / kRepeats, 0.0).r;
    float rim = max(1.0 - smoothstep(0.0, 0.6, abs(meets)),
                    smoothstep(0.55, 1.0, hem));
    if (gaps > mix(0.66, 0.3, rim)) {
      discard;
    }
  }
}
