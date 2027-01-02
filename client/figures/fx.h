#ifndef NANOMMO_CLIENT_FIGURES_FX_H_
#define NANOMMO_CLIENT_FIGURES_FX_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/billows.h"
#include "client/figures/blows.h"
#include "client/figures/characters.h"
#include "client/figures/cover.h"
#include "client/figures/flits.h"
#include "client/figures/misses.h"
#include "client/figures/pieces.h"
#include "client/figures/streaks.h"
#include "client/figures/strokes.h"
#include "client/render/instances.h"
#include "client/render/program.h"
#include "client/render/style.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/territory.h"
#include "client/scenery/tread.h"
#include "common/content/items.h"
#include "common/content/made.h"
#include "common/content/skills.h"
#include "common/terrain/terrain.h"

namespace nanommo {

struct BladeAt;
struct Canvas;

/// The skills' fx, which look the same at all frame rates.
class Fx {
 public:
  /// The speed left in a hold, as a share, and the catching up, in holds.
  static constexpr float kStill = 0.05f;
  static constexpr float kCatchUp = 1.5f;
  /// In seconds.
  static constexpr float kGhostGap = 0.05f;
  /// In seconds of the weapon tip's path.
  static constexpr float kRibbon = 0.14f;

  /// A swing lands when the weapon in the hand says, from the items.
  /// `dust` is for a landing, see rig::Leaps.
  explicit Fx(const SkillTable& skills, const ItemTable& items = {},
              skills::Fx dust = {});
  ~Fx();

  Fx(const Fx&) = delete;
  Fx& operator=(const Fx&) = delete;

  /// What spots are fitted to. Without `terrain`, to flat ground.
  struct Around {
    std::function<Stature(const Figure&)> mark;
    std::function<const Terrain*(Vector3)> terrain;
  };
  void set_around(Around around) { around_ = std::move(around); }

  /// Whether the factions fight each other here.
  void set_battle(bool battle) { battle_ = battle; }

  /// Draws the art on the ground at a place, `wait` seconds from now.
  void Raise(const skills::Fx& dust, Vector3 at, float wait = 0.0f);

  /// Draws the arts of a milestone around the figure.
  void Celebrate(const skills::Celebration& celebration, const Figure& figure);

  void Update(const std::vector<Figure>& figures, float seconds);

  /// Holds the players and those they hit still for a moment, for weight, and
  /// moves the players to their spots. A player hit in the middle of a skill
  /// keeps moving, together with the strokes of that skill.
  void Hold(std::vector<Figure>& figures) const;

  /// What the skills are drawn with, and where.
  struct Scene {
    /// With a terrain.
    const Grounds& grounds;
    const Characters& characters;
    const Atmosphere& atmosphere;
    /// Colors of the ground at a place.
    std::function<Look(Vector3 at)> look;
    /// In m/s, east and south.
    Vector2 wind{0.0f, 0.0f};
  };

  /// Builds the frame's pieces and strokes. Call it before the frame's passes.
  void Gather(const Scene& scene, const Camera3D& camera);

  /// By the names that world.frag gives the light and the fog.
  std::array<const Program*, 3> programs() const {
    const auto [whole, torn] = billows_.programs();
    return {&pieces_.program(), whole, torn};
  }

  /// With the uniforms of lamps.glsl and style.glsl, for stones and dust.
  std::array<const Program*, 2> lamplit_programs() const {
    return {&pieces_.program(), &strokes_.program()};
  }

  /// Light and shade of the smoke.
  void set_light(const Atmosphere& atmosphere);

  void DrawSolid(Billows::Pass pass = Billows::Pass::kFrame) const;

  /// The shader of DrawLight(), for a DryRun.
  void DrawAhead() { strokes_.DrawAhead(); }

  /// Into the framebuffer that PostProcess bends the frame by.
  void DrawBends(unsigned int framebuffer);

  /// Draw them after what's solid.
  void DrawGhosts(const Characters& characters, Shader shader) const;

  /// Draw it last, as it goes over what's behind it.
  void DrawLight(const Atmosphere& atmosphere);

  /// The few that matter most to who's looking.
  void Lights(const Camera3D& camera, const Grounds& grounds,
              std::vector<PointLight>& lights) const;

