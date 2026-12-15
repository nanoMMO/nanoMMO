#include "client/scenery/sea.h"

#include <raymath.h>

#include <cmath>
#include <vector>

#include "client/render/glsl.h"
#include "client/render/triangles.h"

namespace nanommo {

namespace {

// Waves: three of them, each its own way and length, raise and lower each
// corner of the sea, less where it's shallow.
constexpr const char* kVertexShader = R"(#version 330
in vec3 vertexPosition;
uniform mat4 matModel;
uniform mat4 matView;
uniform mat4 matProjection;
uniform vec3 eye;
uniform float seconds;
uniform sampler2D ground;
uniform float halfSize;
uniform float cell;
uniform float height;
uniform float wavelength;
uniform float pace;
out vec3 world;
out float depth;
// From the ground up to the water, at each pixel.
out float gap;
// How deep the still sea is, at each pixel, as the ground under each triangle
// is flat.
out float under;
// How high up its wave that corner is, from 0 at the bottom to 1 at the top.
flat out float crest;

const vec2 kWays[3] = vec2[](vec2(1.0, 0.35), vec2(-0.45, 1.0),
                             vec2(0.6, -0.8));
// Each one's length, as a share of the longest's.
const float kLengths[3] = float[](1.0, 0.71, 0.53);

void main() {
  world = (matModel * vec4(vertexPosition, 1.0)).xyz;
  // The corner of the ground's cells under this corner of the sea, which is
  // the edge's past the edge of the terrain.
  ivec2 corner = clamp(ivec2(round((world.xz + halfSize) / cell)), 0,
                       textureSize(ground, 0).x - 1);
  float bottom = texelFetch(ground, corner, 0).r;
  under = world.y - bottom;
  // Far away, a cell is a few pixels, and waves that small only flicker.
  float calm = 1.0 - smoothstep(40.0, 100.0, distance(world.xz, eye.xz));
  // In the shallows, waves lap at the shore.
  calm *= mix(0.25, 1.0, smoothstep(0.0, 2.5, under));
  float wave = 0.0;
  for (int i = 0; i < 3; ++i) {
    vec2 way = normalize(kWays[i]);
    float k = 6.2831853 / (wavelength * kLengths[i]);
    // Each moves as fast as a wave of its length does at sea, at its pace.
    float phase = dot(way, world.xz) * k + seconds * pace * sqrt(9.8 * k);
    wave += sin(phase) / 3.0;
  }
  crest = 0.5 + 0.5 * wave;
  world.y += height * calm * wave;
  gap = world.y - bottom;
  gl_Position = matProjection * matView * vec4(world, 1.0);
  depth = gl_Position.w;
}
)";

// Facets: each triangle is lit flat, like the ground's, with the normal of its
// face. The water between them is coloured by how deep it is at each pixel,
// clear in the shallows and darker and thicker further out, with the sky
// reflected off each face, more of it the flatter we look across the water.
constexpr const char* kFragmentShader = R"(#version 330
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
)";

// In metres from the camera to each side of the sea, a little past the fog.
constexpr float kReach = 160.0f;

void Set(Shader shader, const char* name, const void* value, int type) {
  SetShaderValue(shader, GetShaderLocation(shader, name), value, type);
}

void SetColor(Shader shader, const char* name, Color color) {
  const Vector4 normalized = ColorNormalize(color);
  Set(shader, name, &normalized, SHADER_UNIFORM_VEC4);
}

}  // namespace

