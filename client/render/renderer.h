#ifndef NANOMMO_CLIENT_RENDER_RENDERER_H_
#define NANOMMO_CLIENT_RENDER_RENDERER_H_

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/blows.h"
#include "client/figures/characters.h"
#include "client/figures/cloaks.h"
#include "client/figures/corruption.h"
#include "client/figures/drop_models.h"
#include "client/figures/fx.h"
#include "client/figures/held_poses.h"
#include "client/figures/limbs.h"
#include "client/figures/lying_drops.h"
#include "client/figures/reactions.h"
#include "client/figures/spiders.h"
#include "client/figures/telegraphs.h"
#include "client/render/camera.h"
#include "client/render/cube.h"
#include "client/render/depth_layer.h"
#include "client/render/glow.h"
#include "client/render/graphics.h"
#include "client/render/house_cut.h"
#include "client/render/instances.h"
#include "client/render/parting.h"
#include "client/render/reflections.h"
#include "client/render/shadows.h"
#include "client/render/style.h"
#include "client/render/tally.h"
#include "client/render/wires.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/automatons.h"
#include "client/scenery/blaze.h"
#include "client/scenery/blight.h"
#include "client/scenery/campfires.h"
#include "client/scenery/castle/castle.h"
#include "client/scenery/chunks.h"
#include "client/scenery/crossing.h"
#include "client/scenery/daylight.h"
#include "client/scenery/falls.h"
#include "client/scenery/far_land.h"
#include "client/scenery/fireworks.h"
#include "client/scenery/fish.h"
#include "client/scenery/flocks.h"
#include "client/scenery/grass.h"
#include "client/scenery/ground_map.h"
#include "client/scenery/knots.h"
#include "client/scenery/lilies.h"
#include "client/scenery/low_clouds.h"
#include "client/scenery/roads.h"
#include "client/scenery/sea.h"
#include "client/scenery/sky.h"
#include "client/scenery/sky_land.h"
#include "client/scenery/spills.h"
#include "client/scenery/splashes.h"
#include "client/scenery/terminals.h"
#include "client/scenery/tower_magic.h"
#include "client/scenery/trees.h"
#include "client/scenery/undergrowth.h"
#include "client/scenery/underwater.h"
#include "client/scenery/wake.h"
#include "client/scenery/weather.h"
#include "common/content/content.h"
#include "common/content/monsters.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

class Doors;
class Movers;

/// Draws the world. Draw() runs these passes in order.
///
/// ```
///   DrawShadowMap()    ShadowMap    depth    2048^2  from the sun, 44 m
///   GlowMap::Cast()    Plan, two    RGBA16F  256^2   point lights, 128 m
///   Sky::CastShade()   Plan         RGBA8    128^2   cloud shadows, 400 m
///   DrawReflections()  Reflections  RGBA16F  half    mirrored camera
///         |
///         |  textures for world.frag and the other shaders
///         v
///   DrawOpaque()       frame_ of PostProcess, RGBA16F and depth
///         |            sky, grass, land front to back, props, figures
///         v
///   DrawTransparent()  same target without depth writes
///         |            contact shadows, sea, weather, effects
///         v
///   Fx::DrawBends()    heat_ of PostProcess, shares its depth
///         |
///         v
///   PostProcess::Draw()
/// ```
class Renderer {
 public:
  explicit Renderer(const Content& content = Content());
  ~Renderer();

  Renderer(const Renderer&) = delete;
  Renderer& operator=(const Renderer&) = delete;

  void Draw() const;

  void DrawPreview(const Figure& figure, const Camera3D& camera) const;
  /// With the effects of their skills. Call fx.Update() before it.
  void DrawPreview(const std::vector<Figure>& figures, Fx& fx,
                   const Terrain& ground, const Camera3D& camera) const;

  /// Item icon with uniform lighting.
  void DrawUnlit(uint32_t item, const Camera3D& camera) const;
  /// Equipment of a figure. on_head writes the depth of the bare body first,
  /// which hides what's behind the head.
  void DrawUnlit(const Figure& figure, const Camera3D& camera,
                 bool on_head) const;

  void Clear() const;

  void set_background(const std::array<float, 3>& background) {
    atmosphere_.sky = background;
  }

  /// Without a call, the land's default atmosphere stays.
  void set_sky(const protocol::Sky& sky, const Showing& showing) {
    sky_ = sky;
    showing_ = showing;
  }

