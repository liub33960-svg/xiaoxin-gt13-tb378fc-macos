#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
OUT_DIR="${1:-$SCRIPT_DIR/build}"
APP="$OUT_DIR/foxshuoControl.app"
ICON_SCRIPT="$SCRIPT_DIR/../EldenIcon.swift"

if [[ -d "/Applications/Xcode.app/Contents/Developer" ]]; then
  export DEVELOPER_DIR="/Applications/Xcode.app/Contents/Developer"
fi
unset SDKROOT
SDK="$(xcrun --sdk macosx --show-sdk-path)"
TARGET="${ZHIYU_MACOS_TARGET:-arm64-apple-macos26.0}"

rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"

echo "[1/3] Compiling foxshuoControl.app ($TARGET) ..."
swiftc -parse-as-library -target "$TARGET" -sdk "$SDK" -O \
  "$SCRIPT_DIR/foxshuoControl.swift" \
  -framework AppKit -framework SwiftUI -framework CoreGraphics -framework IOKit \
  -o "$APP/Contents/MacOS/foxshuoControl"

if [[ -f "$ICON_SCRIPT" ]] && command -v iconutil >/dev/null 2>&1; then
  echo "[2/3] Generating AppIcon.icns ..."
  ICONSET="$OUT_DIR/AppIcon.iconset"
  rm -rf "$ICONSET"
  mkdir -p "$ICONSET"
  swift "$ICON_SCRIPT" EldenStatus "$ICONSET"
  iconutil -c icns "$ICONSET" -o "$APP/Contents/Resources/AppIcon.icns"
  rm -rf "$ICONSET"
else
  echo "[2/3] Skipping icon generation."
fi

cat > "$APP/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleDevelopmentRegion</key><string>zh_CN</string>
    <key>CFBundleExecutable</key><string>foxshuoControl</string>
    <key>CFBundleIdentifier</key><string>com.foxshuo.control</string>
    <key>CFBundleIconFile</key><string>AppIcon</string>
    <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
    <key>CFBundleName</key><string>foxshuoControl</string>
    <key>CFBundleDisplayName</key><string>foxshuoControl</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>1.2.3</string>
    <key>CFBundleVersion</key><string>123</string>
    <key>LSMinimumSystemVersion</key><string>26.0</string>
    <key>LSUIElement</key><true/>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST

echo "[3/3] Signing foxshuoControl.app (ad-hoc) ..."
codesign --force --sign - --deep "$APP"
codesign --verify --deep --strict "$APP"
file "$APP/Contents/MacOS/foxshuoControl"
ls -lh "$APP/Contents/MacOS/foxshuoControl"
echo "PASS Built $APP"
