// Marks of use on what figures wear and hold, and on their hide and bones. They
// multiply the color of the surface, in tones with hard edges as the rest of
// the look. `at` is in meters on the mesh before the bones move it, and `up` is
// how far the mesh faces up there, from -1 to 1.

// Surface in figures.proto. What isn't worn has 0.
const float kCloth = 1.0;
const float kLeather = 2.0;
const float kSteel = 3.0;

// 1 over `edge` and 0 under it, over a width of `soft`.
float Over(float value, float edge, float soft) {
  return smoothstep(edge - soft, edge + soft, value);
}

float Under(float value, float edge, float soft) {
  return 1.0 - Over(value, edge, soft);
}

// Lines where a noise crosses the middle, `wide` in units of the noise.
float Crossed(float noise, float wide) {
  return 1.0 - smoothstep(0.5 * wide, wide, abs(noise - 0.5));
}

vec3 ClothWear(vec3 own, vec3 at, float up, float close) {
  // On white the folds would read as stains.
  float most = 1.0 - 0.55 * smoothstep(0.54, 0.64, min(own.r, min(own.g, own.b)));
  float fold = StyleNoise(at * vec3(17.0, 1.7, 17.0) + 3.0) + 0.1 * up;
  vec3 worn = vec3(1.0);
  worn -= most * vec3(0.17, 0.18, 0.13) * Under(fold, 0.38, 0.02);
  // The bottom of a deep fold, a stroke that tapers at both ends.
  worn -= most * vec3(0.2, 0.2, 0.16) * Under(fold, 0.27, 0.015);
  // Bleached where it stretches, with frayed edges.
  float thread = StyleNoise(at * vec3(83.0, 310.0, 83.0) + 7.0);
  float bleached = StyleNoise(at * vec3(5.3, 3.1, 5.3) + 17.0) +
                   0.22 * (thread - 0.5) + 0.08 * up;
  worn += most * vec3(0.11, 0.1, 0.09) * Over(bleached, 0.64, 0.02);
  worn *= 1.0 + 0.13 * close * (thread - 0.5);
  // Mud on the hems, splashed up in tongues over a paler stain.
  float splash = 0.7 * StyleNoise(vec3(at.x * 13.0, 2.0, at.z * 13.0)) +
                 0.3 * StyleNoise(vec3(at.x * 37.0, at.y * 9.0, at.z * 37.0));
  float over = at.y - 0.42 * splash;
  worn *= mix(vec3(1.0), vec3(0.88, 0.84, 0.79), Under(over, 0.3, 0.012));
  worn *= mix(vec3(1.0), vec3(0.8, 0.74, 0.68), Under(over, 0.13, 0.01));
  return worn;
}

vec3 LeatherWear(vec3 at, float up, float close) {
  float grain = StyleNoise(at * 131.0 + 5.0);
  float small = StyleNoise(at * vec3(29.0, 17.0, 29.0) + 19.0);
  // Greased by hands and weather, without an edge.
  float greased = StyleNoise(at * vec3(6.1, 4.3, 6.1) + 3.0) + 0.3 * (small - 0.5);
  vec3 worn = mix(vec3(0.8, 0.77, 0.77), vec3(1.07, 1.05, 1.03),
                  smoothstep(0.26, 0.7, greased + 0.08 * up));
  // Rubbed pale in short strokes, and creased where it bends.
  float rubbed = StyleNoise(at * vec3(41.0, 11.0, 41.0) + 13.0);
  worn *= 1.0 + 0.2 * Over(rubbed, 0.74, 0.02) * Over(greased, 0.46, 0.1);
  float crease = StyleNoise(at * vec3(8.0, 37.0, 8.0) + 11.0);
  worn *= 1.0 - 0.3 * Crossed(crease, 0.036) * Over(small, 0.56, 0.05);
  worn *= 1.0 + 0.22 * close * (grain - 0.5);
  return worn;
}

