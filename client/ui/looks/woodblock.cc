#include "client/ui/looks/woodblock.h"

#include <imgui.h>
#include <raylib.h>
#include <rlgl.h>

#include "client/render/targets.h"
#include "client/ui/looks/parts.h"
#include "common/terrain/terrain.h"

namespace nanommo::looks {

namespace {

// Vertices. Leaves room for one more shape within 16 bit indices.
constexpr int kFull = 40000;

}  // namespace

Woodblock::Woodblock(Place middle, float half, float pixels_a_meter, bool solid)
    : middle_(middle),
      half_(half),
      scale_(pixels_a_meter),
      list_(ImGui::GetDrawListSharedData()) {
  const int size = static_cast<int>(2.0f * half * scale_);
  sheet_ = LoadPicture(size, size);
  BeginTextureMode(sheet_);
  ClearBackground(GetColor(solid ? 0xE5D6B5FF : 0xE5D6B500));
  rlDisableBackfaceCulling();
  if (solid) {
    // Keeps alpha at 1, which antialiased edges would lower.
    rlColorMask(true, true, true, false);
  }
  Clean();
}

RenderTexture2D Woodblock::Finish() {
  Print();
  rlColorMask(true, true, true, true);
  rlEnableBackfaceCulling();
  EndTextureMode();
  GenTextureMipmaps(&sheet_.texture);
  SetTextureFilter(sheet_.texture, TEXTURE_FILTER_TRILINEAR);
  SetTextureWrap(sheet_.texture, TEXTURE_WRAP_CLAMP);
  return sheet_;
}

ImDrawList* Woodblock::list() {
  if (list_.VtxBuffer.Size > kFull) {
    Print();
  }
  return &list_;
}

void Woodblock::Print() {
  const float tall = 2.0f * half_ * scale_;
  rlSetTexture(0);
  rlBegin(RL_TRIANGLES);
  for (int i = 0; i + 2 < list_.IdxBuffer.Size; i += 3) {
    rlCheckRenderBatchLimit(3);
    for (int k = 0; k < 3; ++k) {
      const ImDrawVert& vertex = list_.VtxBuffer[list_.IdxBuffer[i + k]];
      const ImU32 color = vertex.col;
      rlColor4ub(static_cast<unsigned char>(color >> IM_COL32_R_SHIFT),
                 static_cast<unsigned char>(color >> IM_COL32_G_SHIFT),
                 static_cast<unsigned char>(color >> IM_COL32_B_SHIFT),
                 static_cast<unsigned char>(color >> IM_COL32_A_SHIFT));
      rlVertex2f(vertex.pos.x, tall - vertex.pos.y);
    }
  }
  rlEnd();
  rlDrawRenderBatchActive();
  Clean();
}

void Woodblock::Clean() {
  list_._ResetForNewFrame();
  // ImGui sets it for its windows alone. Without it, edges aren't antialiased.
  list_._SetPixelDensity(1.0f);
  list_.Flags |= ImDrawListFlags_AntiAliasedFill;
  list_.PushTexture(ImGui::GetIO().Fonts->TexRef);
  list_.PushClipRect({-1e6f, -1e6f}, {1e6f, 1e6f});
}

}  // namespace nanommo::looks
