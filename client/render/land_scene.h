#ifndef NANOMMO_CLIENT_RENDER_LAND_SCENE_H_
#define NANOMMO_CLIENT_RENDER_LAND_SCENE_H_

#include <array>
#include <cstddef>
#include <functional>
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
#include "client/render/camera.h"
#include "client/render/cube.h"
#include "client/render/depth_layer.h"
#include "client/render/house_cut.h"
#include "client/render/instances.h"
#include "client/render/mesh_pass.h"
#include "client/render/parting.h"
#include "client/render/program.h"
#include "client/render/render_frame.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/automatons.h"
#include "client/scenery/blight.h"
#include "client/scenery/borderland.h"
#include "client/scenery/breeze.h"
#include "client/scenery/campfires.h"
#include "client/scenery/castle/castle.h"
#include "client/scenery/castle/mechanisms.h"
#include "client/scenery/chunks.h"
#include "client/scenery/crossing.h"
#include "client/scenery/doors.h"
#include "client/scenery/falls.h"
#include "client/scenery/far_land.h"
#include "client/scenery/fish.h"
#include "client/scenery/flames.h"
#include "client/scenery/flocks.h"
#include "client/scenery/foliage.h"
#include "client/scenery/grass.h"
#include "client/scenery/ground_map.h"
#include "client/scenery/lamplight.h"
#include "client/scenery/lilies.h"
#include "client/scenery/low_clouds.h"
#include "client/scenery/paving.h"
#include "client/scenery/roads.h"
#include "client/scenery/sea.h"
#include "client/scenery/sky_land.h"
#include "client/scenery/spills.h"
#include "client/scenery/splashes.h"
#include "client/scenery/terminals.h"
#include "client/scenery/territory.h"
#include "client/scenery/undergrowth.h"
#include "client/scenery/wake.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"
#include "common/terrain/terrain.h"

namespace nanommo {

class Movers;

/// Meshes, textures and state of one land at the Terrain::middle(). Renderer
/// has one for each land that it draws, and shares the shaders, maps, sky and
/// weather with them.
///
/// ```
///   LandScene(terrain, land)     builds and uploads
///        |
///   Renderer::Add()              set_territory(), set_first_sight()
///        |
///   Follow(), Animate()...       once per frame
///        |
///   Part(), Draw...(frame)       once per pass, in the order of Renderer
///        |
///   ~LandScene()                 frees all of the GPU memory
/// ```
///
/// The constructor reads the arguments alone. A scene can be built while the
/// renderer draws others.
class LandScene {
 public:
  /// Called after each part of the build, with the name of the part.
  using Progress = std::function<void(std::string_view part)>;

  /// Content of all lands.
  struct Sources {
    const world::World& world;
    const automatons::Automatons& clockwork;
    const rig::Rig& rig;
    const std::map<std::string, monsters::Body>& bodies;
    const ResourceTable& resources;
    /// For the shaders. Has to outlive the scene.
    ProgramPool& programs;
  };

  /// `land` is an index into Lands(). `surface` is SharedShading::surface.
  /// `aloft` adds the FarLand that a land with floating islands has, for a
  /// neighbor of one.
  LandScene(const Terrain& terrain, int land, const Sources& sources,
            Shader surface, bool aloft = false, const Progress& progress = {});
  ~LandScene();

  LandScene(const LandScene&) = delete;
  LandScene& operator=(const LandScene&) = delete;

  int land() const { return land_; }
  /// With the islands where they are now.
  const Terrain& terrain() const { return terrain_; }
  const Look& look() const { return look_; }
  /// Of the ground under a place, for the skills that break it. Between that of
  /// the land and those of the neighbors, see Borderland, or of the cobbles and
  /// flagstones on it.
  Look LookAt(Vector3 at) const;
  const SeaMix& water() const { return water_; }
  /// What the sun of sky_glow and the snow on leaves are in this land.
  const std::array<float, 3>& sea_glow() const { return sea_glow_; }
  const std::array<float, 4>& snowed() const { return snowed_; }

  /// The part of the plane whose sea, clouds and figures are this land's.
  const Territory& territory() const { return territory_; }
  /// `wide` draws the sea up to the horizon, for the view from above.
  void set_territory(const Territory& territory, bool wide);
  bool Has(Vector3 at) const { return territory_.Has(at.x, at.z); }

  /// Visibility tables of the static lights, and how many are before them in
  /// the GlowMap.
  const std::vector<Sight>& sights() const { return sights_; }
  void set_first_sight(int before) { first_sight_ = before; }

