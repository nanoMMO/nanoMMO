#ifndef NANOMMO_CLIENT_FIGURES_FX_H_
#define NANOMMO_CLIENT_FIGURES_FX_H_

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
#include "client/figures/characters.h"
#include "client/scenery/atmosphere.h"
#include "common/content/items.h"
#include "common/content/skills.h"
#include "common/terrain/terrain.h"

namespace nanommo {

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
  Fx(const SkillTable& skills, Shader lit, const ItemTable& items = {});
  ~Fx();

  Fx(const Fx&) = delete;
  Fx& operator=(const Fx&) = delete;

  void Update(const std::vector<Figure>& figures, float seconds);

  /// Holds the players and what they hit still for a moment, for weight.
  void Hold(std::vector<Figure>& figures) const;

  void DrawSolid(const Terrain& terrain) const;

  /// Draw them after what's solid.
  void DrawGhosts(const Characters& characters) const;

  /// Draw it last, as it goes over what's behind it.
  void DrawLight(const Camera3D& camera, const Terrain& terrain,
                 const Atmosphere& atmosphere,
                 const Characters& characters) const;

  void Lights(const Terrain& terrain, std::vector<PointLight>& lights) const;

  /// In meters.
  Vector3 Shake(Vector3 camera) const;

  /// In meters, for our own camera.
  float Zoom() const;

  std::size_t casts() const { return casts_.size(); }

 private:
  struct Cast {
    Figure figure;
    /// In seconds, with time held back by the blows that land.
    float clock = 0.0f;
    float time = 0.0f;
    std::optional<Vector3> target;
    uint32_t seed = 0;
    std::vector<bool> landed;
    std::set<uint32_t> struck;
    std::deque<std::pair<float, Vector3>> path;
  };

  /// In seconds, with weight for how much longer than the skill's stop it is.
  struct Beat {
    float at = 0.0f;
    float weight = 1.0f;
  };
  std::vector<Beat> BlowsOf(const skills::Skill& skill,
                            const Figure& figure) const;
  /// In seconds.
  float Lag(const Cast& cast) const;
  /// As we see it, with the target alive and in reach.
  bool Lands(Cast& cast, const skills::Skill& skill,
             const std::vector<Figure>& figures) const;
  std::optional<Color> ElementOf(uint32_t id, const skills::Skill& skill) const;

  std::map<uint32_t, skills::Skill> skills_;
  std::map<uint32_t, items::Weapon> weapons_;
  /// In seconds, by the skill's id.
  std::map<uint32_t, float> ends_;
  std::map<uint32_t, Color> elements_;
  std::map<uint32_t, Cast> casts_;
  uint32_t seeds_ = 0;
  Shader light_;
  Model shard_;
  uint32_t casting_ = 0;
  uint32_t biting_ = 0;
  std::vector<Figure> anglers_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_FX_H_
