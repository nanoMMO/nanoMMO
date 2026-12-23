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
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/characters.h"
#include "client/figures/cloaks.h"
#include "client/figures/fx.h"
#include "client/figures/limbs.h"
#include "client/figures/reactions.h"
#include "client/figures/spiders.h"
#include "client/figures/telegraphs.h"
#include "client/render/camera.h"
#include "client/render/cube.h"
#include "client/render/glow.h"
#include "client/render/graphics.h"
#include "client/render/parting.h"
#include "client/render/reflections.h"
#include "client/render/shadows.h"
#include "client/render/style.h"
#include "client/render/tally.h"
#include "client/render/wires.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/campfires.h"
#include "client/scenery/castle/castle.h"
#include "client/scenery/chunks.h"
#include "client/scenery/daylight.h"
#include "client/scenery/falls.h"
#include "client/scenery/fish.h"
#include "client/scenery/flocks.h"
#include "client/scenery/grass.h"
#include "client/scenery/ground_map.h"
#include "client/scenery/lilies.h"
#include "client/scenery/roads.h"
#include "client/scenery/sea.h"
#include "client/scenery/sky.h"
#include "client/scenery/trees.h"
#include "client/scenery/undergrowth.h"
#include "client/scenery/wake.h"
#include "client/scenery/weather.h"
#include "common/content/content.h"
#include "common/terrain/terrain.h"

namespace nanommo {

class Movers;

/// A model of the caller's, in the world's light, which casts a shadow.
struct Prop {
  /// Its material has world_shader(), and it outlives its last Draw.
  const Model* model = nullptr;
  Vector3 at{0.0f, 0.0f, 0.0f};
  /// In radians, about the up axis.
  float yaw = 0.0f;
  Color color = WHITE;
  /// The light it gives off, or 0 for none.
  float glow = 0.0f;
  /// In meters, which the shadows look for it within.
  float reach = 4.0f;
};

class Renderer {
 public:
  explicit Renderer(const Content& content = Content());
  ~Renderer();

  Renderer(const Renderer&) = delete;
  Renderer& operator=(const Renderer&) = delete;

  void Draw() const;

  void DrawPreview(const Figure& figure, const Camera3D& camera) const;

  /// An item's own colors, with all its sides lit alike.
  void DrawUnlit(uint32_t item, const Camera3D& camera) const;
  /// What a figure wears, with what its head would hide left out if it's given.
  void DrawUnlit(const Figure& figure, const Camera3D& camera,
                 bool on_head) const;

  void Clear() const;

  void set_background(const std::array<float, 3>& background) {
    atmosphere_.sky = background;
  }

  /// Until the first call, the land has its own look.
  void set_sky(const protocol::Sky& sky, const Showing& showing) {
    sky_ = sky;
    showing_ = showing;
  }

  /// For a film's own fog, sun or light, after the time of day and the weather.
  void set_adjust(std::function<void(Atmosphere&)> adjust) {
    adjust_ = std::move(adjust);
  }

  /// As set_adjust, but after the biome has painted its glow and its grade.
  void set_finish(std::function<void(Atmosphere&)> finish) {
    finish_ = std::move(finish);
  }

  /// As the last frame drew it.
  const Atmosphere& atmosphere() const { return atmosphere_; }

  Weather& weather() { return *weather_; }
  /// Eased from one weather to the next, and heard as it falls.
  const protocol::Sky& shown_sky() const { return blend_.falling(); }

  const std::vector<Vector3>& campfires() const { return campfires_; }
  /// In place of the land's own, until the next set_terrain. The shine is a
  /// share of the light they give.
  void set_campfires(std::vector<Vector3> campfires, float shine = 1.0f);
  const std::vector<Plunge>& plunges() const;

  const Camera3D& camera() const { return camera_; }
  /// One that follows the player at its target has the trees give way to it.
  void set_camera(const Camera3D& camera, bool follows = false) {
    camera_ = camera;
    follows_ = follows;
  }

  /// Off, a figure has a dark patch in place of its shadow.
  void set_shadows(bool on) { shadows_ = on; }
  /// The haze in hollows and the light of fires, which cost more than the rest.
  void set_soft_light(bool on) { soft_light_ = on; }
  /// Off, the water has the sky's colors in place of what stands round it.
  void set_reflections(bool on) { reflections_on_ = on; }
  /// Of the land's town, for a camera to stay out of.
  const std::vector<Bulk>& bulks() const { return bulks_; }

  void set_grass(GrassDetail detail) { grass_detail_ = detail; }
  /// The world's look, by its place in Styles().
  void set_style(int style) { style_ = style; }

  /// What Draw leaves out, to see what each part of the picture is and costs.
  struct Parts {
    bool sky = true;
    /// The ground with its trees and buildings.
    bool land = true;
    /// With what grows and lies between it.
    bool grass = true;
    /// The sea, its falls, fish and lilies, and what it mirrors.
    bool water = true;
    /// What stands on the land without being part of it, loot included.
    bool props = true;
    /// Players, monsters, pets and mounts.
    bool figures = true;
    bool cloaks = true;
    /// Skills, fires and marks on the ground.
    bool effects = true;
    bool weather = true;
    /// Off, the land still ends where the fog would have hidden it.
    bool fog = true;

