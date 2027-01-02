#ifndef NANOMMO_CLIENT_RENDER_RENDERER_H_
#define NANOMMO_CLIENT_RENDER_RENDERER_H_

#include <array>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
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
#include "client/figures/drop_models.h"
#include "client/figures/force_fields.h"
#include "client/figures/fx.h"
#include "client/figures/held_poses.h"
#include "client/figures/lazy_characters.h"
#include "client/figures/limbs.h"
#include "client/figures/lying_drops.h"
#include "client/figures/mounts.h"
#include "client/figures/pets.h"
#include "client/figures/quest_scrolls.h"
#include "client/figures/reactions.h"
#include "client/figures/spider_bodies.h"
#include "client/figures/spiders.h"
#include "client/figures/telegraphs.h"
#include "client/figures/transits.h"
#include "client/render/body_batch.h"
#include "client/render/camera.h"
#include "client/render/cube.h"
#include "client/render/cube_batch.h"
#include "client/render/depth_layer.h"
#include "client/render/glow.h"
#include "client/render/graphics.h"
#include "client/render/instances.h"
#include "client/render/land_scene.h"
#include "client/render/land_set.h"
#include "client/render/leaf_gaps.h"
#include "client/render/mesh_pass.h"
#include "client/render/program.h"
#include "client/render/reflections.h"
#include "client/render/render_frame.h"
#include "client/render/renderer_programs.h"
#include "client/render/shadows.h"
#include "client/render/style.h"
#include "client/render/tally.h"
#include "client/render/wires.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/blight.h"
#include "client/scenery/breeze.h"
#include "client/scenery/castle/castle.h"
#include "client/scenery/daylight.h"
#include "client/scenery/falls.h"
#include "client/scenery/firework_shows.h"
#include "client/scenery/fireworks.h"
#include "client/scenery/flames.h"
#include "client/scenery/knots.h"
#include "client/scenery/parted_towers.h"
#include "client/scenery/skies.h"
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
/// The lands split the plane, see Divide(). LandSet::At() is the land of a
/// place. The world shaders have the ground map of one land at a time. Enter()
/// sets it before the draws of a land, and before those of the figures and
/// props that stand in it.
///
/// The sky, the light, the fog and the weather are the same for the whole
/// frame. Close to a seam they are between those of both lands, see Skies.
class Renderer {
 public:
  explicit Renderer(const Content& content = Content());
  ~Renderer();

  Renderer(const Renderer&) = delete;
  Renderer& operator=(const Renderer&) = delete;

  void Draw() const;
  /// A DryRun of the sky and of the shaders that the lands share, at the first
  /// call. For the time before the first land is built.
  void DrawAhead();

  void DrawPreview(const Figure& figure, const Camera3D& camera) const;
  /// With the effects of their skills. Call fx.Update() before it.
  void DrawPreview(const std::vector<Figure>& figures, Fx& fx,
                   const Terrain& ground, const Camera3D& camera) const;

