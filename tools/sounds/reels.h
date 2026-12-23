#ifndef NANOMMO_TOOLS_SOUNDS_REELS_H_
#define NANOMMO_TOOLS_SOUNDS_REELS_H_

#include <functional>
#include <string>
#include <vector>

#include "client/sound/synth.h"
#include "common/content/content.h"

namespace nanommo::sounds {

/// Audio scene rendered through the game mixer.
struct Reel {
  /// File name without extension.
  std::string name;
  std::function<Stereo()> make;
};

/// One reel per pair of weapon and hard material, per ground and per skill,
/// plus combos and a fight.
std::vector<Reel> Reels(const Content& content);

/// Exports the reels as WAV without an audio device. False on an I/O error.
bool Write(const std::vector<Reel>& reels, const std::string& folder);

}  // namespace nanommo::sounds

#endif  // NANOMMO_TOOLS_SOUNDS_REELS_H_