  /// Modifies the atmosphere after time of day and weather. For films.
  void set_adjust(std::function<void(Atmosphere&)> adjust) {
    adjust_ = std::move(adjust);
  }

  /// Atmosphere of the last frame.
  const Atmosphere& atmosphere() const { return atmosphere_; }

  Weather& weather() { return *weather_; }
  Fireworks& fireworks() { return *fireworks_; }
  /// Interpolated between weather changes. Also drives the sounds.
  const protocol::Sky& shown_sky() const { return blend_.falling(); }

  const std::vector<Vector3>& campfires() const { return campfires_; }
  const std::vector<Plunge>& plunges() const;
  /// Loops of the clockwork figures and the fountains.
  std::vector<Playing> playing() const;
  /// Seconds since the Unix epoch, which keep the clockwork figures of all
  /// clients in step. Without it they start with the land.
  void set_wall_clock(double seconds) { wall_clock_ = seconds; }

  const Camera3D& camera() const { return camera_; }
  /// `follows` enables Parting between the camera and its target.
  void set_camera(const Camera3D& camera, bool follows = false) {
    camera_ = camera;
    follows_ = follows;
  }

  /// Off draws dark discs below figures instead.
  void set_shadows(bool on) { shadows_ = on; }
  /// Haze and point lights.
  void set_soft_light(bool on) { soft_light_ = on; }
  /// Off reflects the sky colors alone.
  void set_reflections(bool on) { reflections_on_ = on; }
  /// Collision boxes of the town for FollowCamera.
  const std::vector<Bulk>& bulks() const { return bulks_; }
  /// Index of the player's house for FollowCamera, or -1.
  int inside() const { return cut_.inside(); }

  void set_grass(GrassDetail detail) { grass_detail_ = detail; }

  void set_heavy_blows(float share) { heavy_blows_ = share; }

  /// Parts of the scene that Draw() can skip, for profiling and debugging.
  struct Parts {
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

    bool operator==(const Parts&) const = default;
  };
  void set_parts(const Parts& parts) { parts_ = parts; }

  /// Wireframe mode.
  Wires& wires() { return wires_; }
  /// Lights the pane of a terminal of the land. The share goes from 0 to 1.
  void set_lit_pane(int terminal, float share);

  /// Called by set_terrain() after each part of a land, with its name. For
  /// nanommo_client_bench.
  void set_progress(std::function<void(std::string_view part)> progress) {
    progress_ = std::move(progress);
  }

  /// `land` is an index into Lands().
  void set_terrain(const Terrain& terrain, int land);
  /// Overrides the colors of the land.
  void set_terrain(const Terrain& terrain, int land, const Look& look);
  /// Removes the figures, the knots and the traces of the weather, as
  /// set_terrain() does, and keeps the land.
  void Empty();

  void set_cubes(std::vector<Cube> cubes) { cubes_ = std::move(cubes); }
  /// Stands a room in the land, until set_terrain() or nullptr.
  void set_hall(std::unique_ptr<Castle> hall, std::vector<Bulk> bulks = {});
  bool has_hall() const { return hall_; }
  /// Sets the cubes and the knots of the land's gates, until set_terrain().
  void set_gates();
  /// Empty without set_gates().
  const std::vector<Knot>& knots() const { return knots_->all(); }
  /// Pulls the own figure into the closest knot, and lets it form again on
  /// false.
  void set_swallowed(bool swallowed);

  const std::vector<LyingDrop>& drops() const { return drops_; }
  void set_drops(std::vector<LyingDrop> drops);
  const DropModels& drop_models() const { return *drop_models_; }

  /// Point lights in addition to the land's.
  void set_lamps(std::vector<PointLight> lamps) { lamps_ = std::move(lamps); }

  /// Applies reloaded content at runtime.
  void Reload(const Content& content);

  void Reshade(const Content& content);

  /// GPU statistics of the last Draw().
  struct Work {
    int draws = 0;
    int triangles = 0;
    int shadow_draws = 0;
    int reflected_draws = 0;
    /// Draw calls per pass, 0 where DrawnSoFar() isn't supported.
    Tally shadows;
    Tally mirror;
    Tally world;
  };
  const Work& work() const { return work_; }

