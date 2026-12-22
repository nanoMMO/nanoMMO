#ifndef NANOMMO_CLIENT_SCENERY_TREAD_H_
#define NANOMMO_CLIENT_SCENERY_TREAD_H_

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include <raylib.h>

namespace nanommo {

/// What presses the grass away from a place, or a ring for an inner past 0.
struct Foot {
  Vector2 at;
  /// In meters.
  float radius = 0.5f;
  /// From 0 to 1, how flat it's pressed.
  float weight = 1.0f;
  float inner = 0.0f;
};

/// How the grass round a player is pressed down, and rises again.
class Tread {
 public:
  /// Squares along a side, a power of two, of kSquare meters each.
  static constexpr int kSide = 128;
  static constexpr float kSquare = 0.25f;

  /// The way the grass is pushed, up to 1 for flat, and the height it lost.
  struct Bent {
    float x = 0.0f;
    float z = 0.0f;
    float down = 0.0f;
  };

  Tread();

  /// The map stays round the middle, and forgets what it leaves behind.
  void Update(float seconds, Vector2 middle, std::span<const Foot> feet);

  /// Of the square at a place, or upright outside the map.
  Bent At(float x, float z) const;

  /// A pixel a square, which wraps round at the sides. The way is in red and
  /// green round 128, and the height in blue.
  std::span<const uint8_t> pixels() const { return pixels_; }

  /// Whether the last update changed the pixels.
  bool changed() const { return changed_; }

 private:
  // Sixteen blocks a side, most of which have nothing to do.
  static constexpr int kBlock = 8;
  static constexpr int kBlocks = kSide / kBlock;

  struct Square {
    float x = 0.0f;
    float z = 0.0f;
    float speed_x = 0.0f;
    float speed_z = 0.0f;
    float down = 0.0f;
    float to_x = 0.0f;
    float to_z = 0.0f;
    float to_down = 0.0f;
  };

  static int Wrapped(int i) { return i & (kSide - 1); }
  Square& SquareAt(int i, int j) {
    return squares_[Wrapped(j) * kSide + Wrapped(i)];
  }
  void Wake(int i, int j) {
    awake_[Wrapped(j) / kBlock * kBlocks + Wrapped(i) / kBlock] = true;
  }
  void Follow(Vector2 middle);
  void Press(const Foot& foot);
  bool Settle(int block, float seconds);

  bool started_ = false;
  /// The square in the map's low corner, counted from the land's middle.
  int left_ = 0;
  int top_ = 0;
  std::vector<Square> squares_;
  std::array<bool, kBlocks * kBlocks> awake_{};
  std::vector<uint8_t> pixels_;
  bool changed_ = true;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SCENERY_TREAD_H_
