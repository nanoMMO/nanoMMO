#ifndef NANOMMO_TOOLS_SOUNDS_REELS_H_
#define NANOMMO_TOOLS_SOUNDS_REELS_H_

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "client/sound/synth.h"
#include "common/content/content.h"

namespace nanommo::sounds {

struct Entry {
  std::string name;
  /// Renders a variation from a seed.
  std::function<Stereo(uint32_t)> make;
};

/// Writes the entries and reels as WAV files, without an audio device. False on
/// an I/O error.
bool Write(const Content& content, const std::vector<Entry>& entries,
           const std::string& folder);

}  // namespace nanommo::sounds

#endif  // NANOMMO_TOOLS_SOUNDS_REELS_H_
