#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

APP_BUNDLE="../../OTP_RTTY_KeyTracker.app"
BIN_DIR="$APP_BUNDLE/Contents/MacOS"
mkdir -p "$BIN_DIR"

echo "=== Building OTP_RTTY_KeyTracker.app (macOS Cocoa + AudioToolbox) ==="
clang -O2 -Wall -fobjc-arc \
    main_macos.m audio_coreaudio.c \
    ../../core/keybook.c ../../core/otp_core.c ../../core/rtty_dsp.c ../../core/wav_io.c \
    -o "$BIN_DIR/OTP_RTTY_KeyTracker" \
    -framework Cocoa -framework AudioToolbox -lm

cat > "$APP_BUNDLE/Contents/Info.plist" << 'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleExecutable</key>
    <string>OTP_RTTY_KeyTracker</string>
    <key>CFBundleIdentifier</key>
    <string>org.retro.otp-rtty-keytracker</string>
    <key>CFBundleName</key>
    <string>OTP RTTY Key Tracker</string>
    <key>CFBundlePackageType</key>
    <string>APPL</string>
    <key>CFBundleShortVersionString</key>
    <string>1.0</string>
    <key>NSHighResolutionCapable</key>
    <true/>
    <key>NSMicrophoneUsageDescription</key>
    <string>OTP + RTTY + Key Tracker captures live audio to decode 45.45 baud RTTY tones.</string>
</dict>
</plist>
EOF

echo "Build succeeded: $APP_BUNDLE"
echo "Run with: open \"$APP_BUNDLE\""
