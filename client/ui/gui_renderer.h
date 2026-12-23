#ifndef NANOMMO_CLIENT_UI_GUI_RENDERER_H_
#define NANOMMO_CLIENT_UI_GUI_RENDERER_H_

#include <vector>

#include <imgui.h>

namespace nanommo {

/// ImGui renderer with one buffer upload per frame. rlImGui flushes raylib's
/// batch on each texture or clip change, and a full bag stalled on the GPU
/// dozens of times per frame.
class GuiRenderer {
 public:
  GuiRenderer() = default;
  /// Must run while the window is open.
  ~GuiRenderer();

  GuiRenderer(const GuiRenderer&) = delete;
  GuiRenderer& operator=(const GuiRenderer&) = delete;

  /// VtxOffset allows draw lists above 65535 vertices.
  static constexpr ImGuiBackendFlags kBackendFlags =
      ImGuiBackendFlags_RendererHasVtxOffset;

  void Draw(ImDrawData& data);

 private:
  void Upload(const ImDrawData& data);
  void Bind(int first_vertex) const;
  void Release();

  std::vector<ImDrawVert> vertices_;
  std::vector<ImDrawIdx> indices_;
  unsigned int array_ = 0;
  unsigned int vertex_buffer_ = 0;
  unsigned int index_buffer_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_GUI_RENDERER_H_