// Dull plate, brushed across. What it mirrors is the sky, the ground and the
// dark line of the horizon between them.
vec3 SteelWear(vec3 at, float up, vec3 facing, vec3 view, float close) {
  float small = StyleNoise(at.zxy * 23.0 + 19.0);
  float fine = StyleNoise(at * 71.0 + 3.0);
  float high = reflect(-view, facing).y + 0.2 * (small - 0.5);
  float tone = mix(0.88, 0.66, smoothstep(-0.6, -0.08, high));
  tone = mix(tone, 0.94, smoothstep(-0.03, 0.1, high));
  tone = mix(tone, 1.18, smoothstep(0.2, 0.9, high));
  float brushed = StyleNoise(at * vec3(17.0, 290.0, 17.0) + 7.0);
  vec3 worn = vec3(tone * (1.0 + 0.16 * close * (brushed - 0.5)));
  // Tarnish that ran down with the rain, and rust in specks.
  float run = StyleNoise(at * vec3(41.0, 2.6, 41.0) + 23.0);
  float stained = 0.55 * run + 0.3 * small + 0.15 * fine + 0.12 * up;
  worn *= mix(vec3(0.74, 0.67, 0.61), vec3(1.0),
              smoothstep(0.25, 0.46, stained));
  worn *= mix(vec3(1.0), vec3(0.84, 0.74, 0.66),
              Over(fine, 0.79, 0.03) * Over(small, 0.54, 0.1));
  float scratch = StyleNoise(at.yzx * vec3(47.0, 5.0, 5.0) + 7.0);
  worn *= 1.0 + 0.26 * Crossed(scratch, 0.018) * Over(small, 0.62, 0.04);
  return worn;
}

// Stained where it faces down, in two tones, with pits and cracks.
vec3 BoneWear(vec3 at, float up) {
  float small = StyleNoise(at.zxy * 23.0 + 19.0);
  float tone = 0.55 * StyleNoise(at * 9.0 + 3.0) + 0.45 * small + 0.13 * up;
  vec3 worn = mix(vec3(1.0), vec3(0.84, 0.77, 0.68),
                  1.0 - smoothstep(0.48, 0.51, tone));
  worn = mix(worn, vec3(0.54, 0.46, 0.43), 1.0 - smoothstep(0.36, 0.38, tone));
  float crack = StyleNoise(at * vec3(17.0, 7.0, 17.0) + 7.0);
  return worn * (1.0 - 0.38 * Crossed(crack, 0.024) *
                           smoothstep(0.52, 0.58, small));
}

// Hide in short strokes of two tones, darker underneath.
vec3 HideWear(vec3 at, float up) {
  float tone = StyleNoise(at * vec3(26.0, 26.0, 9.0) + 3.0) + 0.16 * up;
  return vec3((1.0 - 0.13 * (1.0 - smoothstep(0.33, 0.37, tone))) *
              (1.0 + 0.1 * smoothstep(0.7, 0.74, tone)));
}

// Weapons and shields have one mesh for the blade and the grip, which are told
// apart by their hue.
float SteelBy(vec3 own) {
  float most = max(own.r, max(own.g, own.b));
  float least = min(own.r, min(own.g, own.b));
  float plain = 1.0 - smoothstep(0.14, 0.3, (most - least) / max(most, 1e-3));
  return plain * smoothstep(0.1, 0.2, least);
}

// `made` is a surface from above, `away` is in meters from the camera, `facing`
// is the way out of the surface in the world and `view` the way to the camera.
vec3 Wear(vec3 own, vec3 at, float up, float made, bool bone, bool creature,
          vec3 facing, vec3 view, float away) {
  float near = 1.0 - smoothstep(14.0, 30.0, away);
  if (near <= 0.0) {
    return vec3(1.0);
  }
  float close = 1.0 - smoothstep(3.0, 9.0, away);
  vec3 worn;
  if (made > kSteel - 0.5) {
    worn = SteelWear(at, up, facing, view, close);
  } else if (made > kLeather - 0.5) {
    worn = LeatherWear(at, up, close);
  } else if (made > kCloth - 0.5) {
    worn = ClothWear(own, at, up, close);
  } else if (bone) {
    worn = BoneWear(at, up);
  } else if (creature) {
    worn = HideWear(at, up);
  } else {
    worn = SteelBy(own) > 0.5 ? SteelWear(at, up, facing, view, close)
                              : LeatherWear(at, up, close);
  }
  return mix(vec3(1.0), worn, near);
}
