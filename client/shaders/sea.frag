#version 330
// Facets: each triangle is lit flat, like the ground's, with the normal of its
// face. The water between them is coloured by how deep it is at each pixel,
// clear in the shallows and darker and thicker further out, with the sky
// reflected off each face, more of it the flatter we look across the water.

in vec3 world;
in float depth;
in float gap;
in float under;
flat in float crest;
uniform vec4 deep;
uniform vec4 shallow;
uniform vec4 edge;
uniform vec3 sun;
uniform vec3 sunlight;
uniform vec3 ambient;
uniform vec3 fogColor;
uniform vec3 zenith;
uniform float fogNear;
uniform float fogFar;
uniform float emission;
uniform float glint;
uniform float pace;
uniform float seconds;
uniform float bands;
uniform vec3 eye;
uniform float reach;
out vec4 pixel;

// In metres of water, how far the light goes into it before the deep colour
// has most of the way taken over from the shallow one.
const float kClearness = 0.7;
// In metres along the ground from where the water meets it, how wide the foam
// is on average.
const float kFoam = 0.3;

void main() {
  // How far the world moves from this pixel to the next one across and the
  // next one up. Both lie in the triangle's face, so across them is its
  // normal, the same for each of its pixels.
  vec3 surface = normalize(cross(dFdx(world), dFdy(world)));
  // Turned up, whichever way round the two were.
  if (surface.y < 0.0) {
    surface = -surface;
  }
  float sunlit = max(dot(surface, normalize(sun)), 0.0);
  if (bands > 0.0) {
    sunlit = min(floor(sunlit * bands), bands - 1.0) / (bands - 1.0);
  }
  float moment = seconds * pace;

  // From the shallow colour at the shore to the deep one, as the light that
  // comes back up from the ground fades in more and more water. Its alpha
  // goes the same way, from the ground showing through to hidden.
  float thick = 1.0 - exp(-max(under, 0.0) / kClearness);
  vec4 color = mix(shallow, deep, thick);
  // The tops of the waves give off the most light, and the bottoms none.
  vec3 light = ambient + sunlight * sunlit + emission * 4.0 * crest * crest;
  // What it adds to the ground behind, which shows through the rest.
  vec3 added = color.rgb * light * color.a;
  float hidden = color.a;

  // In the shallows, the waves gather the sun into wandering lines on the
  // ground, which the water still lets through.
  vec2 spot = world.xz * 0.8;
  float one = sin(spot.x + 1.3 * sin(spot.y * 0.7 + moment * 0.9) +
                  moment * 0.6);
  float two = sin(spot.y * 1.1 + 1.2 * sin(spot.x * 0.8 - moment * 0.7) -
                  moment * 0.5);
  float gathered = 1.0 - smoothstep(0.0, 0.35, abs(one + two));
  added += sunlight * sunlit * gathered * 0.35 * glint * (1.0 - thick) *
           (1.0 - hidden);

  // The sky, reflected off the face, from its colour at the horizon to the
  // one overhead the way the sky's own dome goes. Little of it comes back when
  // we look down into the water, and most when we look along it.
  vec3 eyeward = normalize(eye - world);
  vec3 bounced = reflect(-eyeward, surface);
  vec3 reflected =
      mix(fogColor, zenith, smoothstep(0.0, 0.6, max(bounced.y, 0.0)));
  float facing = clamp(dot(eyeward, surface), 0.0, 1.0);
  float mirror = glint * mix(0.06, 0.6, pow(1.0 - facing, 4.0));
  added = added * (1.0 - mirror) + reflected * mirror;
  hidden = 1.0 - (1.0 - hidden) * (1.0 - mirror);

  // The sun, reflected off the face where it comes back to the eye, as a
  // small bright spark with a soft sheen around it.
  float toward = max(dot(reflect(-normalize(sun), surface), eyeward), 0.0);
  vec3 spark =
      sunlight * glint * (3.0 * pow(toward, 160.0) + 0.15 * pow(toward, 12.0));
  added += spark;
  hidden = max(hidden, min(max(spark.r, max(spark.g, spark.b)), 1.0));

  // The ground's face under the water, from how the depth changes across the
  // pixels, which with the gap up to the water gives how far this pixel is
  // from the shore along the ground, however steep or gentle it is.
  vec3 bed = vec3(world.x, -under, world.z);
  vec3 slope = normalize(cross(dFdx(bed), dFdy(bed)));
  float shore = max(gap, 0.0) * abs(slope.y) / max(length(slope.xz), 0.01);
  float blur = max(fwidth(shore), 0.02);
  // Foam along the line where it meets the ground, a crust on lava, which
  // swells and thins along the shore as the waves come in.
  float swell = sin(world.x * 1.9 + moment * 1.1) *
                    sin(world.z * 1.6 - moment * 0.8) +
                0.5 * sin((world.x + world.z) * 3.1 - moment * 1.7);
  float width = kFoam * (1.0 + 0.4 * swell);
  float foam = 1.0 - smoothstep(width - blur, width + blur, shore);
  // Water washes a second, fainter line up the shore and draws it back, in
  // broken pieces, which lava is too thick to do.
  float tide =
      width + 0.45 + 0.3 * sin(moment * 1.2 + 0.4 * (world.x - world.z));
  float scatter = sin(world.x * 2.3 + world.z * 1.1 + moment * 0.5) +
                  sin(world.z * 2.9 - world.x * 0.7 - moment * 0.4);
  float pieces = smoothstep(-0.2, 0.5, scatter);
  float wash = 1.0 - smoothstep(0.04, 0.04 + 2.0 * blur, abs(shore - tide));
  foam = max(foam, 0.5 * wash * pieces * min(2.0 * glint, 1.0));
  float covered = foam * edge.a;
  added = added * (1.0 - covered) + edge.rgb * light * covered;
  hidden = 1.0 - (1.0 - hidden) * (1.0 - covered);

  float fog = clamp((depth - fogNear) / (fogFar - fogNear), 0.0, 1.0);
  // Into the sky towards the edge of the sea, wherever the fog ends.
  fog = max(fog, smoothstep(reach - 30.0, reach, distance(world.xz, eye.xz)));
  hidden = max(hidden, 0.001);
  pixel = vec4(mix(added / hidden, fogColor, fog), hidden);
}
