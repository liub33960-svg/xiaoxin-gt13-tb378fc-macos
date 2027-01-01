#!/bin/bash
set -euo pipefail
DIR="$(cd "$(dirname "$0")" && pwd)"
APP="$DIR/foxshuoCamera.app"
rm -rf "$APP" "$DIR/foxshuoCamera.app.zip"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"

cat > "$APP/Contents/Info.plist" << 'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleDevelopmentRegion</key>
  <string>zh_CN</string>
  <key>CFBundleExecutable</key>
  <string>foxshuoCamera</string>
  <key>CFBundleIdentifier</key>
  <string>com.foxshuo.camera</string>
  <key>CFBundleInfoDictionaryVersion</key>
  <string>6.0</string>
  <key>CFBundleName</key>
  <string>foxshuoCamera</string>
  <key>CFBundleDisplayName</key>
  <string>foxshuoCamera</string>
  <key>CFBundlePackageType</key>
  <string>APPL</string>
  <key>CFBundleShortVersionString</key>
  <string>1.0.0</string>
  <key>CFBundleVersion</key>
  <string>1</string>
  <key>LSMinimumSystemVersion</key>
  <string>14.0</string>
  <key>NSCameraUsageDescription</key>
  <string>foxshuoCamera 需要访问前后摄像头以进行拍照和录像。</string>
  <key>NSMicrophoneUsageDescription</key>
  <string>foxshuoCamera 需要访问麦克风以在录像时收录声音。</string>
  <key>NSHighResolutionCapable</key>
  <true/>
</dict>
</plist>
PLIST

swiftc -O -target arm64-apple-macos14.0 \
  -framework Cocoa -framework AVFoundation -framework CoreMedia -framework CoreVideo -framework CoreImage -framework IOKit -framework QuartzCore \
  "$DIR/main.swift" -o "$APP/Contents/MacOS/foxshuoCamera"

codesign --force --deep --sign - "$APP"
codesign --verify --deep --strict "$APP"
(cd "$DIR" && zip -qry foxshuoCamera.app.zip foxshuoCamera.app)
ls -lh "$APP/Contents/MacOS/foxshuoCamera" "$DIR/foxshuoCamera.app.zip"