  const std::vector<Figure>& figures() const { return figures_; }
  /// By item. Those whose rider is off stay until they have crumbled.
  const std::vector<std::pair<uint32_t, Figure>>& mounts() const {
    return mounts_;
  }
  /// The pet of a player, or nullptr without one to see.
  const Figure* PetOf(uint32_t player) const;
  /// Offset of a floating island on the move, for a body at `at` in the game's
  /// terrain, where the islands are at rest. figures() have theirs.
  float LiftAt(Vector3 at) const;
  /// Share of the view from above, [0, 1], by the height of the camera over the
  /// ground. 0 in a land without floating islands.
  float Aloft() const;
  void set_figures(std::vector<Figure> figures);

  /// nullopt if the figure isn't walking or running.
  std::optional<Gait> GaitOf(const Figure& figure) const;

  /// Player hit frames of the last Animate().
  const std::vector<Contact>& contacts() const { return contacts_; }

  void Animate(float seconds);

  void Struck(uint32_t monster, uint32_t player) {
    reactions_.Hit(monster, player);
    held_poses_.Hit(monster, player);
  }

  /// Strength of a heavy hit, [0, 1]. Fades out over kJoltTime seconds.
  static constexpr float kJoltTime = 0.45f;
  void Jolt(float strength);
  float jolt() const;

  std::optional<Fx::Impact> flash() const { return fx_->Flash(); }

  /// Monster id, or the player id of a duel opponent.
  void set_target(uint32_t target, uint32_t player = 0) {
    target_ = target;
    target_player_ = player;
  }

  void set_destination(std::optional<Vector3> destination) {
    destination_ = destination;
  }

  void set_flag(std::optional<Vector3> flag) { flag_ = flag; }

  void set_telegraphs(std::map<uint32_t, Telegraph> telegraphs);

  void set_clear(float clear) { clear_ = clear; }

  /// Particle effect of players who appear or respawn.
  void set_arrivals(bool on) { arrivals_ = on; }

  /// Corrupted ground of the land.
  void set_blighted(std::vector<Blighted> patches) {
    blighted_ = std::move(patches);
  }

  void set_hairline(Vector3 color) { hairline_ = color; }

  void set_heat(unsigned int framebuffer) { heat_ = framebuffer; }

 private:
  /// The pet of a player, or 0 as `item` for one without. It takes the times of
  /// a mount, see Saddled, and is away while its owner flies or swims.
  struct Pet {
    uint32_t item = 0;
    float since = 0.0f;
    std::optional<float> left;
    Figure figure;
    /// Radians that its owner has turned to it.
    float turned = 0.0f;
    /// Risen since its owner began to stroke it.
    int hearts = 0;
  };

