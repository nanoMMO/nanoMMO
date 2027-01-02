#ifndef NANOMMO_CLIENT_SOUND_RECORDINGS_H_
#define NANOMMO_CLIENT_SOUND_RECORDINGS_H_

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "client/sound/synth.h"
#include "common/content/content.h"

namespace nanommo {

/// The files of a skill in sounds/skills, on one timeline.
///
///   phantom-rush.ogg       |--rush------burst--|  from the start of the skill
///   phantom-rush-hits.ogg  |          |--cut---|  left out by a miss
struct Recording {
  std::string cast;
  /// Empty for a skill without a sound for the hits.
  std::string hits;
  /// Seconds from the start of the skill to each hit.
  std::vector<float> beats;
};

/// File name of a skill, such as "heart-of-stone".
std::string FileNameOf(const std::string& skill);

/// By skill id. Skills without a file are left out.
std::map<uint32_t, Recording> SkillRecordings(const SkillTable& skills);

/// Decodes the file. Silent if that fails. Works on any thread.
Stereo CastOf(const Recording& recording);

/// From the given hit to the next one.
Stereo HitOf(const Recording& recording, int beat);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_RECORDINGS_H_
