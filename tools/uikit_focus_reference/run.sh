#!/bin/sh
set -eu
root="$(cd "$(dirname "$0")/../.." && pwd)"
here="$root/tools/uikit_focus_reference"
build="${TMPDIR:-/tmp}/arisa_uikit_focus_reference"
app="$build/FocusReference.app"
out="$root/tests/fixtures/uikit_focus/moves.tsv"
device="${ARISA_FOCUS_DEVICE:-iPad Pro 11-inch (M5)}"
bundle=dev.arisa.focusreference
mkdir -p "$app" "$(dirname "$out")"
python3 "$here/layouts.py" "$build/layouts.tsv"
nice -n 10 xcrun -sdk iphonesimulator clang -fobjc-arc -target arm64-apple-ios27.0-simulator \
    -framework UIKit -framework Foundation -framework CoreGraphics \
    -o "$app/FocusReference" "$here/FocusReference.m"
cp "$here/Info.plist" "$app/Info.plist"
codesign -s - --force "$app" > /dev/null 2>&1
udid="$(xcrun simctl list devices available | grep -F "    $device (" | head -1 | sed 's/.*(\([0-9A-F-]\{36\}\)).*/\1/')"
xcrun simctl boot "$udid" 2> /dev/null || true
xcrun simctl bootstatus "$udid" -b > /dev/null
xcrun simctl install "$udid" "$app"
rm -f "$build/moves.tsv"
xcrun simctl launch --console-pty --terminate-running-process "$udid" "$bundle" "$build/layouts.tsv" "$build/moves.tsv"
xcrun simctl uninstall "$udid" "$bundle"
mv "$build/moves.tsv" "$out"
