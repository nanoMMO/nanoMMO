#ifndef NANOMMO_CLIENT_SOUND_SKILL_SOUNDS_H_
#define NANOMMO_CLIENT_SOUND_SKILL_SOUNDS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <tuple>
#include <vector>

#include "client/sound/soundscape.h"
#include "client/sound/strikes.h"
#include "client/sound/synth.h"
#include "common/content/skills.h"

namespace nanommo {

/// A skill or a monster's swing, as it starts.
struct SkillUse {
  uint32_t skill = 0;
  Arm arm = Arm::kSword;
  /// Whether a foe is picked, for the fx there.
  bool target = false;
  /// What the foe is made of.
  std::optional<Substance> substance;
  /// Whether it's the player's at this screen.
  bool yours = false;
  /// In seconds from now, when it starts.
  float in = 0.0f;
};

/// A clip to play, by its place among the clips.
struct Cue {
  std::size_t clip = 0;
  /// In seconds from now.
  float in = 0.0f;
  Heard heard;
  /// Where 2 is an octave up.
  float pitch = 1.0f;
};

/// Turns the others down as more of them fight at once.
class Crowd {
 public:
  /// A volume from 0 to 1 for one more of them.
  float Join();

  void Update(float seconds);

 private:
  float crowd_ = 0.0f;
};

/// The skills' sounds in a few takes, and which of them a skill plays. It needs
/// no audio device.
class SkillSounds {
 public:
  static constexpr int kTakes = 2;
  static constexpr int kStruckTakes = 3;

  /// Makes them all, over the cores there are.
  explicit SkillSounds(const SkillTable& skills);

  const std::vector<Stereo>& clips() const { return clips_; }

  /// Hands the clips over to what plays them, as they take up memory.
  std::vector<Stereo> TakeClips();

  std::vector<Cue> CuesOf(const SkillUse& use, Heard heard);

  /// Call it each frame.
  void Update(float seconds) { crowd_.Update(seconds); }

 private:
  struct Takes {
    /// For your own.
    std::vector<std::size_t> clear;
    /// For those of others.
    std::optional<std::size_t> muffled;
    std::vector<float> blows;
  };
  /// By the skill, the arm and whether a foe is picked.
  using Key = std::tuple<uint32_t, Arm, bool>;

  void Add(const SkillTable& skills, const skills::Skill& skill);
  void Add(const skills::Skill& skill, const Manner& manner, int clear,
           bool muffled);
  /// Fills in the clips of the takes.
  void Make();
  const Takes* Find(const SkillUse& use) const;
  void AddStruck(const Takes& takes, Substance substance,
                 std::vector<Cue>& cues);

  /// A take to make, and where its clips go.
  struct Job {
    const skills::Skill* skill = nullptr;
    Manner manner;
    uint32_t seed = 0;
    std::optional<std::size_t> clear;
    std::optional<std::size_t> muffled;
  };

  std::vector<Job> jobs_;
  std::vector<Stereo> clips_;
  std::map<Key, Takes> takes_;
  std::array<std::vector<std::size_t>, kSubstances.size()> struck_;
  Variety variety_;
  Variety struck_variety_;
  Crowd crowd_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_SKILL_SOUNDS_H_
