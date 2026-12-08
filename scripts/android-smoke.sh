#!/bin/sh
# Installs the Android client's APK on the emulator or the phone that adb
# reaches, starts it offline and waits for the Meadows in its log, then starts
# it again towards the servers and checks that it's up at its login screen. A
# screenshot of both goes in the folder given (default build-android/smoke),
# and the host after it is where the servers are (default 10.0.2.2, which is
# the emulator's name for this computer). It's run by hand after
# cmake --build --preset android, since CI builds the client for computers and
# for a browser. With more than one device, ANDROID_SERIAL names which.
#   scripts/android-smoke.sh [folder] [host]
set -eu

cd "$(dirname "$0")/.."
out=${1:-build-android/smoke}
host=${2:-10.0.2.2}
apk=build-android/bin/nanommo.apk
app=com.nenuadrian.nanommo
activity=$app/android.app.NativeActivity

# adb comes from the PATH, or from the SDK that the build was given.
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

# The client's own lines in Android's log, since the app started.
lines() {
  "$adb" logcat -d -s nanommo
}

# Waits for a line of the client's that has the words given, for as many
# seconds as given, while the app is up.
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

# Offline, the client runs a world of its own, so it gets to the Meadows
# without the servers.
"$adb" shell am force-stop "$app"
"$adb" logcat -c
"$adb" shell am start -n "$activity" --ez offline true > /dev/null
if ! wait_for "in the Meadows" 60; then
  fail "offline, the client didn't get to the Meadows within a minute"
fi
sleep 2
"$adb" exec-out screencap -p > "$out/offline.png"
echo "android-smoke: offline, it's in the Meadows ($out/offline.png)"

# Towards the servers, it stays at the login screen until someone logs in, so
# the check is that it's up there with the certificate it was packed with.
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
if lines | grep -q "plays offline"; then
  fail "this APK has no tls/ca.crt, so make the certificates and build again"
fi
"$adb" exec-out screencap -p > "$out/online.png"
echo "android-smoke: towards $host, it's at the login screen ($out/online.png)"