  void Dress(const Content& content);
  void UseShaders();
  static std::array<Shader, 3> LoadCellShaders();
  void UnloadTerrain();
  /// Shaders with the lighting of world.frag.
  std::vector<Shader> WorldShaders() const;
  /// Adds the light of a lightning flash to the atmosphere. The bolt casts no
  /// shadows, since a moved light would redraw all shades for a moment.
  void Strike();
  /// Disables shadows, cloud shadows and point lights, for previews.
  void LightAlone() const;
  void BeginPreview(const Camera3D& camera, bool lit = true) const;
  void DrawStill(const Model& model) const;
  /// Collects the trees and buildings that Parting affects.
  void Part(const Camera3D& camera) const;
  /// First triangle and count.
  using Run = std::pair<int, int>;
  /// Triangles from `from` up to `to` that are neither `hidden` nor drawn by
  /// DrawParting().
  std::vector<Run> Kept(const Model& model, int from, int to,
                        std::vector<Run> hidden = {}) const;
  /// Skips triangles that DrawParting() draws, those before `from` and the
  /// `hidden` ones.
  void DrawWhole(const Model& model, int from,
                 const std::vector<Run>& hidden = {}) const;
  void DrawRuns(const Model& model, std::span<const Run> runs) const;
  /// The bark at the front of the chunks' meshes.
  void DrawBark(std::span<const std::pair<float, const Chunk*>> standing) const;
  void DrawParting(std::span<const Model* const> models) const;
  /// Finds what HouseCut can leave out, once per house.
  /// Leaves out the canyon rock between the camera and the player.
  void CutRock(const Camera3D& camera) const;
  void FindCut();
  /// The parts of a house that are on their way out or back, in dots.
  void DrawCut() const;
  /// Whether something at a place hangs on the house that's cut open.
  bool CutAway(Vector3 at) const;
  /// Whether the model has a part of the house that's cut open.
  bool Cuts(const Model& model) const;
  /// The rooms of windowed_. Adds the models that DrawParting() completes.
  void DrawRooms(std::vector<const Model*>& giving) const;
  /// The panes of windowed_, over the rooms behind them.
  void DrawGlass() const;
  /// Blends the trunks that cover the player over what's behind them, without
  /// a trace in the depth buffer.
  void DrawFaded() const;
  /// Color of the ground with its turf, for cells cut from it.
  Color GroundUnder(const Terrain& terrain, float x, float z) const;
  void DrawCounted(const Mesh& mesh, const Material& material,
                   const Matrix& transform) const;
  const Model& ModelOf(const Cube& cube) const;
  Matrix PlaceOf(const Cube& cube) const;
  void DrawTextured(const Cube& cube) const;
  /// Outside of a frame's passes, for a preview.
  void DrawFigure(const Figure& figure) const;
  void AddCube(const Cube& cube, float dissolve, Instances& into) const;
  void AddFigure(const Figure& figure, Instances& into,
                 Instances* cells = nullptr) const;
  const Mesh& MeshOf(const SpiderPart& part) const;
  void AddSpiderCells(const Figure& figure, std::span<const SpiderPart> parts,
                      Instances& into) const;
  /// Fills bodies_drawn_ and cubes_drawn_ for the passes of a frame.
  void Gather() const;
  /// Draws the cubes in the view. Returns their number.
  int DrawCubes(
      Shader shader,
      const std::function<bool(Vector3 at, float reach)>& shown) const;
  /// Draws figures, pets and mounts. Returns the number of figures.
  int DrawBodies(Shader shader, bool shadows,
                 const std::function<bool(const Figure&)>& shown) const;
  Characters::ItemFaces FacesOf(uint32_t item) const;
  /// The steps of Animate().
  void AnimateFigures(float seconds);
  void MovePets(float seconds);
  void SendHearts(Pet& pet);
  /// The pet item that `owner` wears, or 0.
  uint32_t PetWornBy(const Figure& owner) const;
  /// Of the water at the owner or at the pet, whichever is deeper.
  float DepthBy(const Figure& owner, const Pet& pet) const;
  void Follow(Figure& pet, const Figure& owner, float seconds) const;
  /// Figures in arriving_, leaving_ and swallowed_.
  void ComeAndGo(float seconds);
  /// Light and storey of the castle.
  void FollowIndoors(float seconds);
  /// Things thrown into the water, fish and lilies.
  void AnimateWater(float seconds);
  /// Sets shown_.
  void UpdateWeather(float seconds);
  /// What the wind and the time of day move.
  void AnimateScenery(float seconds);
  /// Swings the doors open for the figures close by.
  void MoveDoors(float seconds);
  void UpdateAtmosphere(float seconds);
  /// Moves swimmers up and down with the waves.
  void Float(const Terrain& terrain, std::vector<Figure>& figures) const;
  void Ride(Figure& rider);
  /// The mount that a rider wears, or 0.
  uint32_t MountOf(const Figure& rider) const;
  /// Puts the rider `seated` of the way into the saddle.
  void Seat(Figure& rider, uint32_t item, const Figure& mount, float seated);
  /// Leaves the mounts to the petals whose riders got off or are gone.
  void Dismount();
  void Scatter(const Figure& figure);
  /// False if no knot is close enough.
  bool Swallow(const Figure& figure);
  /// Moves a swallowed figure into its knot.
  void Pull(Figure& figure) const;
  /// Starts the arrival effect for new figures.
  void Arrive(std::vector<Figure>& figures);
  /// The body that a figure is drawn with, or null without one.
  const Characters* LooksFor(const Figure& figure) const;
  std::unique_ptr<Characters> LooksOf(const Content& content,
                                      const std::string& body, float height,
                                      bool heels = false) const;
  /// [0, 1]. 0 at night or with shadows off.
  float ShadowStrength(const Atmosphere& atmosphere) const;
  void DrawShadowMap(const Atmosphere& atmosphere) const;
  /// False if no reflecting water is in view.
  bool DrawReflections(const Camera3D& camera,
                       const Atmosphere& atmosphere) const;
  /// Circles where grass is pressed down, around figures and loot.
  std::vector<Foot> Feet() const;
  /// What the passes of a Draw() share.
  struct Frame {
    /// With the zoom and the shake of heavy blows.
    Camera3D camera{};
    /// Set after BeginMode3D().
    Matrix view_projection{};
    Atmosphere atmosphere;
    /// As the shaders get it, without fog if the part is off. Culling keeps
    /// using `atmosphere`.
    Atmosphere seen;
    /// See Aloft().
    float aloft = 0.0f;
    /// See ShadowStrength().
    float strength = 0.0f;
    bool underwater = false;
    /// Whether reflections_ is from this frame.
    bool reflected = false;
  };

