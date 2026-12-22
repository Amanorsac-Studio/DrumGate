#!/bin/bash
# Installs the finished package, checks every part and removes it again. It
# changes the computer, so it is meant for a throwaway build machine.
#   Installer/macos/test.sh <installer.pkg> <version>
set -euo pipefail
PKG=$1; VERSION=$2; N=0
VST="/Library/Audio/Plug-Ins/VST3/AFD Gate.vst3"; AU="/Library/Audio/Plug-Ins/Components/AFD Gate.component"; APP="/Applications/AFD Gate.app"
check () { N=$((N+1)); if "${@:2}" >check.log 2>&1; then echo "  ok  $1"; else echo "::error::Installer test failed: $1. $(tail -n 3 check.log | tr '\n' ' ')"; exit 1; fi; }
same () { [ "$1" = "$2" ] || { echo "got '$1', expected '$2'"; return 1; }; }
missing () { [ ! -e "$1" ]; }

# A copy elsewhere must not attract the install.
mkdir -p "$HOME/Decoy"; ditto build/DrumGate_artefacts/Release/Standalone/"AFD Gate.app" "$HOME/Decoy/AFD Gate.app"
check "Gatekeeper accepts the package"    spctl --assess --type install "$PKG"
check "the ticket is stapled"             xcrun stapler validate "$PKG"
check "it installs"                       sudo installer -pkg "$PKG" -target /
for B in "$VST" "$AU" "$APP"; do
    check "$B is installed"               test -d "$B"
    check "$B is $VERSION"                same "$(plutil -extract CFBundleShortVersionString raw "$B/Contents/Info.plist")" "$VERSION"
    check "$B keeps its signature"        codesign --verify --deep --strict "$B"
    check "$B runs on both processors"    lipo "$B/Contents/MacOS/AFD Gate" -verify_arch arm64 x86_64
    check "$B carries its notices"        test -f "$B/Contents/Resources/Notices/THIRD_PARTY_NOTICES.md"
done
check "Gatekeeper accepts the application" spctl --assess --type execute "$APP"
killall -9 AudioComponentRegistrar 2>/dev/null || true; sleep 2
auval -v aufx Afdg Amnr > auval.txt 2>&1 || { echo "::error::auval failed: $(grep -iE 'error|fail' auval.txt | head -n 4 | tr '\n' ' ')"; exit 1; }
check "auval passes"                      grep -q "AU VALIDATION SUCCEEDED" auval.txt
open "$APP"; sleep 8
check "the application opens and stays open" pgrep -x "AFD Gate"
osascript -e 'quit app "AFD Gate"' || pkill -x "AFD Gate" || true

mkdir -p "$HOME/Documents/Amanorsac Studio/AFD Gate"; echo kept > "$HOME/Documents/Amanorsac Studio/AFD Gate/Mine.afdset"
sudo rm -rf "$VST" "$AU" "$APP"
for B in "$VST" "$AU" "$APP"; do check "the documented removal clears $B" missing "$B"; done
check "presets are kept"                  test -f "$HOME/Documents/Amanorsac Studio/AFD Gate/Mine.afdset"
echo "$N installer checks passed"
