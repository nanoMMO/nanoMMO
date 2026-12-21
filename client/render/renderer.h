#ifndef NANOMMO_CLIENT_RENDER_RENDERER_H_
#define NANOMMO_CLIENT_RENDER_RENDERER_H_

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/characters.h"
#include "client/figures/cloaks.h"
#include "client/figures/fx.h"
#include "client/figures/reactions.h"
#include "client/figures/spiders.h"
#include "client/figures/telegraphs.h"
#include "client/render/camera.h"
#include "client/render/cube.h"
#include "client/render/shadows.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/campfires.h"
#include "client/scenery/chunks.h"
#include "client/scenery/daylight.h"
#include "client/scenery/falls.h"
#include "client/scenery/fish.h"
#include "client/scenery/sea.h"
#include "client/scenery/sky.h"
#include "client/scenery/trees.h"
#include "client/scenery/wake.h"
#include "client/scenery/weather.h"
#include "common/content/content.h"
#include "common/terrain/terrain.h"

namespace nanommo {

class Movers;

class Renderer {
 public:
  explicit Renderer(const Content& content = Content());
  ~Renderer();

  Renderer(const Renderer&) = delete;
  Renderer& operator=(const Renderer&) = delete;

  void Draw() const;

  /// Draws one figure on a plain background, for previews in the UI.
  void DrawPreview(const Figure& figure, const Camera3D& camera) const;

  void DrawPreview(uint32_t item, const Camera3D& camera) const;

  void Clear() const;

  /// The land as it looks from straight above at noon, north up, `pixels`
  /// square, its ground, trees and gates, in the land's own light and without
  /// its fog or clouds, which the map is drawn from. An empty image before
  /// set_terrain.
  Image Overhead(int pixels) const;

  /// The sky's colour at the horizon, which the fog fades into.
  void set_background(const std::array<float, 3>& background) {
    atmosphere_.sky = background;
  }

  /// The time of day and the weather, as the server sent them, and which of
  /// them the player wants to see. Until the first, the land has its own
  /// look all the time.
  void set_sky(const protocol::Sky& sky, const Showing& showing) {
    sky_ = sky;
    showing_ = showing;
  }

  /// Changes the atmosphere each frame, after the time of day and the
  /// weather: a film's own fog, sun or light.
  void set_adjust(std::function<void(Atmosphere&)> adjust) {
    adjust_ = std::move(adjust);
  }

  /// The atmosphere as the last frame drew it.
  const Atmosphere& atmosphere() const { return atmosphere_; }

  /// What falls from the sky, and the lightning, whose bolts the thunder
  /// follows.
  Weather& weather() { return *weather_; }
  /// The weather as it's shown, eased from one to the next, which is heard as
  /// it falls.
  const protocol::Sky& shown_sky() const { return blend_.falling(); }

  const std::vector<Vector3>& campfires() const { return campfires_; }
  /// Where the land's falls land in their pools, which are heard there.
  const std::vector<Plunge>& plunges() const;

  const Camera3D& camera() const { return camera_; }
  void set_camera(const Camera3D& camera) { camera_ = camera; }

  /// The sun's shadows, cast by the hills, the trees, the stones and the
  /// figures near the camera, on or off. They start on. Off, a figure has a
  /// dark patch under it in place of its shadow.
  void set_shadows(bool on) { shadows_ = on; }
  /// The haze in hollows and the light of fires and glows on what's near
  /// them, which cost more than the rest of the light, on or off.
  void set_soft_light(bool on) { soft_light_ = on; }

  /// Builds the terrain's meshes in the colours of the land's look, by its
  /// place in the lands, in place of any we had, and takes on its atmosphere.
  void set_terrain(const Terrain& terrain, int land);

  void set_cubes(std::vector<Cube> cubes) { cubes_ = std::move(cubes); }

  const std::vector<Cube>& ground() const { return ground_; }
  void set_ground(std::vector<Cube> ground) { ground_ = std::move(ground); }

