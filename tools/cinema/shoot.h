#ifndef NANOMMO_TOOLS_CINEMA_SHOOT_H_
#define NANOMMO_TOOLS_CINEMA_SHOOT_H_

#include <string>

#include "absl/status/status.h"

#include "common/content/content.h"
#include "tools/cinema/film.pb.h"

namespace nanommo::cinema {

struct Options {
  std::string out;
  int width = 1920;
  int height = 1080;
  float fps = 30.0f;
  bool tall = false;
  /// Seconds into each shot for a single frame, or -1 for the film.
  float still = -1.0f;
};

/// Renders a shot to <out>/<id>.mp4 with its sound, or a frame of it to a PNG.
/// Needs the GL context of a window, and ffmpeg for a film.
///
/// ```
///   Clock --> Stage --> Animator --> Renderer --> PostProcess --> Encoder
///                                       |                            |
///                                       +--> Soundtrack --> .wav ----+--> .mp4
/// ```
absl::Status Shoot(const Shot& shot, const Content& content,
                   const Options& options);

}  // namespace nanommo::cinema

#endif  // NANOMMO_TOOLS_CINEMA_SHOOT_H_