  /// Light and air of DrawPreview(), which are those of the first land.
  Atmosphere PreviewAir() const;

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
    skies_.Set(sky, showing);
  }

  /// Modifies the atmosphere after time of day and weather. For films.
  void set_adjust(std::function<void(Atmosphere&)> adjust) {
    skies_.set_adjust(std::move(adjust));
  }

  /// Atmosphere of the last frame.
  const Atmosphere& atmosphere() const { return atmosphere_; }

  Weather& weather() { return *weather_; }
  Fireworks& fireworks() { return *fireworks_; }
  /// Interpolated between weather changes and between lands. Also drives the
  /// sounds.
  const protocol::Sky& shown_sky() const { return skies_.falling(); }
  /// Shares of the lands in the air. For the sounds.
  const std::vector<LandShare>& shares() const { return skies_.shares().all(); }

  /// Of all lands.
  std::vector<Vector3> campfires() const { return lands_.campfires(); }
  std::vector<Plunge> plunges() const { return lands_.plunges(); }
  /// Loops of the clockwork figures and the fountains.
  std::vector<Playing> playing() const { return lands_.PlayingAt(clock_); }
  /// Seconds since the Unix epoch, which keep the clockwork figures and the
  /// fireworks of all clients in step. Without it the figures start with the
  /// land, and there are no shows.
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
  /// Boxes of what the camera doesn't move in front of, within `reach` meters.
  std::vector<BoundingBox> FurnitureNear(Vector3 at, float reach) const;
  /// Index of the player's house for FollowCamera, or -1.
  int inside() const;

  void set_grass(GrassDetail detail) { grass_detail_ = detail; }
  void set_leaves(LeafDetail detail) { leaf_detail_ = detail; }
  /// Drawing::sight.
  void set_sight(float sight) { sight_ = sight; }

  void set_motion(const ScreenMotion& motion) { motion_ = motion; }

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
                                   bool aloft = false);
  /// Draws one more land. Its tile doesn't overlap the others.
  void Add(std::unique_ptr<LandScene> scene);
  /// Frees a land. The others stay as they are, up to their borders.
  void Remove(int land);
  /// Whether a land is among them, by its index into Lands().
  bool Draws(int land) const { return lands_.Has(land); }
  const LandSet& lands() const { return lands_; }

  /// Builds the hairstyles and the creatures of a land that nobody has seen
  /// yet, which would each stall a frame by up to 0.1 s at their first sight.
  void BuildLooks(int land) const;

  /// Removes the figures, the knots and the traces of the weather, as
  /// set_terrain() does, and keeps the land.
  void Empty();

  void set_cubes(std::vector<Cube> cubes) { cubes_ = std::move(cubes); }
  /// Stands a room in the land of the camera's target, until set_terrain() or
  /// RemoveHall(). `floor` is its height in m.
  void AddHall(CastleModel hall, const castle::Look& look, float floor,
               std::vector<Bulk> bulks = {});
  void RemoveHall();
  bool has_hall() const;
  /// Moves the doors and the devices of a dungeon, see LandScene.
  void set_dungeon(const protocol::Dungeon& dungeon);
  /// Of its devices, since the last Animate().
  std::span<const Mechanisms::Heard> devices_heard() const;
  /// Sets the cubes and the knots of the lands' gates, until set_terrain().
  void set_gates();
  /// Empty without set_gates().
  const std::vector<Knot>& knots() const { return knots_->all(); }
  /// Puts the knots of a land's gates to sleep that these flags don't open.
  void OpenGates(int land, const std::set<std::string>& flags);
  /// Pulls the client's figure into the closest knot, and lets it form again on
  /// false.
  void set_swallowed(bool swallowed);

  /// The harvested ResourceNodes of all lands. The others grow back, `at_once`
  /// or by and by.
  void set_harvested(const std::set<uint32_t>& gone, bool at_once);
  /// In all lands that are drawn, see Undergrowth.
  std::optional<Harvestable> PickNode(Ray ray, Vector3 from, float far) const;
  std::optional<Harvestable> NearestNode(Vector3 from, float reach) const;
  std::optional<Harvestable> NodeOf(uint32_t id) const;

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
  const Mounts& mounts() const { return mounts_; }
  const Pets& pets() const { return pets_; }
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

  /// Towers that started to fall in the last Animate().
  const std::vector<Topple>& toppled() const { return limbs_.toppled(); }

  void Animate(float seconds);

  void Struck(uint32_t monster, uint32_t player) {
    reactions_.Hit(monster, player);
    held_poses_.Hit(monster, player);
  }

  /// See Fx::Miss().
  void Missed(uint32_t player, uint32_t target, bool monster) {
    fx_->Miss(player, target, monster);
  }

  /// See Reactions::Hurt().
  void Hurt(uint32_t player, uint32_t amount) {
    reactions_.Hurt(player, amount);
    held_poses_.Hurt(player);
  }

  /// Draws the arts of a new level around the player.
  void LeveledUp(uint32_t player);
  /// Draws those of a finished quest around the nearest NPC of the kind.
  void QuestDone(uint32_t kind, Vector3 here);

  /// See Fx::set_battle().
  void set_battle(bool battle) { fx_->set_battle(battle); }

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
  void set_arrivals(bool on) { transits_.set_arrivals(on); }

  /// Corrupted ground of the land.
  void set_blighted(std::vector<Blighted> patches) {
    blighted_ = std::move(patches);
  }

  void set_hairline(Vector3 color) { hairline_ = color; }

  void set_heat(unsigned int framebuffer) { heat_ = framebuffer; }

 private:
  void Dress();
  void UsePrograms();
  /// Tells the light map, the sky, the weather and the physics what the lands
  /// have, after one came or went.
  void ShareOut();
  /// The land of the camera's target.
  LandScene* Here() const {
    return lands_.At(camera_.target.x, camera_.target.z);
  }
  /// Whether the camera's land is a buried castle.
  bool Underground() const;
  void HangGates(const LandScene& scene);

  /// Shaders with the lighting of world.frag that the lands share.
  std::vector<const Program*> SharedPrograms() const;
  /// With those that a land has alone.
  std::vector<const Program*> WorldPrograms() const;
  /// Adds the light of a lightning flash to the atmosphere. The bolt casts no
  /// shadows, since a moved light would redraw all shades for a moment.
  void Strike();
  /// Launches the shells that are due over the lands that are drawn.
  void LaunchShows();
  /// Disables shadows, cloud shadows and point lights, for previews.
  void LightAlone(std::span<const Program* const> programs) const;
  void BeginPreview(const Camera3D& camera, bool lit = true) const;
  /// Outside of a frame's passes, for a preview.
  void DrawFigure(const Figure& figure) const;
  void AddFigure(const Figure& figure, Instances& into,
                 Instances* cells = nullptr) const;
  void AddTower(const Figure& tower, Instances& into) const;
  void AddLooseStones(const Figure& tower, Instances& into) const;
  /// Fills bodies_drawn_ and cubes_drawn_ for the passes of a frame.
  void Gather() const;
  void GatherFigure(const Figure& figure) const;
  Characters::ItemFaces FacesOf(uint32_t item) const;
  /// The steps of Animate().
  void AnimateFigures(float seconds);
  void StrikeForceFields(const Contact& contact);
  /// Shares of the lands at the camera's target.
  std::vector<LandShare> SharesHere() const;
  void UpdateWeather(float seconds);
  /// What the wind and the time of day move.
  void AnimateScenery(float seconds);
  /// The figures that open doors or stand in their way.
  std::vector<Passer> Passers() const;
  void UpdateAtmosphere(float seconds);
  /// Moves swimmers up and down with the waves.
  void Float(std::vector<Figure>& figures) const;
  Transits::Frame Transit();
  /// The body that a figure is drawn with, or null without one.
  const Characters* LooksFor(const Figure& figure) const;
  /// Size of the drawn body, for the spots of a skill.
  Stature StatureOf(const Figure& figure) const;
  void FitSpots();
  const rig::Rig& RigOf(const monsters::Body& body) const;
  /// Of the content, or else of the land, which may be null.
  Color TowerRock(const LandScene* land) const;
  Color TowerRock(const Figure& tower) const;
  /// Teaches limbs_ what comes off it.
  std::unique_ptr<Characters> MonsterLooks(uint32_t id);
  /// Null for a rig without the legs it needs.
  std::unique_ptr<Characters> LooksOf(const monsters::Body& body, float height,
                                      float walk, float run,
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
  std::vector<const Program*> FramePrograms() const;
  /// Of sway.glsl.
  Vector2 Swing() const;
  /// Sets the uniforms that stay the same for the whole frame.
  void ShadeFrame(const RenderFrame& frame) const;
  /// Those in another light than the frame, such as the torches of a room.
  void LightFigures(const Atmosphere& atmosphere) const;
  static void LightAs(const Program& program, const Atmosphere& atmosphere);
  void CastLights(const RenderFrame& frame) const;
  void ShadeByClouds(const RenderFrame& frame,
                     std::span<const Program* const> programs) const;

  /// Sets what the air over a land has from the land, which is the snow on its
  /// leaves and the light of its sea.
  void TakeAir(const LandScene& land, Atmosphere& air) const;
  /// The frame with the air over a land. That of the camera's target has it as
  /// it is.
  RenderFrame Over(const LandScene& land, const RenderFrame& frame) const;
  /// Sets the uniforms of world.frag that differ between lands.
  static void ShadeLand(const Uniforms& shader, const LandScene& land,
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
  /// In `light`, which is that of the figures, over a land seen in `seen`.
  void DrawPartedTowers(const LandScene* land, const Atmosphere& seen,
                        const Atmosphere& light) const;
  void DrawDrops(const RenderFrame& frame) const;
  void DrawScrolls(const RenderFrame& frame) const;

  /// Water, weather and effects, after everything opaque.
  void DrawTransparent(const RenderFrame& frame) const;
  /// Shadows below the figures, impacts, the ring of a duel, and fog.
  void DrawGroundMarks(const RenderFrame& frame) const;
  /// Shafts of light too if the camera is below the surface.
  void DrawSea(const RenderFrame& frame) const;
  /// Draws what of the swimmers is under the sea of a land, over it.
  void DrawSubmerged(const LandScene& land, const RenderFrame& frame) const;
  void DrawWeather(const RenderFrame& frame) const;
  void DrawEffects(const RenderFrame& frame) const;
  /// Fires, windows, knots, skills and lamps.
  std::vector<PointLight> Lights(const Atmosphere& atmosphere) const;

  Atmosphere atmosphere_ = LookOf(0).atmosphere;
  Skies skies_;
  std::function<void(std::string_view part)> progress_;
  Camera3D camera_ = GameCamera();
  bool follows_ = false;
  std::vector<Cube> cubes_;
  std::unique_ptr<Knots> knots_;
  std::unique_ptr<ForceFields> force_fields_;
  TowerMagic tower_magic_;
  std::vector<LyingDrop> drops_;
  std::vector<PointLight> lamps_;
  std::vector<Figure> figures_;
  Transits transits_;
  std::vector<std::pair<Telegraph, float>> impacts_;
  uint32_t target_ = 0;
  uint32_t target_player_ = 0;
  std::optional<Vector3> destination_;
  std::optional<Vector3> flag_;
  std::map<uint32_t, Telegraph> telegraphs_;
  float clear_ = 1.0f;
  unsigned int heat_ = 0;
  float clock_ = 0.0f;
  Breeze breeze_;
  ScreenMotion motion_;
  float jolt_ = 0.0f;
  float jolted_at_ = -10.0f;
  mutable Work work_;
  Parts parts_;
  Wires wires_;
  /// Filled by Gather(), which is const as Draw() is.
  mutable BodyBatch bodies_drawn_;
  mutable CubeBatch cubes_drawn_;
  mutable PartedTowers parted_towers_;
  mutable Instances alone_;

  RendererPrograms programs_;
  Vector3 hairline_{0.85f, 1.0f, 0.9f};
  mutable DepthLayer faded_depth_;
  bool drawn_ahead_ = false;
  bool shadows_ = true;
  bool soft_light_ = true;
  bool reflections_on_ = true;
  float sight_ = std::numeric_limits<float>::infinity();
  /// Outlives the lands, which leave their shaders to it.
  ProgramPool land_programs_;
  LandSet lands_;
  /// That the shared shaders are set for.
  mutable const LandScene* entered_ = nullptr;
  /// Whether cubes_ and knots_ have the gates of the lands.
  bool gated_ = false;
  Wake wake_;
  std::vector<Blighted> blighted_;
  GrassDetail grass_detail_ = GrassDetail::kHigh;
  LeafDetail leaf_detail_ = LeafDetail::kHigh;
  std::optional<double> wall_clock_;
  std::unique_ptr<Characters> characters_;
  LazyCharacters monsters_;
  /// Of NPCs with an animal's body, by kind.
  LazyCharacters npc_looks_;
  Pets pets_;
  Mounts mounts_;
  std::unique_ptr<Cloaks> cloaks_;
  std::unique_ptr<DropModels> drop_models_;
  std::unique_ptr<QuestScrolls> scrolls_;
  std::vector<Contact> contacts_;
  std::unique_ptr<Fx> fx_;
  std::unique_ptr<Fireworks> fireworks_;
  FireworkShows shows_;
  /// Seconds since the Unix epoch up to which the shows have launched.
  double launched_until_ = 0.0;
  std::unique_ptr<Fires> fires_;
  Reactions reactions_;
  HeldPoses held_poses_;
  Limbs limbs_;
  Spiders spiders_;
  SpiderBodies spider_bodies_;
  std::unique_ptr<Sky> sky_dome_;
  std::unique_ptr<Weather> weather_;
  /// Render targets are updated by Draw(), which is const.
  std::unique_ptr<ShadowMap> shadow_map_;
  LeafGaps leaf_gaps_;
  std::unique_ptr<Reflections> reflections_;
  std::unique_ptr<GlowMap> glow_map_;
  Content content_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_RENDERER_H_
