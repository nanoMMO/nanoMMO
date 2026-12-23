#ifndef NANOMMO_CLIENT_SOUND_TAKES_H_
#define NANOMMO_CLIENT_SOUND_TAKES_H_

#include <condition_variable>  // NOLINT(build/c++11)
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>   // NOLINT(build/c++11)
#include <thread>  // NOLINT(build/c++11)
#include <tuple>
#include <vector>

#include "client/sound/synth.h"

namespace nanommo {

/// 16 bit PCM at kRate, for half the memory of float.
struct Pcm {
  /// 1, or 2 for interleaved stereo.
  std::size_t channels = 1;
  std::vector<int16_t> samples;

  std::size_t frames() const { return samples.size() / channels; }
};

using Take = std::shared_ptr<const Pcm>;

/// Mono if the right channel is empty.
Take Pack(const Stereo& sound);

/// Cache of synthesized takes, rendered on demand. A worker thread renders
/// them, or Work() where threads are missing (Emscripten).
///
///   Want(key, make) --> jobs_ --worker or Work()--> sets_[key] --Next()-->
///   mixer
class Takes {
 public:
  /// Kind of sound and up to three parameters.
  using Key = std::tuple<int, uint32_t, uint32_t, uint32_t>;
  using Make = std::function<Stereo(uint32_t seed)>;

  enum class On { kThread, kWork };
  explicit Takes(On on);
  ~Takes();

  Takes(const Takes&) = delete;
  Takes& operator=(const Takes&) = delete;

  /// Queues `count` takes. A known key is ignored.
  void Want(const Key& key, int count, const Make& make);

  /// A finished take, different from the previous one if possible. nullptr if
  /// none is ready.
  Take Next(const Key& key);

  /// As Next(), but renders a take synchronously if none is ready.
  Take Now(const Key& key);

  /// Renders queued takes for about `seconds`. No-op with a worker thread.
  void Work(float seconds);

  /// Blocks until the queue is empty.
  void Finish();

  /// Number and size of the finished takes.
  int made() const;
  std::size_t bytes() const;

 private:
  struct Set {
    Make make;
    uint32_t seed = 0;
    std::vector<Take> takes;
    int last = -1;
  };
  struct Job {
    Key key;
    std::size_t at = 0;
  };

  bool RunOne(std::unique_lock<std::mutex>& lock);
  static Take Pick(Set& set, uint32_t roll);

  mutable std::mutex mutex_;
  std::condition_variable changed_;
  std::map<Key, Set> sets_;
  std::deque<Job> jobs_;
  int running_ = 0;
  bool stop_ = false;
  uint32_t rolls_ = 0;
  std::thread thread_;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_SOUND_TAKES_H_