  /// Sets the clip planes, and gathers the effects, figures and cubes.
  Frame StartFrame() const;
  void GatherEffects(const Atmosphere& atmosphere) const;
  static void GatherEffects(Fx& fx, const Fx::Scene& scene,
                            const Camera3D& camera);
  Camera3D ShakenCamera() const;
  /// Shaders that get the wireframe and the style.
  std::vector<Shader> FrameShaders() const;
  /// Sets the uniforms that stay the same for the whole frame.
  void ShadeFrame(const Frame& frame) const;
  void CastLights(const Frame& frame) const;
  void ShadeByClouds(const Frame& frame, std::span<const Shader> shaders) const;

  bool InView(const Frame& frame, const BoundingBox& box) const;
  /// Regardless of the fog.
  static bool InView(const Frame& frame, Vector3 at, float reach);
  /// Adds to work_.
  void Count(int draws, int triangles) const;

  /// Sky, land, props and figures.
  void DrawOpaque(const Frame& frame) const;
  /// Before the land, which it occludes. Grass casts no shadows.
  void DrawVegetation(const Frame& frame) const;
  void DrawGrass(Grass& grass, const Blight& blight, const Frame& frame) const;
  void DrawPlants(Undergrowth& undergrowth, const Grass* grass,
                  const Blight& blight, const Frame& frame) const;
  void DrawLand(const Frame& frame) const;
  void DrawIslands(const Frame& frame) const;
  /// Front to back for early depth rejection, details before their surfaces.
  /// Returns the models that DrawParting() completes.
  std::vector<const Model*> DrawChunks(const Frame& frame) const;
  /// Chunks to draw, the closest first, with their distance. From above, those
  /// further than kDetailFar are drawn from far_land_ and left out.
  std::vector<std::pair<float, const Chunk*>> DrawFarLand(
      const Frame& frame) const;
  /// Decals, which can overlap, without depth writes.
  void DrawMarks(const Frame& frame) const;
  void DrawProps(const Frame& frame) const;
  void DrawFigures(const Frame& frame) const;
  void DrawDrops(const Frame& frame) const;
  /// Fish, birds and other meshes that Animate() rebuilds.
  void DrawLiveMeshes() const;

  /// Water, weather and effects, after everything opaque.
  void DrawTransparent(const Frame& frame) const;
  /// Shadows below the figures, impacts, the ring of a duel, and fog.
  void DrawGroundMarks(const Frame& frame, const Terrain& terrain) const;
  /// Shafts of light too if the camera is below its surface.
  void DrawSea(const Frame& frame) const;
  /// Draws the silhouettes of swimmers over the sea.
  void DrawSubmerged(const Frame& frame) const;
  void DrawLighthouses(const Frame& frame) const;
  void DrawFallingWater(const Frame& frame) const;
  void DrawWeather(const Frame& frame) const;
  void DrawEffects(const Frame& frame) const;
  /// Fires, windows, knots, skills and lamps.
  std::vector<PointLight> Lights(const Atmosphere& atmosphere) const;

