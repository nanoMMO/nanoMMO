#!/bin/sh
# Installs the iPhone app on a simulator, boots it first if it's named, starts
# the app offline and waits for the Meadows in its console, then starts it
# again towards the gateway and checks that it's up at its login screen. A
# screenshot of both goes in the folder given (default build-ios/smoke), and
# the gateway after it is where the page logs in (default ws://localhost:8090,
# which the simulator reaches on this Mac). It's run by hand after
# client/ios/build.sh, on a Mac with Xcode and an iOS runtime. SIMULATOR names
# the device to boot, by name or UDID, and without it the booted one is used.
#   client/ios/smoke.sh [folder] [gateway]
set -eu

cd "$(dirname "$0")/../.."
out=${1:-build-ios/smoke}
gateway=${2:-ws://localhost:8090}
app=build-ios/Nanommo.app
id=com.nenuadrian.nanommo
device=${SIMULATOR:-booted}
console=$out/console.log

fail() {
  echo "ios-smoke: $1" >&2
  # The client's last lines often say why.
  tail -5 "$console" >&2 2> /dev/null || true
  exit 1
}

# Starts the app with the arguments given, its console going to the log, and
# waits for a line with the words given, for as many seconds as given, while
# the app is up.
start() {
  words=$1
  seconds=$2
  shift 2
  xcrun simctl launch --console --terminate-running-process "$device" "$id" "$@" \
    > "$console" 2>&1 &
  launch=$!
  while [ "$seconds" -gt 0 ]; do
    if grep -q "$words" "$console"; then
      return 0
    fi
    if ! kill -0 "$launch" 2> /dev/null; then
      return 1
    fi
    sleep 1
    seconds=$((seconds - 1))
  done
  return 1
}

if [ ! -d "$app" ]; then
  fail "there's no $app yet, which client/ios/build.sh makes"
fi
if [ "$device" != booted ]; then
  xcrun simctl bootstatus "$device" -b > /dev/null || fail "$device didn't boot"
elif ! xcrun simctl list devices booted | grep -q Booted; then
  fail "no simulator is booted, so boot one or name it in SIMULATOR"
fi
mkdir -p "$out"

xcrun simctl install "$device" "$app"
echo "ios-smoke: installed $app"

# Without a gateway the page plays offline, in a world of its own, so it gets
# to the Meadows without the servers.
if ! start "in the Meadows" 60; then
  fail "offline, the client didn't get to the Meadows within a minute"
fi
sleep 2
xcrun simctl io "$device" screenshot "$out/offline.png" > /dev/null 2>&1
echo "ios-smoke: offline, it's in the Meadows ($out/offline.png)"

# Towards the gateway, it stays at the login screen until someone logs in, so
# the check is that it's up there and not playing offline.
if ! start "nanommo client: content" 30 -gateway "$gateway"; then
  fail "the client didn't start towards $gateway"
fi
sleep 5
if ! kill -0 "$launch" 2> /dev/null; then
  fail "the client closed while it started towards $gateway"
fi
if grep -q "nanommo client: offline" "$console"; then
  fail "the page played offline, so check the gateway in its address"
fi
xcrun simctl io "$device" screenshot "$out/online.png" > /dev/null 2>&1
echo "ios-smoke: towards $gateway, it's at the login screen ($out/online.png)"
