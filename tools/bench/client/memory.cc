#include "tools/bench/client/memory.h"

#if defined(__APPLE__)
#include <malloc/malloc.h>
#elif defined(__GLIBC__)
#include <malloc.h>
#endif

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <initializer_list>
#include <thread>

#include <raylib.h>
#include <rlgl.h>

namespace nanommo {

namespace {

// OpenGL's numbers, which rlgl.h keeps to itself.
constexpr unsigned int kTexture2D = 0x0DE1;
constexpr unsigned int kTextureBinding = 0x8069;
constexpr unsigned int kTextureWidth = 0x1000;
constexpr unsigned int kTextureHeight = 0x1001;
constexpr unsigned int kCopyReadBuffer = 0x8F36;
constexpr unsigned int kBufferSize = 0x8764;
constexpr unsigned int kRenderbuffer = 0x8D41;
constexpr unsigned int kRenderbufferWidth = 0x8D42;
constexpr unsigned int kRenderbufferHeight = 0x8D43;

// Objects have the numbers from 1 on, with gaps where some were deleted.
constexpr unsigned int kMost = 1u << 16;

using Name = auto(unsigned int) -> unsigned char;
using Bind = auto(unsigned int, unsigned int) -> void;
using Read = auto(unsigned int, unsigned int, int*) -> void;
using ReadLevel = auto(unsigned int, int, unsigned int, int*) -> void;

template <typename Function>
Function* Gl(const char* name) {
  return reinterpret_cast<Function*>(rlGetProcAddress(name));
}

std::size_t BufferBytes() {
  static Name* const is_buffer = Gl<Name>("glIsBuffer");
  static Bind* const bind = Gl<Bind>("glBindBuffer");
  static Read* const read = Gl<Read>("glGetBufferParameteriv");
  std::size_t bytes = 0;
  for (unsigned int id = 1; id < kMost; ++id) {
    if (is_buffer(id) != 0) {
      int size = 0;
      bind(kCopyReadBuffer, id);
      read(kCopyReadBuffer, kBufferSize, &size);
      bytes += static_cast<std::size_t>(size);
    }
  }
  bind(kCopyReadBuffer, 0);
  return bytes;
}

std::size_t TextureBytes() {
  static Name* const is_texture = Gl<Name>("glIsTexture");
  static Bind* const bind = Gl<Bind>("glBindTexture");
  static ReadLevel* const read = Gl<ReadLevel>("glGetTexLevelParameteriv");
  static auto* const get = Gl<void(unsigned int, int*)>("glGetIntegerv");
  constexpr int kLevels = 14;
  int bound = 0;
  get(kTextureBinding, &bound);
  std::size_t bytes = 0;
  for (unsigned int id = 1; id < kMost; ++id) {
    if (is_texture(id) == 0) {
      continue;
    }
    bind(kTexture2D, id);
    for (int level = 0; level < kLevels; ++level) {
      const auto value = [level](unsigned int what) {
        int found = 0;
        read(kTexture2D, level, what, &found);
        return static_cast<std::size_t>(found);
      };
      const std::size_t pixels = value(kTextureWidth) * value(kTextureHeight);
      if (pixels == 0) {
        break;
      }
      std::size_t bits = 0;
      // Red, green, blue, alpha, depth and stencil.
      for (const unsigned int part :
           {0x805Cu, 0x805Du, 0x805Eu, 0x805Fu, 0x884Au, 0x88F1u}) {
        bits += value(part);
      }
      bytes += pixels * bits / 8;
    }
  }
  bind(kTexture2D, static_cast<unsigned int>(bound));
  return bytes;
}

std::size_t RenderbufferBytes() {
  static Name* const is_renderbuffer = Gl<Name>("glIsRenderbuffer");
  static Bind* const bind = Gl<Bind>("glBindRenderbuffer");
  static Read* const read = Gl<Read>("glGetRenderbufferParameteriv");
  std::size_t bytes = 0;
  for (unsigned int id = 1; id < kMost; ++id) {
    if (is_renderbuffer(id) == 0) {
      continue;
    }
    bind(kRenderbuffer, id);
    const auto value = [](unsigned int what) {
      int found = 0;
      read(kRenderbuffer, what, &found);
      return static_cast<std::size_t>(found);
    };
    std::size_t bits = 0;
    for (unsigned int part = 0x8D50; part <= 0x8D55; ++part) {
      bits += value(part);
    }
    bytes += value(kRenderbufferWidth) * value(kRenderbufferHeight) * bits / 8;
  }
  bind(kRenderbuffer, 0);
  return bytes;
}

}  // namespace

std::size_t HeapBytes() {
#if defined(__APPLE__)
  malloc_statistics_t zones{};
  malloc_zone_statistics(nullptr, &zones);
  return zones.size_in_use;
#elif defined(__GLIBC__)
  const struct mallinfo2 heap = mallinfo2();
  return heap.uordblks + heap.hblkhd;
#else
  return 0;
#endif
}

GpuBytes GpuBytesInUse() {
  rlDrawRenderBatchActive();
  return {.buffers = BufferBytes(),
          .textures = TextureBytes() + RenderbufferBytes()};
}

void FinishGpu() {
  static auto* const finish = Gl<void()>("glFinish");
  rlDrawRenderBatchActive();
  finish();
}

HeapPeak::HeapPeak() : highest_(HeapBytes()) {
  reader_ = std::thread([this] {
    while (!done_) {
      highest_ = std::max(highest_.load(), HeapBytes());
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
  });
}

HeapPeak::~HeapPeak() {
  done_ = true;
  reader_.join();
}

}  // namespace nanommo