  /// Stands a room in the land in place of the castle, or removes it.
  void set_hall(std::unique_ptr<Castle> hall, std::vector<Bulk> bulks);
  bool has_hall() const { return hall_; }
  /// Whether the land is a castle without an outside, which hides the sky, the
  /// ground and the sea.
  bool buried() const { return buried_; }
  /// The state of the stages. The first one shows without motion.
  void set_dungeon(const protocol::Dungeon& dungeon);
  /// What Animate() started in a dungeon, for the sounds.
  std::span<const Mechanisms::Heard> heard() const;
  /// Lights the pane of a terminal. The share goes from 0 to 1.
  void set_lit_pane(int terminal, float share);

  const GroundMap& ground_map() const { return *ground_map_; }
  const Sea& sea() const { return *sea_; }
  /// Null without a castle or a hall.
  const Castle* castle() const { return castle_.get(); }
  /// The castle or hall, and the forts.
  std::vector<const Castle*> Stonework() const;
  const std::vector<Plunge>& plunges() const { return falls_->plunges(); }
  /// Where water leaves the roofs of the castle in the rain, and which way.
  std::vector<Ray> spouts() const;
  const std::vector<Vector3>& campfires() const { return campfires_; }
  const std::vector<Bulk>& bulks() const { return bulks_; }
  /// Boxes of the stalls, lamp posts, signs and the like within `reach` meters.
  std::vector<BoundingBox> FurnitureNear(Vector3 at, float reach) const;
  /// Boulders and logs of the campfires.
  const std::vector<Cube>& stones() const { return stones_; }
  /// Index of the player's house, or -1.
  int inside() const { return cut_.inside(); }
  bool has_islands() const { return sky_land_ != nullptr; }
  /// Adds the loops of the clockwork figures and the fountains.
  void Play(float clock, std::vector<Playing>& playing) const;
  /// See Renderer::LiftAt().
  float LiftAt(Vector3 at) const;
  /// Height and slope of the waves, see nanommo::WaterAt().
  Vector3 WaterAt(float x, float z, float clock) const;

  /// Shaders with the lighting of world.frag that this land has alone.
  std::vector<const Program*> WorldPrograms() const;
  /// Those with a sampler for the shadow map that need it set before a draw.
  std::vector<const Program*> ShadowedPrograms() const;
  /// All that this land has alone, for the wireframe and the style.
  std::vector<const Program*> Programs() const;
  /// Whether something of it dissolves in this frame.
  bool parts() const {
    return !parting_.empty() || !gone_.empty() || movers_part_;
  }

  // The steps of Renderer::Animate().

  /// Fades trunks and opens the house of the player. Without `follows`, the
  /// camera doesn't look at a player.
  void Follow(const Camera3D& camera, bool follows, float seconds);
  /// Light and storey of the castle.
  void FollowIndoors(Vector3 target, float seconds);
  /// Lets swimmers splash.
  void FollowSwimmers(const std::vector<Figure>& figures);
  void Splash(Vector3 at, float size) { thrown_->Throw(at, size); }
  void AnimateWater(float seconds, float clock, const Camera3D& camera,
                    const std::vector<Figure>& figures,
                    std::span<const Ripple> ripples);
  /// What Animate() moves the scenery by.
  struct Motion {
    float seconds = 0.0f;
    /// Of the clockwork figures.
    double wall_clock = 0.0;
    /// In m/s, +x and +z, for what it turns, such as a mill's sails.
    Vector2 wind{};
    /// Of the grass, the plants and the leaves.
    const Breeze& breeze;
    float day = 0.0f;
    Camera3D camera{};
    std::span<const Passer> passers;
    std::span<const Foot> feet;
    std::span<const Blighted> blighted;
  };
  void Animate(const Motion& motion);
  /// `dark` as in Darkness().
  void AnimateFlocks(float seconds, Vector3 eye, float dark,
                     const std::vector<Figure>& figures);

  /// See Undergrowth. Corrupted ground hides the nodes on it.
  void set_harvested(const std::set<uint32_t>& gone, bool at_once);
  std::optional<Harvestable> PickNode(Ray ray, Vector3 from, float far) const;
  std::optional<Harvestable> NearestNode(Vector3 from, float reach) const;
  std::optional<Harvestable> NodeOf(uint32_t id) const;

  // The steps of Renderer::Draw(), in the same order.

