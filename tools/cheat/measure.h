#ifndef NANOMMO_TOOLS_CHEAT_MEASURE_H_
#define NANOMMO_TOOLS_CHEAT_MEASURE_H_

#include <cstdint>
#include <deque>

namespace nanommo {

/// How fast the server moves a player, from where its worlds put them.
class Speedometer {
 public:
  /// `sent` is in seconds on the server's clock, and older worlds are left out.
  void Add(double sent, float x, float z);

  /// Along its way over the last second, or 0 before two worlds.
  float MetresASecond() const;

 private:
  struct Place {
    double sent = 0.0;
    float x = 0.0f;
    float z = 0.0f;
  };
  std::deque<Place> places_;
};

/// The hits a player lands, from the server's events.
class Hits {
 public:
  /// `at` is in seconds on our clock.
  void Add(double at, uint32_t amount);

  /// Over the last five seconds.
  float PerSecond(double now) const;
  float DamagePerSecond(double now) const;

 private:
  struct Hit {
    double at = 0.0;
    uint32_t amount = 0;
  };
  std::deque<Hit> hits_;
};

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_CHEAT_MEASURE_H_
