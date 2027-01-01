#ifndef NANOMMO_CLIENT_SOUND_SOUNDBOARD_H_
#define NANOMMO_CLIENT_SOUND_SOUNDBOARD_H_

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <vector>

#include <raylib.h>

#include "client/figures/animator.h"
#include "client/figures/blows.h"
#include "client/figures/topple.h"
#include "client/scenery/castle/mechanisms.h"
#include "client/scenery/fireworks.h"
#include "client/sound/bones.h"
#include "client/sound/foley.h"
#include "client/sound/impacts.h"
#include "client/sound/mixer.h"
#include "client/sound/recordings.h"
#include "client/sound/soundscape.h"
#include "client/sound/strikes.h"
#include "client/sound/synth.h"
#include "client/sound/takes.h"
#include "common/content/content.h"
#include "common/content/made.h"

namespace nanommo {

/// `run` is the position of a basic attack in its combo, [0, 1].
Weight WeightOf(const skills::Skill& skill, const Contact& contact, float run,
                bool kills);

/// Gain control for the sounds of other players, by 1/sqrt(n) of the recent
/// ones.
class Crowd {
 public:
  /// Gain for the next sound, which counts as `share` of one.
  float Join(float share = 1.0f);

  void Update(float seconds);

 private:
  float crowd_ = 0.0f;
};

/// Maps the figures and contacts of a frame to shots on the mixer. Independent
/// of the audio device.
///
///   figures --Casts------> swing or cast sound -+
///   figures --Footsteps--> step ----------------+--Takes--> Shot --> Mixer
///   figures --Leap-------> step on landing -----+
///   figures --Rush-------> rush of air ---------+
///   figures --Harvest----> impact or rustle ----+
///   figures --Stow-------> slide ---------------+
///   contacts ------------> impact or hit sound -+
///   reports -------------> liftoff, boom -------+
///   toppled -------------> collapse ------------+
///   devices -------------> gate, fire or bell --+
///   deaths --------------> crumble -------------+
class Soundboard {
 public:
  /// Input of a frame.
  struct Scene {
    const std::vector<Figure>& figures;
    const std::vector<Contact>& contacts;
    std::span<const Topple> toppled = {};
    std::span<const Mechanisms::Heard> devices = {};
    std::function<std::optional<Gait>(const Figure&)> gait;
    std::function<Ground(const Figure&)> ground;
    Vector3 ears{0.0f, 0.0f, 0.0f};
    /// Right vector of the camera.
    Vector3 right{1.0f, 0.0f, 0.0f};
    Space space = Space::kOpen;
  };

  /// `recordings` replace the synthesized sounds of skills, by skill id, and
  /// `departure` that of a portal.
  Soundboard(const Content& content, Takes::On on,
             std::map<uint32_t, Recording> recordings = {},
             std::optional<Samples> departure = std::nullopt);

  /// Processes a frame. Call after Renderer::Animate().
  void Hear(const Scene& scene, float seconds);

  void Departure();

  /// Index into Lands().
  void Arrival(int land);

  /// Once for all loot of a frame.
  void PickUp();

  void Mention();

  /// A shell that lifts off or bursts, late by the distance.
  void Firework(const Fireworks::Report& report, Vector3 ears, Vector3 right);

  /// `bones` for the steps of a monster of BONE.
  static Takes::Key StepKey(Ground ground, bool bones = false);

  Mixer& mixer() { return mixer_; }
  Takes& takes() { return takes_; }

 private:
  struct Held {
    Arm arm = Arm::kFist;
    items::Weapon weapon;
  };
  /// Health of a monster in the previous frame, and the damage of its last hit.
  struct Wounds {
    int health = 0;
    int lost = 0;
    bool dead = false;
  };
  /// The sound of a Resource.pose.
  struct Harvesting {
    /// Seconds from the start of the pose.
    float at = 0.0f;
    bool mines = false;
  };
  /// Selects a CastSound, a HitSound or a Recording.
  struct Voicing {
    uint32_t skill = 0;
    Manner manner;
    bool muffled = false;
  };

