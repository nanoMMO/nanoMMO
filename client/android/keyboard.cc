#include "client/android/keyboard.h"

#include <android/input.h>
#include <android/keycodes.h>
#include <android_native_app_glue.h>
#include <jni.h>

#include <cstdint>
#include <string>
#include <utility>

#include "client/android/activity.h"

namespace nanommo::android {

namespace {

// Android's own, KeyCharacterMap.VIRTUAL_KEYBOARD and
// KeyCharacterMap.COMBINING_ACCENT.
constexpr jint kVirtualKeyboard = -1;
constexpr jint kCombiningAccent = INT32_MIN;

bool typing = false;
std::u32string typed;
bool cancelled = false;
bool back = false;
// raylib's handler, which ours stands in front of.
int32_t (*raylibs)(android_app*, AInputEvent*) = nullptr;

// The character a key types, with Shift and the rest as they're held, or 0
// for a key that types none. Java's KeyCharacterMap is asked, since the NDK
// leaves this to Java, with the keyboard's own map first and then the one
// that all Androids have.
char32_t Character(int32_t device, int32_t key, int32_t meta) {
  const Java java;
  const jclass maps = java->FindClass("android/view/KeyCharacterMap");
  const jmethodID load = java->GetStaticMethodID(
      maps, "load", "(I)Landroid/view/KeyCharacterMap;");
  jobject map = java->CallStaticObjectMethod(maps, load, device);
  if (java.Threw() || map == nullptr) {
    map = java->CallStaticObjectMethod(maps, load, kVirtualKeyboard);
    if (java.Threw() || map == nullptr) {
      return 0;
    }
  }
  const jint character =
      java->CallIntMethod(map, java.Method(map, "get", "(II)I"), key, meta);
  // An accent that waits for its letter isn't a character yet.
  if (java.Threw() || (character & kCombiningAccent) != 0) {
    return 0;
  }
  return static_cast<char32_t>(character);
}

int32_t OnInput(android_app* app, AInputEvent* event) {
  if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_KEY) {
    // Android cancels the fingers it takes for a gesture of its own, which
    // raylib counts as their lifting.
    cancelled = cancelled ||
                (AInputEvent_getType(event) == AINPUT_EVENT_TYPE_MOTION &&
                 (AMotionEvent_getAction(event) & AMOTION_EVENT_ACTION_MASK) ==
                     AMOTION_EVENT_ACTION_CANCEL);
    return raylibs(app, event);
  }
  const int32_t key = AKeyEvent_getKeyCode(event);
  if (!typing) {
    back = back || (key == AKEYCODE_BACK &&
                    AKeyEvent_getAction(event) == AKEY_EVENT_ACTION_DOWN);
    return raylibs(app, event);
  }
  // The volume is the phone's.
  if (key == AKEYCODE_VOLUME_UP || key == AKEYCODE_VOLUME_DOWN ||
      key == AKEYCODE_VOLUME_MUTE) {
    return 0;
  }
  if (AKeyEvent_getAction(event) != AKEY_EVENT_ACTION_DOWN) {
    return 1;
  }
  switch (key) {
    case AKEYCODE_DEL:
      typed += U'\b';
      break;
    case AKEYCODE_ENTER:
    case AKEYCODE_NUMPAD_ENTER:
      typed += U'\n';
      break;
    case AKEYCODE_BACK:
    case AKEYCODE_ESCAPE:
      typed += U'\x1b';
      break;
    default:
      if (const char32_t character =
              Character(AInputEvent_getDeviceId(event), key,
                        AKeyEvent_getMetaState(event))) {
        typed += character;
      }
  }
  return 1;
}

// The activity's getSystemService(Context.INPUT_METHOD_SERVICE).
jobject Keyboards(const Java& java) {
  return java->CallObjectMethod(
      Activity(),
      java.Method(Activity(), "getSystemService",
                  "(Ljava/lang/String;)Ljava/lang/Object;"),
      java->NewStringUTF("input_method"));
}

// Puts our handler in front of raylib's, which the window set as it opened.
void Listen() {
  if (raylibs == nullptr) {
    raylibs = App()->onInputEvent;
    App()->onInputEvent = OnInput;
  }
}

}  // namespace

// The NDK's own ANativeActivity_showSoftInput asks for the keyboard on the
// activity's content view, which Android turns down, as the view that has the
// window's focus is the window's top one. Java's InputMethodManager is asked
// in its place, with that view.
void ShowKeyboard() {
  const Java java;
  const jobject manager = Keyboards(java);
  java->CallBooleanMethod(
      manager, java.Method(manager, "showSoftInput", "(Landroid/view/View;I)Z"),
      java.WindowsView(), 0);
  java.Threw();
}

void HideKeyboard() {
  const Java java;
  const jobject manager = Keyboards(java);
  java->CallBooleanMethod(
      manager,
      java.Method(manager, "hideSoftInputFromWindow",
                  "(Landroid/os/IBinder;I)Z"),
      java.Get(java.WindowsView(), "getWindowToken", "()Landroid/os/IBinder;"),
      0);
  java.Threw();
}

void TypeWithKeys(bool now) {
  Listen();
  typing = now;
}

std::u32string TakeTyped() { return std::exchange(typed, {}); }

bool TakeCancelled() {
  Listen();
  return std::exchange(cancelled, false);
}

bool TakeBack() {
  Listen();
  return std::exchange(back, false);
}

}  // namespace nanommo::android
