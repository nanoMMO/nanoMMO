#include "client/ports/android/keyboard.h"

#include <cstdint>
#include <string>
#include <utility>

#include <android/input.h>
#include <android/keycodes.h>
#include <android_native_app_glue.h>
#include <jni.h>

#include "client/ports/android/activity.h"

namespace nanommo::android {

namespace {

// From android.view.KeyCharacterMap.
constexpr jint kVirtualKeyboard = -1;
constexpr jint kCombiningAccent = INT32_MIN;

bool typing = false;
std::u32string typed;
bool cancelled = false;
bool back = false;
// raylib's input handler, called by OnInput().
int32_t (*raylibs)(android_app*, AInputEvent*) = nullptr;

// Code point of a key, 0 if none. The NDK has no API for this, so call
// KeyCharacterMap.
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
  // Dead key. Composition isn't supported.
  if (java.Threw() || (character & kCombiningAccent) != 0) {
    return 0;
  }
  return static_cast<char32_t>(character);
}

int32_t OnInput(android_app* app, AInputEvent* event) {
  if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_KEY) {
    // raylib reports a cancelled touch as a lifted finger.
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
  // The system handles the volume keys.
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

// getSystemService(Context.INPUT_METHOD_SERVICE)
jobject Keyboards(const Java& java) {
  return java->CallObjectMethod(
      Activity(),
      java.Method(Activity(), "getSystemService",
                  "(Ljava/lang/String;)Ljava/lang/Object;"),
      java->NewStringUTF("input_method"));
}

// raylib installs its handler when the window opens.
void Listen() {
  if (raylibs == nullptr) {
    raylibs = App()->onInputEvent;
    App()->onInputEvent = OnInput;
  }
}

}  // namespace

// ANativeActivity_showSoftInput fails if its view doesn't have the focus.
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