  /// Builds the figures, the fx and the monsters' bodies again from content
  /// read again, with the world file's biomes and the towers' look, for a
  /// change to show without a restart.
  void Reload(const Content& content);

  void Reshade(const Content& content);

  /// What the last Draw asked the GPU for: the terrain, the trees and the
  /// sea, and apart from those, what it drew into the sun's shadow map.
  struct Work {
    int draws = 0;
    int triangles = 0;
    int shadow_draws = 0;
  };
  const Work& work() const { return work_; }

  const std::vector<Figure>& figures() const { return figures_; }
  void set_figures(std::vector<Figure> figures);

  /// Where the figure is in its walk or run, as its model's clips have it:
  /// none, if it's doing neither.
  std::optional<Gait> GaitOf(const Figure& figure) const;

  /// Moves the skill fx, waves, clouds and weather on by the seconds, with the
  /// figures as they are now. Monsters take their blows, a fresh hit holds both
  /// sides still a moment, the sky light follows the time and weather, and
  /// each pet follows who wears it.
  void Animate(float seconds);

  /// The player hit the monster, both by their ids.
  void Struck(uint32_t monster, uint32_t player) {
    reactions_.Hit(monster, player);
  }

  /// A heavy blow jolts the frame, as hard as `strength`, from 0 to 1, which
  /// fades out over kJoltTime seconds, and jolt() says how hard it is now. A
  /// boss's special that lands near the camera jolts it too.
  static constexpr float kJoltTime = 0.45f;
  void Jolt(float strength);
  float jolt() const;

  /// The monster the player picked, by its id, or in a duel, the player, by
  /// theirs, which gets a ring at its feet, or 0 for none.
  void set_target(uint32_t target, uint32_t player = 0) {
    target_ = target;
    target_player_ = player;
  }

  /// Where the player's walking to by themselves, which gets a ring of its
  /// own, if they are.
  void set_destination(std::optional<Vector3> destination) {
    destination_ = destination;
  }

  /// Where a duel's flag is, while there's one: a pole, with a ring at its
  /// foot, and a ring as far out as the duellists can go.
  void set_flag(std::optional<Vector3> flag) { flag_ = flag; }

  /// The monsters' skills on their way. A monster winding one up glows more
  /// and more in its colour, and as it lands a wave of its colour sweeps out
  /// over its shape and a burst of flakes goes up.
  void set_telegraphs(std::map<uint32_t, Telegraph> telegraphs);

  /// How far the fog has lifted, as Loading::clear says: from 0, where it
  /// hides all but what's nearest, to 1, the atmosphere's own.
  void set_clear(float clear) { clear_ = clear; }

  /// The framebuffer the sea draws the heat over lava into, as
  /// PostProcess::heat gives it, or 0 for none.
  void set_heat(unsigned int framebuffer) { heat_ = framebuffer; }

 private:
  /// A pet out with the player or NPC who wears it: its item, by its id, and
  /// its figure.
  struct Pet {
    uint32_t item = 0;
    Figure figure;
  };

  // Gives the figures the items' and skills' looks and builds each monster
  // kind's body and each pet's.
  void Dress(const Content& content);
  void UseShaders();
  void UnloadTerrain();
  void BeginPreview(const Camera3D& camera) const;
  void DrawCounted(const Mesh& mesh, const Material& material,
                   const Matrix& transform) const;
  /// A cube that drifts, as it is now on the clock.
  void DrawDrifting(const Model& model, const Cube& cube) const;
  void DrawCube(const Cube& cube) const;
  /// Draws the figure, crumbling while it dissolves.
  void DrawFigure(const Figure& figure) const;
  void DrawPosed(const Figure& figure) const;
  void DrawPets() const;
  void Ride(Figure& rider);
  void Scatter(const Figure& figure);
  std::unique_ptr<Characters> LooksOf(const Content& content,
                                      const std::string& body,
                                      float height) const;
  /// How strong the sun's shadows are, from none, while they're off or the
  /// sun's down, to full, once the sun's high enough.
  float ShadowStrength(const Atmosphere& atmosphere) const;
  /// Draws what casts a shadow near the camera into the shadow map.
  void DrawShadowMap(const Atmosphere& atmosphere) const;

