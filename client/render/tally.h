#ifndef NANOMMO_CLIENT_RENDER_TALLY_H_
#define NANOMMO_CLIENT_RENDER_TALLY_H_

namespace nanommo {

/// What the GPU has been asked for, counted where raylib calls OpenGL.
struct Tally {
  int draws = 0;
  int triangles = 0;

  friend Tally operator-(Tally a, Tally b) {
    return {.draws = a.draws - b.draws, .triangles = a.triangles - b.triangles};
  }
};

/// Since the last ResetTally. It stays at zero in a browser and on a phone,
/// whose OpenGL raylib calls without pointers to count at.
Tally DrawnSoFar();

/// Call it with a window open, at the start of a frame.
void ResetTally();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_TALLY_H_
