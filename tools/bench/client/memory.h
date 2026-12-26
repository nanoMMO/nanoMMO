#ifndef NANOMMO_TOOLS_BENCH_CLIENT_MEMORY_H_
#define NANOMMO_TOOLS_BENCH_CLIENT_MEMORY_H_

#include <atomic>
#include <cstddef>
#include <thread>

namespace nanommo {

/// Bytes of the process from malloc(), or 0 on a platform that doesn't count
/// them.
std::size_t HeapBytes();

struct GpuBytes {
  std::size_t buffers = 0;
  std::size_t textures = 0;

  std::size_t sum() const { return buffers + textures; }
};

/// Sum of the sizes of all buffers, textures and renderbuffers of the OpenGL
/// context, without what the driver adds to them.
GpuBytes GpuBytesInUse();

/// Waits for the GPU to finish what it was sent.
void FinishGpu();

/// Highest HeapBytes() since its construction, read by a thread each
/// millisecond.
class HeapPeak {
 public:
  HeapPeak();
  ~HeapPeak();

  HeapPeak(const HeapPeak&) = delete;
  HeapPeak& operator=(const HeapPeak&) = delete;

  std::size_t bytes() const { return highest_; }

 private:
  std::atomic<std::size_t> highest_;
  std::atomic<bool> done_ = false;
  std::thread reader_;
};

}  // namespace nanommo

#endif  // NANOMMO_TOOLS_BENCH_CLIENT_MEMORY_H_
