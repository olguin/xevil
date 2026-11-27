#!/bin/sh
set -eu
PORT_ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD_DIR=${1:-"$PORT_ROOT/build"}
SDL_LIBRARY=${2:-"$PORT_ROOT/../../.deps/sdl-install/lib/libSDL3.0.dylib"}
PACKAGE_ROOT=${3:-"$PORT_ROOT/dist"}
APP_ROOT="$PACKAGE_ROOT/XEvil.app"
mkdir -p "$APP_ROOT/Contents/MacOS" "$APP_ROOT/Contents/Frameworks" "$APP_ROOT/Contents/Resources"
cp "$BUILD_DIR/xevil-sdl3" "$APP_ROOT/Contents/MacOS/xevil-sdl3"
cp -L "$SDL_LIBRARY" "$APP_ROOT/Contents/Frameworks/libSDL3.0.dylib"
cp "$PORT_ROOT/assets/FONT-LICENSE.txt" "$APP_ROOT/Contents/Resources/FONT-LICENSE.txt"
cp "$PORT_ROOT/../../original/source/xevil1.5.README" "$APP_ROOT/Contents/Resources/XEVIL-README.txt"
cp "$PORT_ROOT/assets/SDL-LICENSE.txt" "$APP_ROOT/Contents/Resources/SDL-LICENSE.txt"
MINIMUM_VERSION=$(xcrun vtool -show-build "$BUILD_DIR/xevil-sdl3" | awk '/minos/ {print $2; exit}')
cat > "$APP_ROOT/Contents/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>xevil-sdl3</string>
<key>CFBundleIdentifier</key><string>org.xevil.original15.sdl3</string>
<key>CFBundleName</key><string>XEvil</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleShortVersionString</key><string>1.5</string>
<key>LSMinimumSystemVersion</key><string>${MINIMUM_VERSION:-11.0}</string>
<key>NSHighResolutionCapable</key><true/>
</dict></plist>
PLIST
SDL_INSTALL_NAME=$(otool -L "$APP_ROOT/Contents/MacOS/xevil-sdl3" | awk '/libSDL3/ {print $1; exit}')
if [ -z "$SDL_INSTALL_NAME" ]; then
  echo "Could not locate SDL3 dependency in executable" >&2
  exit 1
fi
install_name_tool -change "$SDL_INSTALL_NAME" @executable_path/../Frameworks/libSDL3.0.dylib "$APP_ROOT/Contents/MacOS/xevil-sdl3"
install_name_tool -id @rpath/libSDL3.0.dylib "$APP_ROOT/Contents/Frameworks/libSDL3.0.dylib"
codesign --force --sign - "$APP_ROOT/Contents/Frameworks/libSDL3.0.dylib"
codesign --force --sign - "$APP_ROOT/Contents/MacOS/xevil-sdl3"
codesign --force --sign - "$APP_ROOT"
codesign --verify --deep --strict "$APP_ROOT"
printf 'Created %s\n' "$APP_ROOT"