  /// In meters, for the caster alone. The strongest of the casts.
  Vector3 Shake() const;

  /// In meters, for our camera.
  float Zoom() const;

  /// The two tones of an impact frame, for the caster alone.
  struct Impact {
    Color light;
    Color dark;
  };
  std::optional<Impact> Flash() const;

  /// Presses the grass flat under what lies on the ground.
  void Press(std::vector<Foot>& feet) const;

  /// A wave that has just set out over the ground.
  struct Shock {
    Vector3 at;
    /// In meters.
    float reach = 1.0f;
  };
  /// Those since the last call.
  std::vector<Shock> TakeShocks() { return std::exchange(shocks_, {}); }

  /// A blow without a hit effect, for the Contact to come.
  void Miss(uint32_t player, uint32_t target, bool monster) {
    misses_.Add(player, target, monster);
  }

  /// Hit frames reached since the last call.
  std::vector<Contact> TakeContacts() { return std::exchange(contacts_, {}); }

  std::size_t casts() const { return casts_.size(); }
  /// As of the last Gather.
  int triangles() const {
    return pieces_.triangles() + strokes_.triangles() + billows_.triangles();
  }

 private:
  /// One whom a skill is about to hit.
  struct Mark {
    /// Who().
    uint64_t who = 0;
    Vector3 at;
    float height = 1.8f;
    /// Factor on the arts for a large body.
    float scale = 1.0f;
    /// Factor on those that would run into the ones of a neighbor.
    float room = 1.0f;
  };

  struct ArtPlace {
    Vector3 at;
    /// In meters, in place of Fx.size.
    float size = 1.0f;
    bool marked = false;
  };

  struct Cast {
    Figure figure;
    /// In seconds, with time held back by the blows that land.
    float clock = 0.0f;
    float time = 0.0f;
    /// The clock as of the last Update.
    float heard = -1.0f;
    std::optional<Vector3> target;
    /// Meters that a made skill has it up in the air.
    float risen = 0.0f;
    /// The last that the figure had, for what flies on after a harvest.
    std::optional<Reaped> harvested;
    uint32_t seed = 0;
    /// Seconds until the skill and the effects are over.
    float end = 0.0f;
    std::vector<bool> landed;
    std::set<uint32_t> struck;
    std::set<uint32_t> rivals;
    /// Bodies of the target, of those struck and of those marked, as last seen.
    std::vector<Stature> bodies;
    /// By Who().
    std::map<uint64_t, Mark> known;
    /// For each art, those that it's drawn at, from when it starts.
    std::vector<std::optional<std::vector<Mark>>> marks;
    std::deque<std::pair<float, Vector3>> path;
    std::vector<BladeAt> blade;
    /// One for each of the skill's spots.
    std::vector<Perch> perches;

    /// Where it's drawn at a time of the cast.
    std::optional<Flit> At(float seconds) const {
      return FlitAt(perches, {.at = figure.position, .yaw = figure.yaw},
                    seconds);
    }
  };

  /// An art without a cast.
  struct Loose {
    skills::Fx art;
    /// At the feet.
    Vector3 at;
    /// Seconds, below 0 until it starts.
    float age = 0.0f;
    uint32_t seed = 0;
    /// Who() it goes with, or 0.
    uint64_t with = 0;
    /// Of the client's player.
    bool yours = false;
  };

  /// What all arts of a frame are drawn with.
  struct Frame {
    const Characters& characters;
    /// Of the camera.
    Vector3 target;
    Viewpoint sight;
    /// For what stands at a place.
    std::function<Canvas(Vector3 at)> canvas_at;
    /// From 0 for a few casts to 1 for a crowd of them.
    float busy = 0.0f;
  };

  /// Factors on the number of pieces and on the strength of a cast's arts.
  struct Share {
    float many = 1.0f;
    float calm = 1.0f;
  };

  void DrawFishing(const Frame& frame);
  void DrawLoose(const Frame& frame) const;
  void DrawCast(Cast& cast, const Frame& frame);
  /// Returns whether one of them is a brush, which takes the place of the
  /// ribbon after the blade.
  bool DrawArts(const Cast& cast, const skills::Skill& skill, Share share,
                const std::optional<HiddenDepths>& cover,
                const Viewpoint& sight, Canvas& canvas);
  /// In a crowd ours stands out, while everyone else's is told more
  /// briefly. `away` is in meters.
  static Share ShareOf(const Cast& cast, float away, float busy);