  Atmosphere atmosphere_ = LookOf(0).atmosphere;
  int land_ = 0;
  std::optional<protocol::Sky> sky_;
  SkyBlend blend_;
  Showing showing_;
  std::function<void(Atmosphere&)> adjust_;
  std::function<void(std::string_view part)> progress_;
  Camera3D camera_ = GameCamera();
  bool follows_ = false;
  std::vector<Cube> cubes_;
  std::unique_ptr<Knots> knots_;
  TowerMagic tower_magic_;
  std::vector<LyingDrop> drops_;
  std::vector<Vector3> campfires_;
  std::vector<Lantern> lanterns_;
  struct Lamp {
    Vector3 at{};
    Color light{};
  };
  std::vector<Lamp> lighthouses_;
  std::vector<PointLight> town_lights_;
  /// Campfires without flicker.
  std::vector<PointLight> fires_;
  std::vector<Chimney> chimneys_;
  std::vector<TaperFlame> flames_;
  std::vector<PointLight> flame_lights_;
  std::vector<Bulk> bulks_;
  /// Of the land, before those of a hall.
  std::size_t land_bulks_ = 0;
  std::vector<PointLight> window_lights_;
  std::vector<Cube> stones_;
  std::vector<PointLight> lamps_;
  protocol::Sky shown_;
  std::vector<Figure> figures_;
  std::vector<Figure> leaving_;
  struct Swallowed {
    Vector3 knot{};
    Vector3 from{};
    float seconds = 0.0f;
  };
  /// Keyed by Who().
  std::map<uint64_t, Swallowed> swallowed_;
  bool arrivals_ = false;
  /// Keyed by Who(). Seconds since the arrival started.
  std::map<uint64_t, float> arriving_;
  bool new_land_ = true;
  std::vector<std::pair<Telegraph, float>> impacts_;
  uint32_t target_ = 0;
  uint32_t target_player_ = 0;
  std::optional<Vector3> destination_;
  std::optional<Vector3> flag_;
  std::map<uint32_t, Telegraph> telegraphs_;
  float clear_ = 1.0f;
  unsigned int heat_ = 0;
  float clock_ = 0.0f;
  float heavy_blows_ = 1.0f;
  float jolt_ = 0.0f;
  float jolted_at_ = -10.0f;
  mutable Work work_;
  Parts parts_;
  Wires wires_;
  /// A group of bodies_drawn_.
  struct Body {
    const Figure* figure = nullptr;
    bool pet = false;
    /// The depth pass can't dissolve a figure. One that crumbles has a second
    /// body for its shadow, whole and lowered into the ground.
    bool seen = true;
    bool casts = true;
  };
  mutable std::vector<Body> bodies_;
  mutable Instances bodies_drawn_;
  /// Corruption cells, in the groups of bodies_drawn_.
  mutable Instances cells_drawn_;
  mutable Instances cubes_drawn_;
  /// By the groups of cubes_drawn_.
  mutable std::vector<const Cube*> cubes_added_;
  mutable std::vector<const Cube*> textured_;
  mutable Instances alone_;