Sea::Sea(const Terrain& terrain, const Look& look)
    : shader_(LoadGlsl(kVertexShader, kFragmentShader)) {
  // A square around the camera, cut into the ground's cells, two triangles
  // each, the way the ground's are, which the waves move. So the ground under
  // each triangle is flat, and the gap up to the water is right at each pixel.
  const int cells = static_cast<int>(2.0f * kReach / Terrain::kCell);
  const auto corner = [](int i, int j) {
    return Vector3{i * Terrain::kCell - kReach, 0.0f,
                   j * Terrain::kCell - kReach};
  };
  Triangles grid;
  for (int j = 0; j < cells; ++j) {
    for (int i = 0; i < cells; ++i) {
      grid.Add(corner(i, j), corner(i + 1, j + 1), corner(i + 1, j), WHITE);
      grid.Add(corner(i, j), corner(i, j + 1), corner(i + 1, j + 1), WHITE);
    }
  }
  model_ = LoadModelFromMesh(grid.Upload());
  model_.materials[0].shader = shader_;
  Set(shader_, "reach", &kReach, SHADER_UNIFORM_FLOAT);

  const Liquid& liquid = look.sea;
  SetColor(shader_, "deep", liquid.deep);
  SetColor(shader_, "shallow", liquid.shallow);
  SetColor(shader_, "edge", liquid.edge);
  Set(shader_, "height", &liquid.height, SHADER_UNIFORM_FLOAT);
  Set(shader_, "wavelength", &liquid.wavelength, SHADER_UNIFORM_FLOAT);
  Set(shader_, "pace", &liquid.pace, SHADER_UNIFORM_FLOAT);
  Set(shader_, "glint", &liquid.glint, SHADER_UNIFORM_FLOAT);
  Set(shader_, "emission", &liquid.emission, SHADER_UNIFORM_FLOAT);

  // The ground's heights, one float a corner, as a texture the vertex shader
  // can read.
  const int corners = terrain.cells() + 1;
  std::vector<float> heights(corners * corners);
  const Grid<float> ground(heights.data(), corners, corners);
  for (int j = 0; j < corners; ++j) {
    for (int i = 0; i < corners; ++i) {
      ground[j, i] = terrain.Corner(i, j);
    }
  }
  ground_ = LoadTextureFromImage({.data = heights.data(),
                                  .width = corners,
                                  .height = corners,
                                  .mipmaps = 1,
                                  .format = PIXELFORMAT_UNCOMPRESSED_R32});
  // raylib hands the material's textures to the shader as it draws.
  model_.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = ground_;
  shader_.locs[SHADER_LOC_MAP_DIFFUSE] = GetShaderLocation(shader_, "ground");
  const float half_size = terrain.half_size();
  Set(shader_, "halfSize", &half_size, SHADER_UNIFORM_FLOAT);
  Set(shader_, "cell", &Terrain::kCell, SHADER_UNIFORM_FLOAT);
}

// UnloadModel leaves the model's shader and textures alone.
Sea::~Sea() {
  UnloadModel(model_);
  UnloadTexture(ground_);
  UnloadShader(shader_);
}

void Sea::Draw(const Camera3D& camera, const Atmosphere& atmosphere,
               float bands, float seconds) const {
  Set(shader_, "sun", atmosphere.sun.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "sunlight", atmosphere.sunlight.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "ambient", atmosphere.ambient.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "fogColor", atmosphere.sky.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "zenith", atmosphere.zenith.data(), SHADER_UNIFORM_VEC3);
  Set(shader_, "fogNear", &atmosphere.fog_near, SHADER_UNIFORM_FLOAT);
  Set(shader_, "fogFar", &atmosphere.fog_far, SHADER_UNIFORM_FLOAT);
  Set(shader_, "bands", &bands, SHADER_UNIFORM_FLOAT);
  Set(shader_, "eye", &camera.position, SHADER_UNIFORM_VEC3);
  Set(shader_, "seconds", &seconds, SHADER_UNIFORM_FLOAT);
  // It follows the camera a whole cell at a time, so that each corner of it
  // stays where a corner of the ground is, and the waves, which go by where
  // they are in the world, don't move with it.
  const float x =
      std::round(camera.position.x / Terrain::kCell) * Terrain::kCell;
  const float z =
      std::round(camera.position.z / Terrain::kCell) * Terrain::kCell;
  DrawMesh(model_.meshes[0], model_.materials[0],
           MatrixTranslate(x, Terrain::kSeaLevel, z));
}

}  // namespace nanommo
