#ifndef NANOMMO_CLIENT_UI_KEY_PROMPT_H_
#define NANOMMO_CLIENT_UI_KEY_PROMPT_H_

#include <string>

#include <raylib.h>

namespace nanommo {

/// What the F key does here, such as "Pick up" and "Bone". A panel without the
/// key on a touch screen. The lower edge is at `under`. True when it is clicked
/// or tapped. `id` names its window.
bool DrawKeyPrompt(const char* id, const std::string& verb,
                   const std::string& what, Vector2 under, bool touch);

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_UI_KEY_PROMPT_H_