  Shader cube_shader_;
  int ragged_at_ = -1;
  /// For Instances.
  Shader character_shader_;
  Shader depth_shader_;
  Shader submerged_shader_;
  /// For the cells of figures, for still ones and for fog.
  std::array<Shader, 3> cell_shaders_;
  /// By kind and variant, built when first drawn.
  mutable std::map<std::pair<uint32_t, uint32_t>, std::unique_ptr<PartCells>>
      spider_cells_;
  Vector3 hairline_{0.85f, 1.0f, 0.9f};
  /// world.frag with bark.glsl, for the bark at the front of a chunk's mesh.
  /// The other surfaces go without its cost.
  Shader bark_shader_;
  /// world.frag with a discard, for geometry that Parting dissolves.
  Shader parting_shader_;
  mutable std::optional<Parting> gives_;
  TrunkFades fades_;
  std::vector<Trunk> trunks_;
  mutable DepthLayer faded_depth_;
  mutable std::map<const Model*, std::vector<Chunk::Stand>> parting_;
  /// The rooms in a frame whose windows are clear.
  mutable std::vector<const Chunk::Patch::Rooms*> windowed_;
  HouseCut cut_;
  struct Cuttable {
    const Model* model = nullptr;
    Chunk::Stand stand;
    bool glass = false;
  };
  /// Of the house at HouseCut::room().
  std::vector<Cuttable> cuttable_;
  int cuttable_room_ = -1;
  /// Triangles that cut_ or gives_ leaves out of a frame.
  mutable std::map<const Model*, std::vector<Run>> gone_;
  /// Of those, the rocks that are partly left, by how many of kShares.
  static constexpr int kShares = 8;
  mutable std::map<int, std::map<const Model*, std::vector<Run>>> thin_;
  bool shadows_ = true;
  bool soft_light_ = true;
  bool reflections_on_ = true;
  Model cube_;
  Model disc_;
  Model spire_;
  /// Unit sphere, and unit cylinder with y from 0 to 1.
  Model ball_;
  Model rock_;
  Model crystal_;
  Model limb_;
  Model skull_;
  Model taper_;
  Model abdomen_;
  std::vector<Chunk> chunks_;
  std::unique_ptr<Sea> sea_;
  Wake wake_;
  std::unique_ptr<Splashes> thrown_;
  std::unique_ptr<Blaze> blaze_;
  Blight blight_;
  std::unique_ptr<Panes> panes_;
  std::vector<Blighted> blighted_;
  std::unique_ptr<Falls> falls_;
  /// Null in a land without fountains.
  std::unique_ptr<Spills> spills_;
  float splashed_ = 0.0f;
  uint32_t splashes_ = 0;
  std::optional<std::array<float, 3>> fall_light_;
  std::unique_ptr<Fish> fish_;
  std::unique_ptr<Flocks> flocks_;
  std::unique_ptr<Lilies> lilies_;
  /// nullptr if the biome has no turf.
  std::unique_ptr<Grass> grass_;
  std::unique_ptr<Undergrowth> undergrowth_;
  /// nullptr if the land has no floating islands.
  std::unique_ptr<SkyLand> sky_land_;
  /// Of a land with floating islands.
  std::unique_ptr<FarLand> far_land_;
  std::unique_ptr<LowClouds> low_clouds_;
  GrassDetail grass_detail_ = GrassDetail::kHigh;
  std::unique_ptr<Movers> movers_;
  std::unique_ptr<Doors> doors_;
  std::unique_ptr<Automatons> automatons_;
  std::optional<double> wall_clock_;
  /// Middle of the falling water of each.
  std::vector<Vector3> fountains_;
  std::unique_ptr<Castle> castle_;
  /// Whether castle_ is from set_hall().
  bool hall_ = false;
  float indoors_ = 0.0f;
  /// Lowest and highest y of the player's current storey.
  Vector2 storey_{};
  float torchlit_ = 0.0f;
  std::optional<Terrain> terrain_;
  std::unique_ptr<Characters> characters_;
  std::map<uint32_t, std::unique_ptr<Characters>> monsters_;
  /// Of NPCs with an animal's body, by kind.
  std::map<uint32_t, std::unique_ptr<Characters>> npc_looks_;
  std::map<uint32_t, std::unique_ptr<Characters>> pet_looks_;
  std::map<uint64_t, Pet> pets_;
  std::unique_ptr<Cloaks> cloaks_;
  std::unique_ptr<DropModels> drop_models_;
  std::map<uint32_t, std::unique_ptr<Characters>> mount_looks_;
  std::vector<std::pair<uint32_t, Figure>> mounts_;
  /// ```
  ///  clock_   since       + kGathering       + kMountForming
  ///  petals   |-- gather --|
  ///  mount                 |------ forms ------|
  ///  rider                      |- gets on -|
  ///
  ///  clock_   left          + kCrumble
  ///  petals   |-- scatter ---|
  ///  mount    |-- crumbles --|
  ///  rider    |- gets off -|
  /// ```
  struct Saddled {
    uint32_t item = 0;
    float since = 0.0f;
    std::optional<float> left;
    /// As last drawn.
    Figure mount;
    bool seen = true;
  };
  /// Keyed by Who() of the rider.
  std::map<uint64_t, Saddled> saddled_;
  std::vector<Contact> contacts_;
  std::map<uint64_t, Limb> saddles_;
  std::unique_ptr<Fx> fx_;
  std::unique_ptr<Fireworks> fireworks_;
  Reactions reactions_;
  HeldPoses held_poses_;
  Limbs limbs_;
  Spiders spiders_;
  std::unique_ptr<Sky> sky_dome_;
  std::unique_ptr<Weather> weather_;
  /// Render targets are updated by Draw(), which is const.
  std::unique_ptr<ShadowMap> shadow_map_;
  std::unique_ptr<Reflections> reflections_;
  std::unique_ptr<GlowMap> glow_map_;
  std::unique_ptr<GroundMap> ground_map_;
  world::World world_;
  automatons::Automatons clockwork_;
  std::map<std::string, monsters::Body> monster_bodies_;
  rig::Rig rig_;
  campus::TowerLook tower_look_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_RENDERER_H_
