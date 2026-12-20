#include "client/ports/android/intent.h"

#include <jni.h>

#include <optional>
#include <string>

#include "client/ports/android/activity.h"

namespace nanommo::android {

namespace {

// The activity's getIntent().
jobject Intent(const Java& java) {
  return java.Get(Activity(), "getIntent", "()Landroid/content/Intent;");
}

}  // namespace

std::optional<std::string> StringExtra(const char* name) {
  const Java java;
  const jobject intent = Intent(java);
  const auto extra = static_cast<jstring>(java->CallObjectMethod(
      intent,
      java.Method(intent, "getStringExtra",
                  "(Ljava/lang/String;)Ljava/lang/String;"),
      java->NewStringUTF(name)));
  if (java.Threw() || extra == nullptr) {
    return std::nullopt;
  }
  const char* characters = java->GetStringUTFChars(extra, nullptr);
  std::string value = characters;
  java->ReleaseStringUTFChars(extra, characters);
  return value;
}

bool BooleanExtra(const char* name) {
  const Java java;
  const jobject intent = Intent(java);
  const jboolean extra = java->CallBooleanMethod(
      intent, java.Method(intent, "getBooleanExtra", "(Ljava/lang/String;Z)Z"),
      java->NewStringUTF(name), JNI_FALSE);
  return !java.Threw() && extra == JNI_TRUE;
}

}  // namespace nanommo::android
