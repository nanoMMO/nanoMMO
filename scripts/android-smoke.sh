#!/bin/sh
# Manual smoke test. Installs the APK and takes screenshots offline and at the login screen.
# cmake --build --preset android && scripts/android-smoke.sh [folder] [host]
set -eu

cd "$(dirname "$0")/.."
out=${1:-build-android/smoke}
host=${2:-10.0.2.2}
apk=build-android/bin/nanommo.apk
app=com.nenuadrian.nanommo
activity=$app/android.app.NativeActivity

# adb from the PATH, or from the SDK used by the build.
if command -v adb > /dev/null; then
  adb=adb
else
  adb=${ANDROID_HOME:-$HOME/Library/Android/sdk}/platform-tools/adb
fi

fail() {
  echo "android-smoke: $1" >&2
  # The client's last lines often say why.
  "$adb" logcat -d -s nanommo 2> /dev/null | tail -5 >&2 || true
  exit 1
}

lines() {
  "$adb" logcat -d -s nanommo
}

# Waits up to $2 seconds for a log line with $1. Fails early if the app exits.
wait_for() {
  seconds=$2
  while [ "$seconds" -gt 0 ]; do
    if lines | grep -q "$1"; then
      return 0
    fi
    if [ -z "$("$adb" shell pidof "$app")" ]; then
      return 1
    fi
    sleep 1
    seconds=$((seconds - 1))
  done
  return 1
}

if [ ! -f "$apk" ]; then
  fail "there's no $apk yet, which cmake --build --preset android makes"
fi
if [ "$("$adb" get-state 2> /dev/null)" != device ]; then
  fail "adb reaches no emulator or phone, so start one and try again"
fi
mkdir -p "$out"

"$adb" install -r "$apk" > /dev/null
echo "android-smoke: installed $apk"

# Without servers, the client starts in the offline world.
"$adb" shell am force-stop "$app"
"$adb" logcat -c
"$adb" shell am start -n "$activity" --ez offline true > /dev/null
if ! wait_for "in the Meadows" 60; then
  fail "offline, the client didn't get to the Meadows within a minute"
fi
sleep 2
"$adb" exec-out screencap -p > "$out/offline.png"
echo "android-smoke: offline, it's in the Meadows ($out/offline.png)"

# With servers, it stops at the login screen.
"$adb" shell am force-stop "$app"
"$adb" logcat -c
"$adb" shell am start -n "$activity" --es host "$host" > /dev/null
if ! wait_for "nanommo client: content" 30; then
  fail "the client didn't start towards $host"
fi
sleep 5
if [ -z "$("$adb" shell pidof "$app")" ]; then
  fail "the client closed while it started towards $host"
fi
"$adb" exec-out screencap -p > "$out/online.png"
echo "android-smoke: towards $host, it's at the login screen ($out/online.png)"
