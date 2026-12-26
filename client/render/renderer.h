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
#include "client/render/instances.h"
#include "client/render/land_scene.h"
#include "client/render/reflections.h"
#include "client/render/render_frame.h"
#include "client/render/shadows.h"
#include "client/render/style.h"
#include "client/render/tally.h"
#include "client/render/wires.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/blight.h"
#include "client/scenery/castle/castle.h"
#include "client/scenery/daylight.h"
#include "client/scenery/falls.h"
#include "client/scenery/fireworks.h"
#include "client/scenery/knots.h"
#include "client/scenery/sky.h"
#include "client/scenery/tower_magic.h"
#include "client/scenery/trees.h"
#include "client/scenery/wake.h"
#include "client/scenery/weather.h"
#include "common/content/content.h"
#include "common/content/monsters.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

/// Draws the world, which is a list of lands. Each LandScene has the meshes and
/// textures of one land, and the renderer has what they share. Draw() runs
/// these passes in order, over all lands in each of them.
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
///
/// The lands split the plane, see Divide(). SceneAt() is the land of a place.
/// The world shaders have the ground map of one land at a time. Enter() sets it
/// before the draws of a land, and before those of the figures and props that
/// stand in it.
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

  /// Of all lands.
  std::vector<Vector3> campfires() const;
  std::vector<Plunge> plunges() const;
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
  /// Collision boxes of the town for FollowCamera, in the land of the camera's
  /// target.
  const std::vector<Bulk>& bulks() const;
  /// Index of the player's house for FollowCamera, or -1.
  int inside() const;

  void set_grass(GrassDetail detail) { grass_detail_ = detail; }

  void set_heavy_blows(float share) { heavy_blows_ = share; }

  using Parts = DrawnParts;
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

  /// Replaces all lands with this one, and removes the figures. `land` is an
  /// index into Lands().
  void set_terrain(const Terrain& terrain, int land);

  /// Uploads a land for Add(). The renderer goes on with the lands it has.
  /// `aloft` as in LandScene.
  std::unique_ptr<LandScene> Build(const Terrain& terrain, int land,
                                   bool aloft = false) const;
  /// Draws one more land. Its tile doesn't overlap the others.
  void Add(std::unique_ptr<LandScene> scene);
  /// Frees a land. The others stay as they are, up to their borders.
  void Remove(int land);
  /// Of the lands that are drawn.
  const std::vector<std::unique_ptr<LandScene>>& scenes() const {
    return scenes_;
  }

  /// Removes the figures, the knots and the traces of the weather, as
  /// set_terrain() does, and keeps the land.
  void Empty();

  void set_cubes(std::vector<Cube> cubes) { cubes_ = std::move(cubes); }
  /// Stands a room in the land of the camera's target, until set_terrain() or
  /// nullptr.
  void set_hall(std::unique_ptr<Castle> hall, std::vector<Bulk> bulks = {});
  bool has_hall() const;
  /// Sets the cubes and the knots of the lands' gates, until set_terrain().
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

  using Work = DrawWork;
  /// Of the last Draw().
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
  /// ground. 0 if no land has floating islands.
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
  /// Shares the plane, the light map and the sky out among the lands.
  void ShareOut();
  /// Moves the weather and the physics into the land of the camera's target.
  void FollowLand();
  /// The land whose territory has the place. Null without lands.
  LandScene* SceneAt(float x, float z) const;
  const Terrain* TerrainAt(float x, float z) const;
  /// The land of the camera's target.
  LandScene* Here() const {
    return SceneAt(camera_.target.x, camera_.target.z);
  }
  /// The lands by the distance of the camera to their tiles.
  std::vector<LandScene*> Nearest() const;
  bool HasCastle() const;
  void HangGates(const LandScene& scene);

  /// Shaders with the lighting of world.frag that the lands share.
  std::vector<Shader> SharedShaders() const;
  /// With those that a land has alone.
  std::vector<Shader> WorldShaders() const;
  /// Adds the light of a lightning flash to the atmosphere. The bolt casts no
  /// shadows, since a moved light would redraw all shades for a moment.
  void Strike();
  /// Disables shadows, cloud shadows and point lights, for previews.
  void LightAlone() const;
  void BeginPreview(const Camera3D& camera, bool lit = true) const;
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
  /// Sets shown_.
  void UpdateWeather(float seconds);
  /// What the wind and the time of day move.
  void AnimateScenery(float seconds);
  /// The figures that open doors or stand in their way.
  std::vector<Passer> Passers() const;
  /// See Darkness(). 0 for a land without nights.
  float DarknessIn(int land) const;
  void UpdateAtmosphere(float seconds);
  /// Moves swimmers up and down with the waves.
  void Float(std::vector<Figure>& figures) const;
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
  /// Circles where grass is pressed down, around figures and loot.
  std::vector<Foot> Feet() const;

  /// Sets the clip planes, and gathers the effects, figures and cubes.
  RenderFrame StartFrame() const;
  void GatherEffects(const Atmosphere& atmosphere) const;
  static void GatherEffects(Fx& fx, const Fx::Scene& scene,
                            const Camera3D& camera);
  Camera3D ShakenCamera() const;
  /// Shaders that get the wireframe and the style.
  std::vector<Shader> FrameShaders() const;
  /// Sets the uniforms that stay the same for the whole frame.
  void ShadeFrame(const RenderFrame& frame) const;
  void CastLights(const RenderFrame& frame) const;
  void ShadeByClouds(const RenderFrame& frame,
                     std::span<const Shader> shaders) const;

  /// Sets what the air over a land has from the land, which is the snow on its
  /// leaves and the light of its sea.
  void TakeAir(const LandScene& land, Atmosphere& air) const;
  /// The frame with the air over a land. That of the camera's target has it as
  /// it is.
  RenderFrame Over(const LandScene& land, const RenderFrame& frame) const;
  /// Sets the uniforms of world.frag that differ between lands.
  static void ShadeLand(Shader shader, const LandScene& land,
                        const Atmosphere& air);
  /// Binds the ground map of a land, and sets the shared shaders for it unless
  /// they are. Returns Over().
  RenderFrame Enter(const LandScene& land, const RenderFrame& frame) const;
  enum class Order { kNearFirst, kFarFirst };
  /// Calls `draw` for each land after Enter().
  void ForLands(const RenderFrame& frame,
                const std::function<void(LandScene&, const RenderFrame&)>& draw,
                Order order = Order::kNearFirst) const;
  /// The same for what stands in the lands, and once with null without lands.
  void ForPlaces(const RenderFrame& frame,
                 const std::function<void(const LandScene*,
                                          const RenderFrame&)>& draw) const;

  void DrawShadowMap(const RenderFrame& frame) const;
  /// False if no reflecting water is in view.
  bool DrawReflections(const RenderFrame& frame) const;
  /// Sky, lands, props and figures.
  void DrawOpaque(const RenderFrame& frame) const;
  void DrawProps(const RenderFrame& frame) const;
  void DrawFigures(const RenderFrame& frame) const;
  void DrawDrops(const RenderFrame& frame) const;

  /// Water, weather and effects, after everything opaque.
  void DrawTransparent(const RenderFrame& frame) const;
  /// Shadows below the figures, impacts, the ring of a duel, and fog.
  void DrawGroundMarks(const RenderFrame& frame) const;
  /// Shafts of light too if the camera is below the surface.
  void DrawSea(const RenderFrame& frame) const;
  /// Draws the silhouettes of swimmers over the sea of a land.
  void DrawSubmerged(const LandScene& land, const RenderFrame& frame) const;
  void DrawWeather(const RenderFrame& frame) const;
  void DrawEffects(const RenderFrame& frame) const;
  /// Fires, windows, knots, skills and lamps.
  std::vector<PointLight> Lights(const Atmosphere& atmosphere) const;

  Atmosphere atmosphere_ = LookOf(0).atmosphere;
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
  mutable DepthLayer faded_depth_;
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
  std::vector<std::unique_ptr<LandScene>> scenes_;
  /// That the shared shaders are set for.
  mutable const LandScene* entered_ = nullptr;
  /// That the weather and the physics are in.
  const LandScene* followed_ = nullptr;
  /// Of the first land. The clouds keep their places as lands come and go.
  uint32_t cloud_seed_ = 0;
  /// Whether cubes_ and knots_ have the gates of the lands.
  bool gated_ = false;
  Wake wake_;
  std::vector<Blighted> blighted_;
  float splashed_ = 0.0f;
  uint32_t splashes_ = 0;
  GrassDetail grass_detail_ = GrassDetail::kHigh;
  std::optional<double> wall_clock_;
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
  world::World world_;
  automatons::Automatons clockwork_;
  std::map<std::string, monsters::Body> monster_bodies_;
  rig::Rig rig_;
  campus::TowerLook tower_look_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_RENDERER_H_
