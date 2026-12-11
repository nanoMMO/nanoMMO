#!/bin/sh
# Builds the iPhone app for the simulator, without an Xcode project. swiftc
# compiles client/ios/App.swift, and Nanommo.app is a folder of the script's
# making, with the program, its Info.plist and the web build's four files in
# web/, signed ad hoc, which is all the simulator asks. It runs on a Mac with
# Xcode, from a web build of the client (cmake --build --preset web) made
# here or copied from another computer.
#   client/ios/build.sh <the web build's bin folder> [folder, default build-ios]
set -eu

cd "$(dirname "$0")/../.."
if [ $# -lt 1 ]; then
  echo "usage: client/ios/build.sh <the web build's bin folder> [folder]" >&2
  exit 2
fi
web=$1
out=${2:-build-ios}
# The oldest iOS the app runs on.
minimum=17.0
version=$(sed -n 's/^project(nanommo VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
app=$out/Nanommo.app

for file in nanommo_client.html nanommo_client.js nanommo_client.wasm nanommo_client.data; do
  if [ ! -f "$web/$file" ]; then
    echo "ios build: $web has no $file, so make the web build first" >&2
    exit 1
  fi
done

rm -rf "$app"
mkdir -p "$app/web"
xcrun -sdk iphonesimulator swiftc -parse-as-library -swift-version 6 -O \
  -target "arm64-apple-ios$minimum-simulator" \
  client/ios/App.swift -o "$app/Nanommo"
sed -e "s/@VERSION@/$version/g" -e "s/@MINIMUM_OS@/$minimum/g" \
  client/ios/Info.plist.in > "$app/Info.plist"
for file in nanommo_client.html nanommo_client.js nanommo_client.wasm nanommo_client.data; do
  cp "$web/$file" "$app/web/"
done
codesign --force --sign - "$app"
echo "ios build: $app, $version, for iOS $minimum and later on the simulator"
