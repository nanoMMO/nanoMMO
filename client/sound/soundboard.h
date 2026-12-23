#ifndef NANOMMO_CLIENT_SOUND_SOUNDBOARD_H_
#define NANOMMO_CLIENT_SOUND_SOUNDBOARD_H_

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <vector>

#include "client/sound/audio.h"
#include "client/sound/foley.h"
#include "client/sound/skill_sounds.h"
#include "client/sound/soundscape.h"
#include "common/content/skills.h"

namespace nanommo {

/// The game's sounds, made in a few takes as it starts.
class Soundboard {
 public:
  static constexpr int kStepTakes = 8;
  static constexpr int kSlideTakes = 4;

  /// departure is a recording to play in place of the sound made from numbers.
  Soundboard(const AudioDevice& device, const SkillTable& skills,
             std::optional<Samples> departure = std::nullopt);

  /// From 0 to 1.
  void set_volume(float volume) { volume_ = volume; }

  void Step(Ground ground, Heard heard);

  void Skill(const SkillUse& use, Heard heard);

  /// A weapon goes onto a back, or comes off it.
  void Slide(bool drawn, Heard heard);

  /// Call it each frame, for the sounds that are due.
  void Update(float seconds);

  void Departure();

  /// By the land's place in Lands().
  void Arrival(int land);

  void PickUp(bool gold);

  void Mention();

 private:
  using Takes = std::vector<std::unique_ptr<Clip>>;

  void Play(const Takes& takes, Variety& variety, Heard heard);
  void Play(const Cue& cue);

  float volume_ = 1.0f;
  std::map<Ground, Takes> steps_;
  std::map<Ground, Variety> step_varieties_;
  std::array<Takes, 2> slides_;
  Variety slide_variety_;
  std::array<Takes, 2> pick_ups_;
  Variety pick_up_variety_;
  SkillSounds skills_;
  Takes skill_clips_;
  std::vector<Cue> due_;
  std::unique_ptr<Clip> departure_;
  std::vector<std::unique_ptr<Clip>> arrivals_;
  std::unique_ptr<Clip> mention_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_SOUNDBOARD_H_
