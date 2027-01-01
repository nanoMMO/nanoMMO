#include "client/render/glimpse.h"

#include <algorithm>
#include <cmath>

#include <raymath.h>
#include <rlgl.h>

namespace nanommo {

namespace {

constexpr unsigned int kSamplesPassed = 0x8914;
constexpr unsigned int kResult = 0x8866;
constexpr unsigned int kResultAvailable = 0x8867;

// raylib has no calls for queries.
struct Queries {
  void (*make)(int count, unsigned int* queries) = nullptr;
  void (*free)(int count, const unsigned int* queries) = nullptr;
  void (*begin)(unsigned int target, unsigned int query) = nullptr;
  void (*end)(unsigned int target) = nullptr;
  void (*get)(unsigned int query, unsigned int name,
              unsigned int* value) = nullptr;
};

template <typename Call>
Call Load(const char* name) {
  return reinterpret_cast<Call>(rlGetProcAddress(name));
}

// Null on OpenGL ES, where a query says whether a pixel shows but not how many.
const Queries* Gl() {
  if (rlGetVersion() != RL_OPENGL_33 && rlGetVersion() != RL_OPENGL_43) {
    return nullptr;
  }
  static const Queries kQueries{
      .make = Load<decltype(Queries::make)>("glGenQueries"),
      .free = Load<decltype(Queries::free)>("glDeleteQueries"),
      .begin = Load<decltype(Queries::begin)>("glBeginQuery"),
      .end = Load<decltype(Queries::end)>("glEndQuery"),
      .get = Load<decltype(Queries::get)>("glGetQueryObjectuiv")};
  return &kQueries;
}

Vector3 Ahead(const Camera3D& camera) {
  return Vector3Normalize(Vector3Subtract(camera.target, camera.position));
}

}  // namespace

bool SeesAlike(const Camera3D& one, const Camera3D& other) {
  constexpr float kApart = 1.5f;
  constexpr float kTurned = 6.0f * DEG2RAD;
  constexpr float kZoomed = 2.0f;
  return Vector3Distance(one.position, other.position) < kApart &&
         Vector3Angle(Ahead(one), Ahead(other)) < kTurned &&
         std::abs(one.fovy - other.fovy) < kZoomed &&
         one.projection == other.projection;
}

Glimpse::Glimpse() {
  if (const Queries* gl = Gl()) {
    for (Count& count : counts_) {
      gl->make(1, &count.query);
    }
  }
}

Glimpse::~Glimpse() {
  if (const Queries* gl = Gl()) {
    for (const Count& count : counts_) {
      gl->free(1, &count.query);
    }
  }
}

void Glimpse::Begin(const Camera3D& from) {
  const Queries* gl = Gl();
  if (gl == nullptr) {
    return;
  }
  Read();
  Count& count = counts_[next_];
  if (count.asked) {
    return;
  }
  count.from = from;
  count.pixels = static_cast<float>(
      std::max(rlGetFramebufferWidth() * rlGetFramebufferHeight(), 1));
  gl->begin(kSamplesPassed, count.query);
  counting_ = true;
}

void Glimpse::End() {
  const Queries* gl = Gl();
  if (gl == nullptr || !counting_) {
    return;
  }
  gl->end(kSamplesPassed);
  counts_[next_].asked = true;
  next_ = (next_ + 1) % kBehind;
  counting_ = false;
}

std::optional<float> Glimpse::Share(const Camera3D& camera) const {
  if (!answer_ || !SeesAlike(answer_->from, camera)) {
    return std::nullopt;
  }
  return answer_->share;
}

void Glimpse::Read() {
  const Queries* gl = Gl();
  if (gl == nullptr) {
    return;
  }
  for (std::size_t i = 0; i < kBehind; ++i) {
    Count& count = counts_[(next_ + i) % kBehind];
    if (!count.asked) {
      continue;
    }
    unsigned int value = 0;
    gl->get(count.query, kResultAvailable, &value);
    if (value == 0) {
      return;
    }
    gl->get(count.query, kResult, &value);
    answer_ = {.from = count.from,
               .share = static_cast<float>(value) / count.pixels};
    count.asked = false;
  }
}

}  // namespace nanommo