  void Learn(const Content& content);
  /// Prefetches the takes for a figure on its first frame in range.
  void Expect(const Figure& figure);
  void WantImpacts(Arm arm, monsters::Material material);
  void WantSwings(Arm arm);
  void WantSteps(Ground ground, bool bones = false);
  Takes::Key WantCrumble(uint32_t kind);
  Takes::Key WantCast(const Voicing& voicing);
  Takes::Key WantHit(const Voicing& voicing, int beat);
  Voicing VoicingOf(const skills::Skill& skill, const Figure& figure) const;

  /// Material of the target, std::nullopt without one.
  std::optional<monsters::Material> TargetOf(const Scene& scene,
                                             const Figure& figure) const;
  /// True if dead, or if another hit like the last one would kill.
  bool Falls(const Figure& monster) const;

  void Cast(const Scene& scene, const Figure& figure);
  /// A blow on a crystal, or a plant that comes off.
  void Harvest(const Figure& figure, const Harvesting& harvesting,
               const Heard& heard);
  /// The ball of a tower, where and when it lands.
  void Burst(const Scene& scene, const Figure& tower);
  void Fall(const Scene& scene, const Topple& tower);
  /// Of a dungeon.
  void Move(const Scene& scene, const Mechanisms::Heard& device);
  Takes::Key WantDevice(Mechanisms::Heard::Kind kind, float size);
  /// Skeletons that died in this frame.
  void FallApart(const Scene& scene, const std::vector<const Figure*>& dead);
  void Swish(Arm arm, const Heard& heard, float volume, Role role, float in);
  void Strike(const Scene& scene, const Contact& contact);
  /// The sound of the skill on its targets.
  void Hit(const Figure& attacker, const Contact& contact, const Heard& heard);
  /// The layer of your hits by the material of the target.
  void Answer(monsters::Material material, const Heard& heard);
  void PlayStep(const Scene& scene, const Figure& figure, float loud = 1.0f);
  void Slide(const Scene& scene, const Figure& figure);
  void Rush(const Scene& scene, const Figure& figure);

  const Held& HeldBy(const Figure& figure) const;
  float LevelOf(uint32_t skill) const;
  const skills::Skill* SkillOf(uint32_t id) const;
  monsters::Material MaterialOf(const Figure& monster) const;
  /// nullptr for a synthesized skill.
  const Recording* RecordingOf(uint32_t skill) const;
  /// Gain of the skills of a figure.
  float ShareOf(const Figure& figure) const;

  /// By kind.
  std::map<uint32_t, monsters::Material> materials_;
  /// The kinds of BONE that fall apart.
  std::map<uint32_t, Remains> remains_;
  /// Weapon class of the kinds that attack with a skill that has fx.
  std::map<uint32_t, Arm> swingers_;
  /// By item id.
  std::map<uint32_t, Held> held_;
  std::map<uint32_t, skills::Skill> skills_;
  std::map<uint32_t, Recording> recordings_;
  std::shared_ptr<const MadeSkills> made_;
  /// By Resource.pose.
  std::map<uint32_t, Harvesting> harvests_;
  /// Position of each basic attack in the combo, [0, 1].
  std::map<uint32_t, float> runs_;

  Takes takes_;
  Mixer mixer_;
  Footsteps footsteps_;
  Casts casts_;
  Crowd crowd_;
  /// Of the steps.
  Crowd walkers_;
  Noise dice_{20u};
  /// Gain of the current skill of other players, by player id.
  std::map<uint32_t, float> shares_;
  /// By monster id.
  std::map<uint32_t, Wounds> wounds_;
  std::set<uint64_t> expected_;
  std::set<uint64_t> aloft_;
  /// Rush::count of the players in range, by player id.
  std::map<uint32_t, uint32_t> rushes_;
  /// Weapon classes and hard materials in range, for prefetching their pairs.
  std::set<Arm> arms_;
  std::set<monsters::Material> hard_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_SOUNDBOARD_H_
