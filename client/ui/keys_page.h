#ifndef NANOMMO_CLIENT_UI_KEYS_PAGE_H_
#define NANOMMO_CLIENT_UI_KEYS_PAGE_H_

#include <optional>

#include <imgui.h>

#include "client/platform/key_table.h"

namespace nanommo {

/// The list of keys and gestures on the Controls page.
///
/// ```
///   click a row --> "Press a key" --+--> a key       KeyTable::Give()
///                       ^           +--> Escape      as before
///                       |           +--> a click     as before
///                       +-- a key that KeyTable::MayHave() refuses
/// ```
class KeysPage {
 public:
  /// Returns the bottom of the list.
  float Build(ImVec2 at, float wide, bool small, KeyTable& keys);

 private:
  /// Of the last Build().
  void Listen(KeyTable& keys);

  /// The action that waits for a key, while each frame builds the page.
  std::optional<Action> waits_;
  int built_ = 0;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_KEYS_PAGE_H_