  /// Collects what Parting, HouseCut and RockCut change in this frame.
  void Part(const RenderFrame& frame);
  /// Adds the fires, windows, lanterns, glowing plants and lava falls.
  void Lights(const Atmosphere& atmosphere, Vector3 target, float clock,
              std::vector<PointLight>& lights) const;
  /// Adds those of the castle, on the storey of the player.
  void CastleLights(const Atmosphere& atmosphere, Vector3 target, float clock,
                    std::vector<PointLight>& lights) const;
  /// The light on figures, dimmed in the castle and in a land that is painted
  /// in dark colors.
  Atmosphere OnFigures(Atmosphere atmosphere) const;
  float indoors() const { return indoors_; }

  void DrawShadows(const RenderFrame& frame);

  /// The view from under still water.
  struct Mirror {
    Camera3D camera{};
    Atmosphere atmosphere;
    /// Whether a box closer than `farthest` meters shows in the water.
    std::function<bool(const BoundingBox& box, float farthest)> shows;
    /// The same for props and figures, which show up close alone.
    std::function<bool(Vector3 at, float reach)> shows_near;
  };
  void DrawMirrored(const RenderFrame& frame, const Mirror& mirror);
  /// Doors, falls and fires, after the figures.
  void DrawMirroredDetails(const RenderFrame& frame, const Mirror& mirror,
                           const protocol::Sky& sky, float wetness,
                           Fires& fires);

  /// Before the land, which it occludes. Grass casts no shadows.
  void DrawVegetation(const RenderFrame& frame);
  /// Floating islands, chunks, castle and low clouds.
  void DrawLand(const RenderFrame& frame);
  /// What DrawLand() left out for the dots, since `discard` turns off early
  /// depth tests.
  void DrawParted(const RenderFrame& frame);
  /// Decals, which can overlap, without depth writes.
  void DrawMarks(const RenderFrame& frame);
  /// Clockwork figures.
  Instances::Drawn DrawAutomatons(
      Shader shader,
      const std::function<bool(Vector3 at, float reach)>& shown) const {
    return automatons_->Draw(shader, shown);
  }
  /// Whether something at a place hangs on the house that's cut open.
  bool CutAway(Vector3 at) const;
  /// Fish, birds and other meshes that change with each frame.
  void DrawLiveMeshes(const RenderFrame& frame);
  /// Over corrupted ground.
  void DrawSea(const RenderFrame& frame, std::span<const Ripple> ripples) const;
  void DrawLighthouses(const RenderFrame& frame) const;
  void DrawFallingWater(const RenderFrame& frame, DepthLayer& layer) const;
  /// The panes of windowed_, over the rooms behind them.
  void DrawGlass(const RenderFrame& frame);
  /// Blends the trunks that cover the player over what's behind them, without
  /// a trace in the depth buffer.
  void DrawFaded(const RenderFrame& frame, DepthLayer& layer);
  /// Fires of the land and of the figures that burn in the territory.
  void DrawFires(const RenderFrame& frame, const protocol::Sky& sky,
                 float wetness, const std::vector<Figure>& figures,
                 Fires& fires) const;

 private:
  using Run = MeshPass::Run;

  /// Leaves out the canyon rock between the camera and the player.
  void CutRock(const Camera3D& camera);
  /// Finds what HouseCut can leave out, once per house.
  void FindCut();
  /// Whether the model has a part of the house that's cut open.
  bool Cuts(const Model& model) const;
  /// Triangles from `from` up to `to` that are neither `hidden` nor drawn by
  /// DrawParting().
  std::vector<Run> Kept(const Model& model, int from, int to,
                        std::vector<Run> hidden = {}) const;

  void DrawIslands(const RenderFrame& frame) const;
  /// Chunks to draw, the closest first, with their distance. From above, those
  /// further than kDetailFar are drawn from far_land_ and left out.
  std::vector<std::pair<float, const Chunk*>> DrawFarLand(
      const RenderFrame& frame) const;
  void DrawChunks(const RenderFrame& frame);
  /// The bark at the front of the chunks' meshes.
  void DrawBark(const RenderFrame& frame,
                std::span<const std::pair<float, const Chunk*>> standing) const;
  /// Front to back for early depth rejection, details before their surfaces.
  /// Fills giving_ and windowed_.
  void DrawStanding(const RenderFrame& frame,
                    std::span<const std::pair<float, const Chunk*>> standing);
  /// The castle and the forts, with what moves in them.
  void DrawStones(const RenderFrame& frame,
                  const std::function<bool(const BoundingBox&)>& shown) const;
  /// The rooms of windowed_.
  void DrawRooms(const RenderFrame& frame);
  void DrawMovers(const RenderFrame& frame) const;
  void DrawParting(const RenderFrame& frame) const;
  /// The parts of a house that are on their way out or back, in dots.
  void DrawCut(const RenderFrame& frame) const;
  void DrawGrass(Grass& grass, const Blight& blight,
                 const RenderFrame& frame) const;
  /// nullopt for a node on corrupted ground.
  std::optional<Harvestable> Clear(std::optional<Harvestable> node) const;
  void DrawLeaves(Foliage& foliage, const RenderFrame& frame) const;
  void DrawPlants(Undergrowth& undergrowth, const Grass* grass,
                  const Blight& blight, const RenderFrame& frame) const;

