#ifndef NANOMMO_CLIENT_PLATFORM_PAGE_KEYS_H_
#define NANOMMO_CLIENT_PLATFORM_PAGE_KEYS_H_

#include <string>

#include <imgui.h>

namespace nanommo {

/// Modifier keys as they are held, by their physical names. Cmd is super.
struct Modifiers {
  bool ctrl = false;
  bool shift = false;
  bool alt = false;
  bool super = false;
};

/// Presses the paste shortcut in the focused text field, then restores the held
/// modifiers. ImGui reads the text from the clipboard callback.
void PressPaste(ImGuiIO& io, const Modifiers& held);

/// Keyboard shortcuts and the clipboard in a browser. No-op elsewhere, where
/// raylib and ImGui handle both.
///
/// ```
///   keydown --> library_nanommo.js --> GLFW --> raylib --> ImGui
///   Cmd+V   --> browser --> paste event --> Read() --> PressPaste() --> ImGui
///   Cmd+C   --> ImGui --> clipboard callback --> navigator.clipboard
///   input method, dead key --> <input> at the cursor --> Read() --> ImGui
/// ```
///
/// raylib reads the clipboard with a wait, which stops the page in a callback
/// (ASYNCIFY_IGNORE_INDIRECT) and asks for a permission. A paste event has the
/// text without either.
class PageKeys {
 public:
  /// Sets the callbacks of the current ImGui context, which point to this.
  PageKeys();

  PageKeys(const PageKeys&) = delete;
  PageKeys& operator=(const PageKeys&) = delete;

  /// Once per frame, before ImGui's frame.
  void Read();

 private:
#ifdef __EMSCRIPTEN__
  std::string pasted_;
#endif
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_PLATFORM_PAGE_KEYS_H_
