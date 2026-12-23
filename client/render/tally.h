#ifndef NANOMMO_CLIENT_RENDER_TALLY_H_
#define NANOMMO_CLIENT_RENDER_TALLY_H_

namespace nanommo {

/// Draw call statistics.
struct Tally {
  int draws = 0;
  int triangles = 0;

  friend Tally operator-(Tally a, Tally b) {
    return {.draws = a.draws - b.draws, .triangles = a.triangles - b.triangles};
  }
};

/// Since the last ResetTally(). 0 on WebGL and Android, where raylib has no
/// function pointers to hook.
Tally DrawnSoFar();

/// Call at the start of a frame, with a window open.
void ResetTally();

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_TALLY_H_
