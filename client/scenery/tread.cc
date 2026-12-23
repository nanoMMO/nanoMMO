#include "client/scenery/tread.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <span>

namespace nanommo {

namespace {

// Rates per second. A released blade swings slightly past upright.
constexpr float kYield = 8.0f;
constexpr float kSpring = 10.0f;
constexpr float kDamping = 4.6f;
constexpr float kRise = 1.4f;

constexpr float kAsleep = 0.004f;

uint8_t Byte(float value) {
  return static_cast<uint8_t>(
      std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
}

}  // namespace

Tread::Tread() : squares_(kSide * kSide), pixels_(4 * kSide * kSide) {
  for (std::size_t k = 0; k < pixels_.size(); k += 4) {
    pixels_[k] = pixels_[k + 1] = 128;
    pixels_[k + 3] = 255;
  }
}

void Tread::Follow(Vector2 middle) {
  const int left = static_cast<int>(std::floor(middle.x / kSquare)) - kSide / 2;
  const int top = static_cast<int>(std::floor(middle.y / kSquare)) - kSide / 2;
  const auto forget = [this](int i, int j) {
    SquareAt(i, j) = Square{};
    Wake(i, j);
  };
  if (!started_ || std::abs(left - left_) >= kSide ||
      std::abs(top - top_) >= kSide) {
    started_ = true;
    std::ranges::fill(squares_, Square{});
    awake_.fill(true);
  } else {
    // What comes in on one side takes the squares left on the other.
    for (int i = std::min(left, left_); i < std::max(left, left_); ++i) {
      for (int j = 0; j < kSide; ++j) {
        forget(i, j);
      }
    }
    for (int j = std::min(top, top_); j < std::max(top, top_); ++j) {
      for (int i = 0; i < kSide; ++i) {
        forget(i, j);
      }
    }
  }
  left_ = left;
  top_ = top;
}

void Tread::Press(const Foot& foot) {
  // In meters, over which the push fades out past the radius.
  constexpr float kHem = 0.35f;
  const float reach = foot.radius + kHem;
  const auto square = [](float at) {
    return static_cast<int>(std::floor(at / kSquare));
  };
  for (int j = std::max(square(foot.at.y - reach), top_);
       j <= std::min(square(foot.at.y + reach), top_ + kSide - 1); ++j) {
    for (int i = std::max(square(foot.at.x - reach), left_);
         i <= std::min(square(foot.at.x + reach), left_ + kSide - 1); ++i) {
      const float dx = (static_cast<float>(i) + 0.5f) * kSquare - foot.at.x;
      const float dz = (static_cast<float>(j) + 0.5f) * kSquare - foot.at.y;
      const float away = std::hypot(dx, dz);
      const float within = std::min(
          std::clamp((reach - away) / kHem, 0.0f, 1.0f),
          foot.inner > 0.0f
              ? std::clamp((away - foot.inner) / kHem + 1.0f, 0.0f, 1.0f)
              : 1.0f);
      if (within <= 0.0f) {
        continue;
      }
      Square& pressed = SquareAt(i, j);
      const float weight = foot.weight * within;
      const float turn = weight / std::max(away, 0.05f);
      if (weight > std::hypot(pressed.to_x, pressed.to_z)) {
        pressed.to_x = dx * turn;
        pressed.to_z = dz * turn;
      }
      pressed.to_down = std::max(pressed.to_down, weight);
      Wake(i, j);
    }
  }
}

bool Tread::Settle(int block, float seconds) {
  const int left = block % kBlocks * kBlock;
  const int top = block / kBlocks * kBlock;
  const float yield = 1.0f - std::exp(-kYield * seconds);
  const float rise = std::exp(-kRise * seconds);
  float most = 0.0f;
  for (int j = top; j < top + kBlock; ++j) {
    for (int i = left; i < left + kBlock; ++i) {
      Square& square = squares_[j * kSide + i];
      if (square.to_down > 0.0f) {
        square.x += (square.to_x - square.x) * yield;
        square.z += (square.to_z - square.z) * yield;
        square.speed_x = square.speed_z = 0.0f;
      } else {
        square.speed_x +=
            (-kSpring * square.x - kDamping * square.speed_x) * seconds;
        square.speed_z +=
            (-kSpring * square.z - kDamping * square.speed_z) * seconds;
        square.x += square.speed_x * seconds;
        square.z += square.speed_z * seconds;
      }
      square.down = square.to_down > square.down
                        ? std::lerp(square.down, square.to_down, yield)
                        : std::max(square.down * rise, square.to_down);
      square.to_x = square.to_z = square.to_down = 0.0f;
      most = std::max({most, std::abs(square.x), std::abs(square.z),
                       std::abs(square.speed_x), std::abs(square.speed_z),
                       square.down});
    }
  }
  const bool still = most < kAsleep;
  for (int j = top; j < top + kBlock; ++j) {
    for (int i = left; i < left + kBlock; ++i) {
      Square& square = squares_[j * kSide + i];
      if (still) {
        square = Square{};
      }
      uint8_t* pixel = &pixels_[4 * (j * kSide + i)];
      pixel[0] = static_cast<uint8_t>(
          std::lround(128.0f + 127.0f * std::clamp(square.x, -1.0f, 1.0f)));
      pixel[1] = static_cast<uint8_t>(
          std::lround(128.0f + 127.0f * std::clamp(square.z, -1.0f, 1.0f)));
      pixel[2] = Byte(square.down);
    }
  }
  return !still;
}

void Tread::Update(float seconds, Vector2 middle, std::span<const Foot> feet) {
  // In seconds, past which the spring would overshoot.
  constexpr float kLongest = 1.0f / 20.0f;
  Follow(middle);
  for (const Foot& foot : feet) {
    Press(foot);
  }
  changed_ = false;
  for (int block = 0; block < kBlocks * kBlocks; ++block) {
    if (awake_[block]) {
      awake_[block] = Settle(block, std::min(seconds, kLongest));
      changed_ = true;
    }
  }
}

Tread::Bent Tread::At(float x, float z) const {
  const int i = static_cast<int>(std::floor(x / kSquare));
  const int j = static_cast<int>(std::floor(z / kSquare));
  if (i < left_ || i >= left_ + kSide || j < top_ || j >= top_ + kSide) {
    return {};
  }
  const Square& square = squares_[Wrapped(j) * kSide + Wrapped(i)];
  // As in grass.vert, which keeps the edge of the map from showing.
  constexpr float kHalf = kSide * kSquare / 2.0f;
  const float off = std::max(std::abs(x - kSquare * left_ - kHalf),
                             std::abs(z - kSquare * top_ - kHalf));
  const float share = std::clamp((kHalf - 0.5f - off) / 4.0f, 0.0f, 1.0f);
  return {.x = share * square.x,
          .z = share * square.z,
          .down = share * square.down};
}

}  // namespace nanommo
