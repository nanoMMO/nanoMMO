#ifndef NANOMMO_CLIENT_FIGURES_FX_H_
#define NANOMMO_CLIENT_FIGURES_FX_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/billows.h"
#include "client/figures/blows.h"
#include "client/figures/characters.h"
#include "client/figures/pieces.h"
#include "client/figures/streaks.h"
#include "client/figures/strokes.h"
#include "client/render/instances.h"
#include "client/render/style.h"
#include "client/scenery/atmosphere.h"
#include "client/scenery/tread.h"
#include "common/content/items.h"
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

  void Update(const std::vector<Figure>& figures, float seconds);

  /// Holds the players and what they hit still for a moment, for weight.
  void Hold(std::vector<Figure>& figures) const;

  /// What the skills are drawn with, and where.
  struct Scene {
    const Terrain& terrain;
    const Characters& characters;
    const Atmosphere& atmosphere;
    Look look;
    /// In m/s, east and south.
    Vector2 wind{0.0f, 0.0f};
  };

  /// Builds the frame's pieces and strokes. Call it before the frame's passes.
  void Gather(const Scene& scene, const Camera3D& camera);

  /// By the names that world.frag gives the light and the fog.
  std::array<Shader, 3> shaders() const {
    const auto [whole, torn] = billows_.shaders();
    return {pieces_.shader(), whole, torn};
  }

  /// Light and shade of the smoke.
  void set_light(const Style& style, const Atmosphere& atmosphere);

  /// Held poses per second, 0 for a new one on each frame.
  void set_poses(float poses) { poses_ = poses; }

  void DrawSolid(Billows::Pass pass = Billows::Pass::kFrame) const;

  /// Into the framebuffer that PostProcess bends the frame by.
  void DrawBends(unsigned int framebuffer);

  /// Draw them after what's solid.
  void DrawGhosts(const Characters& characters, Shader shader) const;

  /// Draw it last, as it goes over what's behind it.
  /// `lined` as in Strokes::Draw().
  void DrawLight(const Atmosphere& atmosphere, bool lined);

  /// The few that matter most to who's looking.
  void Lights(const Camera3D& camera, const Terrain& terrain,
              std::vector<PointLight>& lights) const;

  /// In meters, for the caster alone. The strongest of the casts.
  Vector3 Shake() const;

  /// In meters, for our own camera.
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

  /// Hit frames reached since the last call.
  std::vector<Contact> TakeContacts() { return std::exchange(contacts_, {}); }

  std::size_t casts() const { return casts_.size(); }
  /// As of the last Gather.
  int triangles() const {
    return pieces_.triangles() + strokes_.triangles() + billows_.triangles();
  }

 private:
  struct Cast {
    Figure figure;
    /// In seconds, with time held back by the blows that land.
    float clock = 0.0f;
    float time = 0.0f;
    /// The clock as of the last Update.
    float heard = -1.0f;
    std::optional<Vector3> target;
    uint32_t seed = 0;
    std::vector<bool> landed;
    std::set<uint32_t> struck;
    std::deque<std::pair<float, Vector3>> path;
    std::vector<BladeAt> blade;
  };

  struct Landing {
    Vector3 at;
    /// Seconds.
    float age = 0.0f;
    uint32_t seed = 0;
  };

  /// nullptr for bare hands.
  const items::Weapon* WeaponOf(const Figure& figure) const;
  /// In seconds.
  float Lag(const Cast& cast) const;
  std::optional<Color> ElementOf(uint32_t id, const skills::Skill& skill) const;
  /// Keeps up with where the cast's blade has been, and is about to go.
  static void Follow(Cast& cast, const skills::Look& look,
                     const Characters& characters);
  /// Where an art is, or nothing while its target or its blade is missing.
  std::optional<Vector3> PlaceOf(const Cast& cast, const skills::Fx& fx,
                                 const Terrain& terrain) const;
  void AddRibbon(const Cast& cast, Canvas& canvas) const;

  std::map<uint32_t, skills::Skill> skills_;
  std::map<uint32_t, items::Weapon> weapons_;
  /// In seconds, by the skill's id.
  std::map<uint32_t, float> ends_;
  std::map<uint32_t, Color> elements_;
  std::map<uint32_t, Cast> casts_;
  uint32_t seeds_ = 0;
  uint32_t casting_ = 0;
  uint32_t biting_ = 0;
  std::vector<Figure> anglers_;
  skills::Fx dust_;
  std::vector<Landing> landings_;
  Streaks streaks_;
  Strokes strokes_;
  Pieces pieces_;
  Billows billows_;
  float poses_ = 0.0f;
  std::vector<Shock> shocks_;
  std::vector<Contact> contacts_;
  /// How strong the lights are, weaker by day.
  float shine_ = 1.0f;
  mutable Instances ghosts_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_FX_H_