  Atmosphere atmosphere_ = LookOf(0).atmosphere;
  int land_ = 0;
  std::optional<protocol::Sky> sky_;
  SkyBlend blend_;
  Showing showing_;
  std::function<void(Atmosphere&)> adjust_;
  Camera3D camera_ = GameCamera();
  std::vector<Cube> cubes_;
  std::vector<Cube> ground_;
  std::vector<Vector3> campfires_;
  /// Where the town's Christmas trees glow from.
  std::vector<Vector3> tree_lights_;
  std::vector<Cube> stones_;
  protocol::Sky shown_;
  std::vector<Figure> figures_;
  std::vector<Figure> leaving_;
  /// The monsters' skills that have landed, with the clock as they did.
  std::vector<std::pair<Telegraph, float>> impacts_;
  uint32_t target_ = 0;
  uint32_t target_player_ = 0;
  std::optional<Vector3> destination_;
  std::optional<Vector3> flag_;
  std::map<uint32_t, Telegraph> telegraphs_;
  float clear_ = 1.0f;
  unsigned int heat_ = 0;
  /// The seconds Animate has moved the world on by, which the sea's waves and
  /// the clouds go by.
  float clock_ = 0.0f;
  /// The last jolt, how hard it was and the clock as it came.
  float jolt_ = 0.0f;
  float jolted_at_ = -10.0f;
  // Draw is const, as drawing doesn't change what we draw, but it counts.
  mutable Work work_;

  Shader cube_shader_;
  /// Where the cube shader takes how much of a cube is cut stone.
  int stone_at_ = -1;
  Shader character_shader_;
  bool shadows_ = true;
  bool soft_light_ = true;
  Model cube_;
  Model disc_;
  Model spire_;
  /// The spider's parts, a unit sphere and a unit cylinder from y = 0 to 1.
  Model ball_;
  Model rock_;
  Model crystal_;
  Model limb_;
  std::vector<Chunk> chunks_;
  std::unique_ptr<Sea> sea_;
  /// The rings on the water behind whoever wades in it, and where the falls
  /// land.
  Wake wake_;
  std::unique_ptr<Falls> falls_;
  /// When the falls last splashed rings onto their pools, and how many times.
  float splashed_ = 0.0f;
  uint32_t splashes_ = 0;
  /// The light a fall of lava or ooze gives off where it lands, or none.
  std::optional<std::array<float, 3>> fall_light_;
  std::unique_ptr<Fish> fish_;
  /// The town's windmills' sails and its flags.
  std::unique_ptr<Movers> movers_;
  /// The land, for the shadows to lie on.
  std::optional<Terrain> terrain_;
  std::unique_ptr<Characters> characters_;
  /// Each kind of monster, by id, as its model at its height.
  std::map<uint32_t, std::unique_ptr<Characters>> monsters_;
  /// Each pet, by its item's id, as its model at its height.
  std::map<uint32_t, std::unique_ptr<Characters>> pet_looks_;
  /// The pets out, by Who their owners are.
  std::map<uint64_t, Pet> pets_;
  std::unique_ptr<Cloaks> cloaks_;
  std::map<uint32_t, std::unique_ptr<Characters>> mount_looks_;
  std::vector<std::pair<uint32_t, Figure>> mounts_;
  std::unique_ptr<Fx> fx_;
  Reactions reactions_;
  Spiders spiders_;
  std::unique_ptr<Sky> sky_dome_;
  std::unique_ptr<Weather> weather_;
  /// Drawn into during Draw, which is const, as Work is.
  std::unique_ptr<ShadowMap> shadow_map_;
  /// What each land has standing on it, such as its campfires and its wall.
  world::World world_;
  campus::TowerLook tower_look_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_RENDERER_H_
