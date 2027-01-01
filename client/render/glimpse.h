#ifndef NANOMMO_CLIENT_RENDER_GLIMPSE_H_
#define NANOMMO_CLIENT_RENDER_GLIMPSE_H_

#include <array>
#include <cstddef>
#include <optional>

#include <raylib.h>

namespace nanommo {

/// Whether two cameras are within 1.5 m and 6 degrees of each other.
bool SeesAlike(const Camera3D& one, const Camera3D& other);

/// The share of the frame that a draw covers where nothing hides it, for work
/// that a hidden thing doesn't need. The GPU counts the pixels with an
/// occlusion query, whose answer is read in a later frame, without waiting for
/// it.
///
/// ```
///   frame      1           2           3
///   CPU        Begin End   Begin End   Begin End
///   GPU                    counts 1    counts 2
///   Share()    nothing     nothing     of frame 1
/// ```
class Glimpse {
 public:
  Glimpse();
  ~Glimpse();

  Glimpse(const Glimpse&) = delete;
  Glimpse& operator=(const Glimpse&) = delete;

  /// Around the draws, which `from` sees. Reads the answers that are there.
  void Begin(const Camera3D& from);
  void End();

  /// In [0, 1], or nothing without an answer for a view like that of `camera`.
  /// OpenGL ES can't count pixels and has no answers.
  std::optional<float> Share(const Camera3D& camera) const;

 private:
  /// Frames that the GPU can be behind before one goes uncounted.
  static constexpr std::size_t kBehind = 4;

  struct Count {
    unsigned int query = 0;
    Camera3D from{};
    /// Of the frame.
    float pixels = 1.0f;
    bool asked = false;
  };
  struct Answer {
    Camera3D from{};
    float share = 0.0f;
  };

  void Read();

  std::array<Count, kBehind> counts_;
  /// The oldest of them, which is used next.
  std::size_t next_ = 0;
  bool counting_ = false;
  std::optional<Answer> answer_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_RENDER_GLIMPSE_H_
