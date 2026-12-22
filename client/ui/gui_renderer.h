#ifndef NANOMMO_CLIENT_UI_GUI_RENDERER_H_
#define NANOMMO_CLIENT_UI_GUI_RENDERER_H_

#include <vector>

#include <imgui.h>

namespace nanommo {

/// Draws what ImGui laid out with one upload a frame. rlImGui's own sends off
/// raylib's batch at each change of texture or clip, and a bag of items had
/// the frame wait for the graphics card dozens of times.
class GuiRenderer {
 public:
  GuiRenderer() = default;
  /// While the window is still open.
  ~GuiRenderer();

  GuiRenderer(const GuiRenderer&) = delete;
  GuiRenderer& operator=(const GuiRenderer&) = delete;

  /// With VtxOffset, for lists of more vertices than an index can count.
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
