#ifndef NANOMMO_CLIENT_SOUND_SOUNDBOARD_H_
#define NANOMMO_CLIENT_SOUND_SOUNDBOARD_H_

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "client/sound/audio.h"
#include "client/sound/foley.h"
#include "client/sound/soundscape.h"
#include "common/content/skills.h"

namespace nanommo {

/// The game's sounds, made in a few takes as it starts.
class Soundboard {
 public:
  static constexpr int kStepTakes = 8;
  static constexpr int kSkillTakes = 3;

  /// departure is a recording to play in place of the sound made from numbers.
  Soundboard(const AudioDevice& device, const SkillTable& skills,
             std::optional<Samples> departure = std::nullopt);

  /// From 0 to 1.
  void set_volume(float volume) { volume_ = volume; }

  void Step(Ground ground, Heard heard);

  /// target is true with a monster picked, for the fx there.
  void Skill(uint32_t skill, bool target, Heard heard);

  void Departure();

  /// By the land's place in Lands().
  void Arrival(int land);

  void Mention();

 private:
  using Takes = std::vector<std::unique_ptr<Clip>>;

  void Play(const Takes& takes, Variety& variety, Heard heard);

  float volume_ = 1.0f;
  std::map<Ground, Takes> steps_;
  std::map<Ground, Variety> step_varieties_;
  /// By the skill's id, and whether a monster was picked.
  std::map<std::pair<uint32_t, bool>, Takes> skills_;
  Variety skill_variety_;
  std::unique_ptr<Clip> departure_;
  std::vector<std::unique_ptr<Clip>> arrivals_;
  std::unique_ptr<Clip> mention_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_SOUNDBOARD_H_
