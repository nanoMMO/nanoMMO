#include "client/figures/vertex_stream.h"

#include <algorithm>
#include <utility>
#include <vector>

#include <raylib.h>
#include <rlgl.h>

namespace nanommo {

VertexStream::VertexStream(int stride, std::vector<Attribute> attributes)
    : stride_(stride), attributes_(std::move(attributes)) {}

VertexStream::~VertexStream() {
  for (const Buffer& buffer : buffers_) {
    if (buffer.array != 0) {
      rlUnloadVertexArray(buffer.array);
      rlUnloadVertexBuffer(buffer.vertices);
    }
  }
}

void VertexStream::Grow(Buffer& buffer, int count) {
  constexpr int kLeast = 3 * 1024;
  if (buffer.array != 0) {
    rlUnloadVertexArray(buffer.array);
    rlUnloadVertexBuffer(buffer.vertices);
  }
  buffer.room = std::max(count + count / 2, kLeast);
  buffer.array = rlLoadVertexArray();
  rlEnableVertexArray(buffer.array);
  buffer.vertices = rlLoadVertexBuffer(nullptr, buffer.room * stride_, true);
  for (const Attribute& attribute : attributes_) {
    rlSetVertexAttribute(attribute.location, attribute.size, attribute.type,
                         attribute.type == RL_UNSIGNED_BYTE, stride_,
                         attribute.offset);
    rlEnableVertexAttribute(attribute.location);
  }
  rlDisableVertexArray();
}

void VertexStream::Send(const void* corners, int count) {
  count_ = count;
  if (count == 0) {
    return;
  }
  sent_ = (sent_ + 1) % kBuffers;
  Buffer& buffer = buffers_[sent_];
  if (count > buffer.room) {
    Grow(buffer, count);
  }
  rlUpdateVertexBuffer(buffer.vertices, corners, count * stride_, 0);
}

void VertexStream::Draw() const {
  if (count_ == 0) {
    return;
  }
  rlEnableVertexArray(buffers_[sent_].array);
  rlDrawVertexArray(0, count_);
  rlDisableVertexArray();
}

}  // namespace nanommo
