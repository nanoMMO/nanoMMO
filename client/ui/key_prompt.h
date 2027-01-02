#ifndef NANOMMO_CLIENT_UI_KEY_PROMPT_H_
#define NANOMMO_CLIENT_UI_KEY_PROMPT_H_

#include <string>

#include <raylib.h>

namespace nanommo {

/// What the key of Action::kUse does here, such as "Pick up" and "Bone". A
/// panel without the key on a touch screen. The lower edge is at `under`. True
/// when it is clicked or tapped. `id` names the window.
bool DrawKeyPrompt(const char* id, const std::string& verb,
                   const std::string& what, Vector2 under, bool touch);

/// A main button that Action::kUse presses too, as the caller has to check. The
/// key is on the corner, except on a touch screen. True when it was clicked.
bool KeyedButton(const char* label, bool touch, float width = 0.0f);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_KEY_PROMPT_H_