  int land_;
  Look look_;
  Terrain terrain_;
  Borderland borderland_;
  Paved paved_{world::Paving()};
  /// Of paved_.
  Color cobbles_ = WHITE;
  SeaMix water_;
  std::array<float, 3> sea_glow_{};
  std::array<float, 4> snowed_{};
  Territory territory_;

  std::vector<Chunk> chunks_;
  std::vector<Trunk> trunks_;
  std::unique_ptr<GroundMap> ground_map_;
  /// nullptr if the biome has no turf.
  std::unique_ptr<Grass> grass_;
  std::unique_ptr<Undergrowth> undergrowth_;
  std::unique_ptr<Foliage> foliage_;
  Blight blight_;
  std::unique_ptr<Panes> panes_;
  std::unique_ptr<Castle> castle_;
  /// nullptr in a land without forts.
  std::unique_ptr<Castle> forts_;
  /// Whether castle_ is from set_hall().
  bool hall_ = false;
  bool buried_ = false;
  /// nullptr in a land without stages.
  std::unique_ptr<Mechanisms> mechanisms_;
  std::optional<protocol::Dungeon> dungeon_;
  bool arranged_ = false;
  float indoors_ = 0.0f;
  /// Lowest and highest y of the player's current storey.
  Vector2 storey_{};
  float torchlit_ = 0.0f;
  std::vector<Bulk> bulks_;
  /// Of the land, before those of a hall.
  std::size_t land_bulks_ = 0;

  std::unique_ptr<Sea> sea_;
  std::unique_ptr<Splashes> thrown_;
  std::unique_ptr<Falls> falls_;
  /// Null in a land without fountains.
  std::unique_ptr<Spills> spills_;
  /// Middle of the falling water of each.
  std::vector<Vector3> fountains_;
  std::unique_ptr<Fish> fish_;
  std::unique_ptr<Lilies> lilies_;
  std::unique_ptr<Flocks> flocks_;

  /// nullptr if the land has no floating islands.
  std::unique_ptr<SkyLand> sky_land_;
  /// Of a land with floating islands, and of the neighbors.
  std::unique_ptr<FarLand> far_land_;
  std::unique_ptr<LowClouds> low_clouds_;

  std::unique_ptr<Movers> movers_;
  std::unique_ptr<Doors> doors_;
  std::unique_ptr<Automatons> automatons_;
  std::vector<Vector3> campfires_;
  std::vector<Cube> stones_;
  std::vector<Chimney> chimneys_;
  std::vector<Flame> flames_;
  /// In the houses, behind their windows.
  std::vector<Flame> hearths_;

  /// Campfires without flicker.
  std::vector<PointLight> fires_;
  std::vector<PointLight> town_lights_;
  std::vector<PointLight> flame_lights_;
  std::vector<PointLight> window_lights_;
  std::vector<Lantern> lanterns_;
  struct Lamp {
    Vector3 at{};
    Color light{};
  };
  std::vector<Lamp> lighthouses_;
  std::optional<std::array<float, 3>> fall_light_;
  std::vector<Sight> sights_;
  int first_sight_ = 0;

  // The view of the player, which changes with each frame.
  std::optional<Parting> gives_;
  TrunkFades fades_;
  HouseCut cut_;
  struct Cuttable {
    const Model* model = nullptr;
    Chunk::Stand stand;
    bool glass = false;
  };
  /// Of the house at HouseCut::room().
  std::vector<Cuttable> cuttable_;
  int cuttable_room_ = -1;
  std::map<const Model*, std::vector<Chunk::Stand>> parting_;
  /// Whether a flag, a sail or a hand of a clock is in the way.
  bool movers_part_ = false;
  /// Triangles that cut_ or gives_ leaves out of a frame.
  std::map<const Model*, std::vector<Run>> gone_;
  /// Of those, the rocks that are partly left, by how many of kShares.
  static constexpr int kShares = 8;
  std::map<int, std::map<const Model*, std::vector<Run>>> thin_;
  /// The rooms in a frame whose windows are clear.
  std::vector<const Chunk::Patch::Rooms*> windowed_;
  /// The models that DrawParting() completes.
  std::vector<const Model*> giving_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_LAND_SCENE_H_