    bool operator==(const Parts&) const = default;
  };
  void set_parts(const Parts& parts) { parts_ = parts; }

  /// The view for nerds.
  Wires& wires() { return wires_; }

  /// The land is a place in Lands().
  void set_terrain(const Terrain& terrain, int land);
  /// In other colors than the land's own.
  void set_terrain(const Terrain& terrain, int land, const Look& look);

  void set_cubes(std::vector<Cube> cubes) { cubes_ = std::move(cubes); }

  const std::vector<Cube>& ground() const { return ground_; }
  void set_ground(std::vector<Cube> ground) { ground_ = std::move(ground); }

  /// The share of its usual glow that the land's lava gives off, until the next
  /// set_terrain.
  void set_lava_glow(float share) {
    if (sea_) {
      sea_->set_glow(share);
    }
  }

  Shader world_shader() const { return cube_shader_; }
  void set_props(std::vector<Prop> props) { props_ = std::move(props); }
  /// On top of the land's own point lights.
  void set_lamps(std::vector<PointLight> lamps) { lamps_ = std::move(lamps); }

  /// For content read again, which shows a change without a restart.
  void Reload(const Content& content);

  void Reshade(const Content& content);

  /// What the last Draw asked the GPU for.
  struct Work {
    int draws = 0;
    int triangles = 0;
    int shadow_draws = 0;
    int reflected_draws = 0;
    /// All of each pass as OpenGL was called for it, or zero where DrawnSoFar
    /// doesn't count.
    Tally shadows;
    Tally mirror;
    Tally world;
  };
  const Work& work() const { return work_; }

  const std::vector<Figure>& figures() const { return figures_; }
  void set_figures(std::vector<Figure> figures);

  /// std::nullopt while the figure neither walks nor runs.
  std::optional<Gait> GaitOf(const Figure& figure) const;

  void Animate(float seconds);

  void Struck(uint32_t monster, uint32_t player) {
    reactions_.Hit(monster, player);
  }

  /// A heavy blow, from 0 to 1, that fades over kJoltTime seconds.
  static constexpr float kJoltTime = 0.45f;
  void Jolt(float strength);
  float jolt() const;

  /// A monster's id, or in a duel, a player's.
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

  /// Who comes in or comes back to life forms out of flakes, as those who leave
  /// go to them.
  void set_arrivals(bool on) { arrivals_ = on; }

  void set_heat(unsigned int framebuffer) { heat_ = framebuffer; }

 private:
  struct Pet {
    uint32_t item = 0;
    Figure figure;
  };

  void Dress(const Content& content);
  void UseShaders();
  void UnloadTerrain();
  /// Those that light the land and what stands on it.
  std::vector<Shader> WorldShaders() const;
  /// Lights the land by a bolt, while it lasts.
  void Strike();
  /// Without the shadows, the clouds and the fires that Draw gave the shaders.
  void LightAlone() const;
  void BeginPreview(const Camera3D& camera, bool lit = true) const;
  /// What a chunk is made of.
  void DrawStill(const Model& model) const;
  /// Finds the trees and buildings near the camera or before the player.
  void Part(const Camera3D& camera) const;
  /// Without those that give way, which DrawParting draws.
  void DrawWhole(const Model& model) const;
  void DrawParting(std::span<const Model* const> models) const;
  void DrawCounted(const Mesh& mesh, const Material& material,
                   const Matrix& transform) const;
  void DrawDrifting(const Model& model, const Cube& cube) const;
  void DrawCube(const Cube& cube) const;
  void DrawProp(const Prop& prop) const;
  void DrawFigure(const Figure& figure) const;
  /// Those that shown picks. Returns how many it drew.
  int DrawFigures(const std::function<bool(const Figure&)>& shown) const;
  /// What's drawn next has that share of it gone to embers.
  void Crumble(float dissolve) const;
  /// What's drawn next is that many meters lower, as it is in the light's view.
  void Sink(const Matrix& light, float meters) const;
  void DrawPosed(const Figure& figure) const;
  /// And what's ridden, where shown says.
  void DrawPets(const std::function<bool(Vector3)>& shown) const;
  void Ride(Figure& rider);
  void Scatter(const Figure& figure);
  /// Has those who weren't here a moment ago form.
  void Arrive(std::vector<Figure>& figures);
  std::unique_ptr<Characters> LooksOf(const Content& content,
                                      const std::string& body,
                                      float height) const;
  /// From 0, with the sun down or shadows off, to 1.
  float ShadowStrength(const Atmosphere& atmosphere) const;
  void DrawShadowMap(const Atmosphere& atmosphere) const;
  /// False without water in sight that mirrors it.
  bool DrawReflections(const Camera3D& camera,
                       const Atmosphere& atmosphere) const;
  /// What presses the grass down, for it to hide neither figures nor loot.
  std::vector<Foot> Feet() const;
  void DrawPlants(const Camera3D& camera, const Matrix& view_projection,
                  const Atmosphere& atmosphere, float shadow_strength) const;
  void DrawGrass(const Camera3D& camera, const Matrix& view_projection,
                 const Atmosphere& atmosphere, float shadow_strength) const;
  /// Of fires, windows, crystals, skills and the like.
  std::vector<PointLight> Lights(const Atmosphere& atmosphere) const;

