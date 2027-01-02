#ifndef NANOMMO_CLIENT_RENDER_RENDER_FRAME_H_
#define NANOMMO_CLIENT_RENDER_RENDER_FRAME_H_

#include <raylib.h>

#include "client/render/graphics.h"
#include "client/render/mesh_pass.h"
#include "client/render/renderer_programs.h"
#include "client/render/tally.h"
#include "client/render/uniforms.h"
#include "client/scenery/atmosphere.h"

namespace nanommo {

class GlowMap;
class LeafGaps;
class ShadowMap;
class Sky;

/// Parts of a scene that Renderer::Draw() can skip, for profiling and
/// debugging.
struct DrawnParts {
  bool sky = true;
  /// Terrain, trees and buildings.
  bool land = true;
  /// Includes undergrowth.
  bool grass = true;
  /// Sea, waterfalls, fish, lilies and the reflection.
  bool water = true;
  /// Cubes, props, movers and loot.
  bool props = true;
  /// Players, monsters, pets and mounts.
  bool figures = true;
  bool cloaks = true;
  /// Skills, fires and ground marks.
  bool effects = true;
  bool weather = true;
  /// Off keeps the culling distance of the fog.
  bool fog = true;

  bool operator==(const DrawnParts&) const = default;
};

/// GPU statistics of a Renderer::Draw().
struct DrawWork {
  int draws = 0;
  int triangles = 0;
  int shadow_draws = 0;
  int reflected_draws = 0;
  /// Draw calls per pass, 0 where DrawnSoFar() isn't supported.
  Tally shadows;
  Tally mirror;
  Tally world;
};

/// Shaders and maps of the renderer that the lands share.
struct SharedShading {
  const RendererPrograms* programs = nullptr;
  const ShadowMap* shadows = nullptr;
  const LeafGaps* leaf_gaps = nullptr;
  const GlowMap* glow = nullptr;
  const Sky* sky = nullptr;
};

/// What the passes of a Renderer::Draw() share. A land gets a copy with the
/// air over it, see Renderer::Over().
struct RenderFrame {
  /// With the zoom and the shake of heavy blows.
  Camera3D camera{};
  /// Without them, for culling and for the eye of the shaders.
  Camera3D steady{};
  /// The steady camera looks at the player.
  bool follows = false;
  /// Set after BeginMode3D().
  Matrix view_projection{};
  Atmosphere atmosphere;
  /// As the shaders get it, without fog if the part is off. Culling keeps
  /// using `atmosphere`.
  Atmosphere seen;
  /// See Renderer::Aloft().
  float aloft = 0.0f;
  /// Of the shadows, [0, 1]. 0 at night or with shadows off.
  float strength = 0.0f;
  bool underwater = false;
  /// Texture of the mirrored view, or 0 without one from this frame.
  unsigned int reflection = 0;
  /// Framebuffer of the heat haze, or 0.
  unsigned int heat = 0;
  /// Seconds.
  float clock = 0.0f;
  GrassDetail grass = GrassDetail::kHigh;
  LeafDetail leaves = LeafDetail::kHigh;
  DrawnParts parts;
  SharedShading shading;
  DrawWork* work = nullptr;

  bool InView(const BoundingBox& box) const;
  /// Regardless of the fog.
  bool InView(Vector3 at, float reach) const;
  void Count(int draws, int triangles) const;
  void Count(const MeshPass::Work& drawn) const;
};

/// Sets the fog of a shader with the lighting of world.frag.
void SetFog(const Uniforms& shader, const Atmosphere& atmosphere);
/// Sets the light, the fog and the weather too.
void SetAtmosphere(const Uniforms& shader, const Atmosphere& atmosphere);
/// For floating islands, which have their outlines against the sky.
Atmosphere AboveLand(Atmosphere atmosphere);

/// Constant value for meshes without the tangent attribute. Drawing with the
/// array enabled leaves it undefined.
void ResetExtras();

/// Disables blending in a scope, which allows early depth rejection.
class Unblended {
 public:
  Unblended();
  ~Unblended();

  Unblended(const Unblended&) = delete;
  Unblended& operator=(const Unblended&) = delete;
};

/// Whether draws in a scope write the alpha channel, a mask that marks grass
/// for the outlines. Transparent draws keep it. The sea writes it, which
/// removes outlines below water.
class AlphaMask {
 public:
  explicit AlphaMask(bool written);
  ~AlphaMask();

  AlphaMask(const AlphaMask&) = delete;
  AlphaMask& operator=(const AlphaMask&) = delete;

 private:
  static void Set(bool written);

  bool written_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_RENDER_FRAME_H_
