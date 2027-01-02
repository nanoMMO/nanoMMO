#ifndef NANOMMO_CLIENT_UI_POP_MENU_H_
#define NANOMMO_CLIENT_UI_POP_MENU_H_

#include <string>
#include <string_view>

#include <imgui.h>

namespace nanommo {

/// A short menu on a slab of wood at the pointer, for what a click on a name, a
/// person or an item offers. ImGui::OpenPopup() with the id opens it, and a
/// click beside it or on a line closes it.
class PopMenu {
 public:
  explicit PopMenu(const char* id);
  ~PopMenu();

  PopMenu(const PopMenu&) = delete;
  PopMenu& operator=(const PopMenu&) = delete;

  explicit operator bool() const { return open_; }

  void Title(const std::string& title, const std::string& under = "");

  /// True once it's clicked. `icon` is a name for looks::IconNamed(), or empty.
  bool Line(std::string_view icon, const char* text, bool enabled = true);

 private:
  bool open_ = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_POP_MENU_H_
