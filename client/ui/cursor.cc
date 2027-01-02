#include "client/ui/cursor.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

#include <imgui.h>
#include <raylib.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#elif !defined(__ANDROID__)
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
#endif

#include "client/platform/device.h"
#include "client/ui/looks/pointers.h"

#ifdef __EMSCRIPTEN__
// Sets a value for browsers without image-set first, which ignore the second.
EM_JS(void, nanommo_show_pointer,
      (int key, const unsigned char* rgba, int side, int x, int y, int points),
      {
        const shown = Module.nanommoPointers || {};
        Module.nanommoPointers = shown;
        if (rgba) {
          const drawn = document.createElement("canvas");
          drawn.width = drawn.height = side;
          const pixels =
              new Uint8ClampedArray(HEAPU8.slice(rgba, rgba + side * side * 4));
          drawn.getContext("2d").putImageData(new ImageData(pixels, side, side),
                                              0, 0);
          const small = document.createElement("canvas");
          small.width = small.height = points;
          small.getContext("2d").drawImage(drawn, 0, 0, points, points);
          const scale = side / points;
          const at =
              Math.floor(x / scale) + " " + Math.floor(y / scale) + ", auto";
          shown[key] = [
            "url(" + small.toDataURL() + ") " + at,
            "image-set(url(" + drawn.toDataURL() + ") " + scale + "x) " +
            at
          ];
        }
        for (const value of shown[key]) {
          Module.canvas.style.cursor = value;
        }
      });
#endif

namespace nanommo {

namespace {

using looks::Pointer;

Pointer GuiPointer() {
  switch (ImGui::GetMouseCursor()) {
    case ImGuiMouseCursor_TextInput:
      return Pointer::kBeam;
    case ImGuiMouseCursor_Hand:
      return Pointer::kHand;
    case ImGuiMouseCursor_ResizeAll:
      return Pointer::kMove;
    case ImGuiMouseCursor_ResizeEW:
      return Pointer::kStretchEW;
    case ImGuiMouseCursor_ResizeNS:
      return Pointer::kStretchNS;
    case ImGuiMouseCursor_ResizeNESW:
      return Pointer::kStretchNESW;
    case ImGuiMouseCursor_ResizeNWSE:
      return Pointer::kStretchNWSE;
    case ImGuiMouseCursor_NotAllowed:
      return Pointer::kForbidden;
    default:
      return Pointer::kArrow;
  }
}

Pointer WorldPointer(Pointing pointing) {
  switch (pointing) {
    case Pointing::kNpc:
      return Pointer::kTalk;
    case Pointing::kMonster:
      return Pointer::kSword;
    case Pointing::kItem:
    case Pointing::kGate:
    case Pointing::kTerminal:
    case Pointing::kNode:
      return Pointer::kHand;
    case Pointing::kNothing:
      break;
  }
  return Pointer::kArrow;
}

int PixelsPerSide() {
#if defined(__EMSCRIPTEN__) || defined(__APPLE__)
  // A browser scales the picture down, and raylib-cursor-points.patch has
  // GLFW draw two pixels to a point.
  return 2 * looks::kPointerSize;
#else
  return static_cast<int>(
      std::lround(looks::kPointerSize * GetWindowScaleDPI().x));
#endif
}

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
/// GLFW destroys the cursors when it closes.
GLFWcursor* Loaded(Pointer pointer, int side) {
  looks::PointerPicture picture = looks::DrawPointer(pointer, side);
  const GLFWimage image{
      .width = side, .height = side, .pixels = picture.rgba.data()};
  return glfwCreateCursor(&image, picture.hot_x, picture.hot_y);
}
#endif

}  // namespace

void Cursor::Show(Pointer pointer) {
  const auto key = static_cast<std::size_t>(pointer);
#ifdef __EMSCRIPTEN__
  if (!made_.at(key)) {
    made_.at(key) = true;
    const looks::PointerPicture picture = looks::DrawPointer(pointer, side_);
    nanommo_show_pointer(static_cast<int>(key), picture.rgba.data(), side_,
                         picture.hot_x, picture.hot_y, looks::kPointerSize);
    return;
  }
  nanommo_show_pointer(static_cast<int>(key), nullptr, 0, 0, 0, 0);
#elif !defined(__ANDROID__)
  if (made_.at(key) == nullptr) {
    made_.at(key) = Loaded(pointer, side_);
  }
  glfwSetCursor(glfwGetCurrentContext(), made_.at(key));
#endif
}

void Cursor::Forget() {
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__)
  for (GLFWcursor* made : made_) {
    if (made != nullptr) {
      glfwDestroyCursor(made);
    }
  }
#endif
  made_.fill({});
  shown_.reset();
}

void Cursor::Update(Pointing pointing) {
  if (TouchScreen()) {
    return;
  }
  const Pointer pointer =
      ImGui::GetIO().WantCaptureMouse ? GuiPointer() : WorldPointer(pointing);
  const int side = PixelsPerSide();
  if (side != side_) {
    Forget();
    side_ = side;
  }
  // Skip redundant calls, since each one goes to the window system.
  if (pointer != shown_) {
    Show(pointer);
    shown_ = pointer;
  }
}

}  // namespace nanommo
