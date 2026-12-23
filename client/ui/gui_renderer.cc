#include "client/ui/gui_renderer.h"

#include <imgui_impl_raylib.h>

#include <array>
#include <cstddef>

#include <imgui.h>
#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>

namespace nanommo {

namespace {

constexpr int kStride = static_cast<int>(sizeof(ImDrawVert));

void Clip(const ImDrawCmd& cmd, const ImDrawData& data) {
  ImVec2 scale = data.FramebufferScale;
#if !defined(__APPLE__)
  if (!IsWindowState(FLAG_WINDOW_HIGHDPI)) {
    scale = {1.0f, 1.0f};
  }
#endif
  const ImVec2 min{cmd.ClipRect.x - data.DisplayPos.x,
                   cmd.ClipRect.y - data.DisplayPos.y};
  const ImVec2 max{cmd.ClipRect.z - data.DisplayPos.x,
                   cmd.ClipRect.w - data.DisplayPos.y};
  rlScissor(static_cast<int>(min.x * scale.x),
            static_cast<int>((data.DisplaySize.y - max.y) * scale.y),
            static_cast<int>((max.x - min.x) * scale.x),
            static_cast<int>((max.y - min.y) * scale.y));
}

// Goes through raylib's batch, for draw commands with a custom shader.
void DrawInBatch(const ImDrawList& list, const ImDrawCmd& cmd) {
  rlSetTexture(static_cast<unsigned int>(cmd.GetTexID()));
  rlBegin(RL_TRIANGLES);
  for (unsigned int i = 0; i + 2 < cmd.ElemCount; i += 3) {
    rlCheckRenderBatchLimit(3);
    for (unsigned int k = 0; k < 3; ++k) {
      const auto index = static_cast<int>(cmd.IdxOffset + i + k);
      const ImDrawVert& vertex =
          list.VtxBuffer[static_cast<int>(cmd.VtxOffset) +
                         list.IdxBuffer[index]];
      const ImU32 color = vertex.col;
      rlColor4ub(static_cast<unsigned char>(color >> IM_COL32_R_SHIFT),
                 static_cast<unsigned char>(color >> IM_COL32_G_SHIFT),
                 static_cast<unsigned char>(color >> IM_COL32_B_SHIFT),
                 static_cast<unsigned char>(color >> IM_COL32_A_SHIFT));
      rlTexCoord2f(vertex.uv.x, vertex.uv.y);
      rlVertex2f(vertex.pos.x, vertex.pos.y);
    }
  }
  rlEnd();
  rlSetTexture(0);
  rlDrawRenderBatchActive();
}

}  // namespace

GuiRenderer::~GuiRenderer() {
  if (IsWindowReady()) {
    Release();
    if (array_ != 0) {
      rlUnloadVertexArray(array_);
    }
  }
}

void GuiRenderer::Release() {
  if (vertex_buffer_ != 0) {
    rlUnloadVertexBuffer(vertex_buffer_);
    rlUnloadVertexBuffer(index_buffer_);
  }
  vertex_buffer_ = 0;
  index_buffer_ = 0;
}

void GuiRenderer::Upload(const ImDrawData& data) {
  vertices_.clear();
  indices_.clear();
  for (const ImDrawList* list : data.CmdLists) {
    vertices_.insert(vertices_.end(), list->VtxBuffer.begin(),
                     list->VtxBuffer.end());
    indices_.insert(indices_.end(), list->IdxBuffer.begin(),
                    list->IdxBuffer.end());
  }
  if (array_ == 0) {
    array_ = rlLoadVertexArray();
  }
  rlEnableVertexArray(array_);
  // New buffers each frame. Writing into the previous ones
  // would sync with the GPU.
  Release();
  vertex_buffer_ = rlLoadVertexBuffer(
      vertices_.data(), static_cast<int>(vertices_.size()) * kStride, true);
  index_buffer_ = rlLoadVertexBufferElement(
      indices_.data(), static_cast<int>(indices_.size() * sizeof(ImDrawIdx)),
      true);
}

void GuiRenderer::Bind(int first_vertex) const {
  const int* locations = rlGetShaderLocsDefault();
  const int from = first_vertex * kStride;
  rlEnableVertexArray(array_);
  rlEnableVertexBuffer(vertex_buffer_);
  rlEnableVertexBufferElement(index_buffer_);
  const auto attribute = [&](int which, int count, int type, bool normalized,
                             std::size_t offset) {
    const auto at = static_cast<unsigned int>(locations[which]);
    rlSetVertexAttribute(at, count, type, normalized, kStride,
                         from + static_cast<int>(offset));
    rlEnableVertexAttribute(at);
  };
  attribute(RL_SHADER_LOC_VERTEX_POSITION, 2, RL_FLOAT, false,
            offsetof(ImDrawVert, pos));
  attribute(RL_SHADER_LOC_VERTEX_TEXCOORD01, 2, RL_FLOAT, false,
            offsetof(ImDrawVert, uv));
  attribute(RL_SHADER_LOC_VERTEX_COLOR, 4, RL_UNSIGNED_BYTE, true,
            offsetof(ImDrawVert, col));
}

void GuiRenderer::Draw(ImDrawData& data) {
  // Lets rlImGui update the font texture, which it does while
  // rendering. The draw data is empty.
  ImDrawData textures = data;
  textures.CmdLists.clear();
  ImGui_ImplRaylib_RenderDrawData(&textures);
  if (data.TotalVtxCount == 0) {
    return;
  }

  Upload(data);
  rlDisableBackfaceCulling();
  rlEnableScissorTest();
  const auto start = [] {
    const int* locations = rlGetShaderLocsDefault();
    rlEnableShader(rlGetShaderIdDefault());
    rlSetUniformMatrix(
        locations[RL_SHADER_LOC_MATRIX_MVP],
        MatrixMultiply(rlGetMatrixModelview(), rlGetMatrixProjection()));
    constexpr std::array<float, 4> kWhite = {1.0f, 1.0f, 1.0f, 1.0f};
    rlSetUniform(locations[RL_SHADER_LOC_COLOR_DIFFUSE], kWhite.data(),
                 RL_SHADER_UNIFORM_VEC4, 1);
    constexpr int kSlot = 0;
    rlSetUniform(locations[RL_SHADER_LOC_MAP_DIFFUSE], &kSlot,
                 RL_SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(kSlot);
  };
  int bound = -1;
  int vertices = 0;
  int indices = 0;
  for (const ImDrawList* list : data.CmdLists) {
    // Callbacks come in pairs that begin and end a shader.
    bool batched = false;
    for (const ImDrawCmd& cmd : list->CmdBuffer) {
      if (cmd.UserCallback != nullptr) {
        if (cmd.UserCallback == ImDrawCallback_ResetRenderState) {
          batched = false;
        } else {
          batched = !batched;
          rlDisableVertexArray();
          rlDisableShader();
          cmd.UserCallback(list, &cmd);
          rlDrawRenderBatchActive();
        }
        bound = -1;
        continue;
      }
      if (cmd.ElemCount == 0 || cmd.ClipRect.z <= cmd.ClipRect.x ||
          cmd.ClipRect.w <= cmd.ClipRect.y) {
        continue;
      }
      if (batched) {
        Clip(cmd, data);
        DrawInBatch(*list, cmd);
        bound = -1;
        continue;
      }
      if (bound == -1) {
        start();
      }
      if (const int first = vertices + static_cast<int>(cmd.VtxOffset);
          first != bound) {
        Bind(first);
        bound = first;
      }
      Clip(cmd, data);
      rlEnableTexture(static_cast<unsigned int>(cmd.GetTexID()));
      rlDrawVertexArrayElements(indices + static_cast<int>(cmd.IdxOffset),
                                static_cast<int>(cmd.ElemCount), nullptr);
    }
    vertices += list->VtxBuffer.Size;
    indices += list->IdxBuffer.Size;
  }
  rlDisableTexture();
  rlDisableShader();
  rlDisableVertexArray();
  rlDisableVertexBuffer();
  rlDisableVertexBufferElement();
  rlDisableScissorTest();
  rlEnableBackfaceCulling();
}

}  // namespace nanommo
