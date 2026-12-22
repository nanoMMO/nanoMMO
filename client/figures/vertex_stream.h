#ifndef NANOMMO_CLIENT_FIGURES_VERTEX_STREAM_H_
#define NANOMMO_CLIENT_FIGURES_VERTEX_STREAM_H_

#include <array>
#include <vector>

namespace nanommo {

/// Triangles that are new each frame, for the GPU to draw in one call.
class VertexStream {
 public:
  struct Attribute {
    /// As raylib binds the names of the default shader's.
    int location = 0;
    int size = 3;
    /// RL_FLOAT or RL_UNSIGNED_BYTE, whose bytes are shares from 0 to 1.
    int type = 0;
    int offset = 0;
  };

  VertexStream(int stride, std::vector<Attribute> attributes);
  ~VertexStream();

  VertexStream(const VertexStream&) = delete;
  VertexStream& operator=(const VertexStream&) = delete;

  void Send(const void* corners, int count);

  /// What was sent last, with the shader that's on.
  void Draw() const;

 private:
  /// The GPU still reads the last frames' buffers as the next one is filled.
  static constexpr int kBuffers = 3;

  struct Buffer {
    unsigned int array = 0;
    unsigned int vertices = 0;
    int room = 0;
  };

  void Grow(Buffer& buffer, int count);

  int stride_ = 0;
  std::vector<Attribute> attributes_;
  std::array<Buffer, kBuffers> buffers_;
  int sent_ = 0;
  int count_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_FIGURES_VERTEX_STREAM_H_