  Atmosphere atmosphere_ = LookOf(0).atmosphere;
  int land_ = 0;
  std::optional<protocol::Sky> sky_;
  SkyBlend blend_;
  Showing showing_;
  std::function<void(Atmosphere&)> adjust_;
  std::function<void(Atmosphere&)> finish_;
  Camera3D camera_ = GameCamera();
  bool follows_ = false;
  std::vector<Cube> cubes_;
  std::vector<Cube> ground_;
  std::vector<Vector3> campfires_;
  float fire_shine_ = 1.0f;
  std::vector<Lantern> lanterns_;
  struct Lamp {
    Vector3 at{};
    Color light{};
  };
  std::vector<Lamp> lighthouses_;
  std::vector<PointLight> town_lights_;
  /// Of the campfires, before they flicker.
  std::vector<PointLight> fires_;
  std::vector<Chimney> chimneys_;
  std::vector<Bulk> bulks_;
  std::vector<PointLight> window_lights_;
  std::vector<Cube> stones_;
  std::vector<Prop> props_;
  std::vector<PointLight> lamps_;
  protocol::Sky shown_;
  std::vector<Figure> figures_;
  std::vector<Figure> leaving_;
  bool arrivals_ = false;
  /// By Who, in seconds since they started to form.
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
  float jolt_ = 0.0f;
  float jolted_at_ = -10.0f;
  mutable Work work_;
  Parts parts_;
  Wires wires_;
  /// From the world to the shadow map, while that is drawn.
  mutable std::optional<Matrix> casting_;

  Shader cube_shader_;
  int stone_at_ = -1;
  int ragged_at_ = -1;
  Shader character_shader_;
  /// Of world.frag with a discard in it, for what gives way.
  Shader parting_shader_;
  mutable std::optional<Parting> gives_;
  mutable std::map<const Model*, std::vector<Chunk::Stand>> parting_;
  bool shadows_ = true;
  bool soft_light_ = true;
  bool reflections_on_ = true;
  Model cube_;
  Model disc_;
  Model spire_;
  /// A unit sphere, and a unit cylinder from y = 0 to 1.
  Model ball_;
  Model rock_;
  Model crystal_;
  Model limb_;
  std::vector<Chunk> chunks_;
  std::unique_ptr<Sea> sea_;
  Wake wake_;
  std::unique_ptr<Falls> falls_;
  float splashed_ = 0.0f;
  uint32_t splashes_ = 0;
  std::optional<std::array<float, 3>> fall_light_;
  std::unique_ptr<Fish> fish_;
  std::unique_ptr<Flocks> flocks_;
  std::unique_ptr<Lilies> lilies_;
  /// None in a land whose biome has no turf.
  std::unique_ptr<Grass> grass_;
  std::unique_ptr<Undergrowth> undergrowth_;
  GrassDetail grass_detail_ = GraphicsSettings().grass;
  int style_ = 0;
  std::unique_ptr<Movers> movers_;
  std::unique_ptr<Castle> castle_;
  float indoors_ = 0.0f;
  /// From how low to how high the storey round you goes.
  Vector2 storey_{};
  float torchlit_ = 0.0f;
  std::optional<Terrain> terrain_;
  std::unique_ptr<Characters> characters_;
  std::map<uint32_t, std::unique_ptr<Characters>> monsters_;
  std::map<uint32_t, std::unique_ptr<Characters>> pet_looks_;
  std::map<uint64_t, Pet> pets_;
  std::unique_ptr<Cloaks> cloaks_;
  std::map<uint32_t, std::unique_ptr<Characters>> mount_looks_;
  std::vector<std::pair<uint32_t, Figure>> mounts_;
  std::map<uint64_t, Limb> saddles_;
  std::unique_ptr<Fx> fx_;
  Reactions reactions_;
  Limbs limbs_;
  Spiders spiders_;
  std::unique_ptr<Sky> sky_dome_;
  std::unique_ptr<Weather> weather_;
  /// Drawn into during Draw, which is const.
  std::unique_ptr<ShadowMap> shadow_map_;
  std::unique_ptr<Reflections> reflections_;
  std::unique_ptr<GlowMap> glow_map_;
  std::unique_ptr<GroundMap> ground_map_;
  world::World world_;
  campus::TowerLook tower_look_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_RENDERER_H_