  /// Moves the arts without a cast on, and drops those that are over.
  void Age(const std::vector<Figure>& figures, float seconds);
  /// The height of a SURGE is the height of the wave.
  static Vector3 PlaceOf(const Loose& loose) {
    const float up =
        loose.art.kind() == skills::Fx::SURGE ? 0.0f : loose.art.up();
    return {loose.at.x, loose.at.y + up, loose.at.z};
  }

  /// Seconds until the last effect of the skill is over.
  static float EndOf(const skills::Skill& skill);
  /// nullptr if unknown.
  const skills::Skill* SkillOf(uint32_t id) const;
  /// nullptr for bare hands.
  const items::Weapon* WeaponOf(const Figure& figure) const;
  /// In seconds.
  float Lag(const Cast& cast) const;
  std::optional<Color> ElementOf(uint32_t id, const skills::Skill& skill) const;
  /// Fits the spots that are still to come to their targets, and the current
  /// one, which follows the target.
  void Perches(Cast& cast, const skills::Skill& skill,
               const std::vector<Figure>& figures) const;
  /// Finds those that the arts are drawn at, as Fx.EACH has it.
  void MarkTargets(Cast& cast, const skills::Skill& skill,
                   const std::vector<Figure>& figures) const;
  /// Follows those that the cast knows, and adds the new ones by their Who().
  void Learn(Cast& cast, const std::set<uint64_t>& struck,
             const std::vector<Figure>& figures) const;
  /// Finds the bodies that could hide the cast from the camera.
  void Behold(Cast& cast, const std::vector<Figure>& figures) const;
  /// The target of a time in the cast. nullptr without spots.
  static const Stature* StatureOf(const Cast& cast, float seconds);
  /// Feet of the target of an fx, or of the hop for a skill with hops.
  std::optional<Vector3> TargetOf(const Cast& cast, const skills::Fx& fx) const;
  /// One afterimage for each spot that the cast has left.
  void AddPerchGhosts(const Cast& cast, const skills::Fx& fx,
                      const Characters& characters) const;
  /// Keeps up with where the cast's blade has been, and is about to go.
  static void Follow(Cast& cast, const skills::Look& look,
                     const Characters& characters);
  /// Where an art is, or nothing while the target or the blade is missing.
  std::optional<Vector3> PlaceOf(const Cast& cast, const skills::Fx& fx,
                                 const Terrain& terrain) const;
  /// Those that an art is drawn at. Empty for one without marks.
  static std::span<const Mark> MarksOf(const Cast& cast, int index);
  /// On the ground, one for each mark. Empty while the target is missing.
  std::vector<ArtPlace> FeetOf(const Cast& cast, int index) const;
  /// As PlaceOf(), for each mark.
  std::vector<ArtPlace> PlacesOf(const Cast& cast, int index,
                                 const Terrain& terrain) const;
  /// Of an art that names none.
  static Color OwnColor(const Cast& cast, const skills::Fx& fx);
  void AddRibbon(const Cast& cast, Canvas& canvas) const;

  Around around_;
  bool battle_ = false;
  std::map<uint32_t, skills::Skill> skills_;
  std::shared_ptr<const MadeSkills> made_;
  std::map<uint32_t, items::Weapon> weapons_;
  std::map<uint32_t, Color> elements_;
  std::map<uint32_t, Cast> casts_;
  uint32_t seeds_ = 0;
  uint32_t casting_ = 0;
  uint32_t biting_ = 0;
  std::vector<Figure> anglers_;
  skills::Fx dust_;
  std::vector<Loose> loose_;
  Streaks streaks_;
  Strokes strokes_;
  Pieces pieces_;
  Billows billows_;
  std::vector<Shock> shocks_;
  std::vector<Contact> contacts_;
  Misses misses_;
  /// How strong the lights are, weaker by day.
  float shine_ = 1.0f;
  mutable Instances ghosts_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_FX_H_
