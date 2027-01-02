#ifndef NANOMMO_CLIENT_UI_SHELF_H_
#define NANOMMO_CLIENT_UI_SHELF_H_

#include <string>

#include <imgui.h>

namespace nanommo {

/// Width of a panel with a Shelf of up to `most` rows in it.
float ShelfWidth(int most);

/// Rows of what a merchant sells or a trainer teaches, in two columns from six
/// on. The rows scroll in a child window, below the title of the panel.
class Shelf {
 public:
  /// `lines` of facts under a name leave room before the next row. The size is
  /// that for `most` rows if they are more, which keeps a panel as large while
  /// its tabs change.
  explicit Shelf(int count, int lines = 2, int most = 0);
  Shelf(const Shelf&) = delete;
  Shelf& operator=(const Shelf&) = delete;
  ~Shelf();

  /// Moves on to the next row. Returns the corner of its picture.
  ImVec2 Next();
  static float picture();

  /// Name and a line under it, beside the picture. The line begins with what
  /// the player has of it, in a lighter color, if `has` isn't empty.
  void Describe(const std::string& name, const std::string& facts,
                const std::string& has = {}) const;
  /// Text over the button, which moves down for it.
  void Price(const std::string& text, ImU32 color);
  bool Button(const char* label, bool enabled) const;
  /// Gray text in place of the button.
  void Note(const std::string& text) const;

 private:
  const int columns_;
  const float row_;
  int next_ = 0;
  ImVec2 origin_ = {};
  ImVec2 at_ = {};
  float under_price_ = 0.0f;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_SHELF_H_
