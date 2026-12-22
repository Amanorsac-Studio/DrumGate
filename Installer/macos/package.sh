#!/bin/bash
# Builds the unsigned installer from signed bundles.
#   Installer/macos/package.sh <build folder> <version> <output.pkg>
# One package per format, so each can be chosen on its own.
set -euo pipefail
BUILD=$1; VERSION=$2; OUT=$3; HERE=$(cd "$(dirname "$0")" && pwd); ART="$BUILD/DrumGate_artefacts/Release"
WORK=$(mktemp -d); trap 'rm -rf "$WORK"' EXIT; mkdir -p "$WORK/res" "$WORK/parts"

part () {   # name, bundle, destination
    mkdir -p "$WORK/$1$3"; ditto "$2" "$WORK/$1$3/$(basename "$2")"
    pkgbuild --analyze --root "$WORK/$1" "$WORK/$1.plist" >/dev/null
    # Otherwise macOS may "update" a copy it finds elsewhere on the disk instead
    # of installing to the path the buyer was shown.
    plutil -replace 0.BundleIsRelocatable -bool NO "$WORK/$1.plist"
    plutil -replace 0.BundleIsVersionChecked -bool NO "$WORK/$1.plist"
    pkgbuild --root "$WORK/$1" --component-plist "$WORK/$1.plist" --identifier "studio.amanorsac.afdgate.pkg.$1" \
             --version "$VERSION" --install-location / "$WORK/parts/$1.pkg"
}
part vst3 "$ART/VST3/AFD Gate.vst3"      /Library/Audio/Plug-Ins/VST3
part au   "$ART/AU/AFD Gate.component"   /Library/Audio/Plug-Ins/Components
part app  "$ART/Standalone/AFD Gate.app" /Applications

BANNER="data:image/png;base64,$(base64 < "$HERE/../art/banner.png" | tr -d '\n')"
for f in welcome.html licence.html conclusion.html; do
    V="$VERSION" B="$BANNER" perl -pe 's/\@VERSION\@/$ENV{V}/g; s/\@BANNER\@/$ENV{B}/g' "$HERE/$f" > "$WORK/res/$f"
done
sed "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
cp "$BUILD/README.txt" "$HERE/../art/mac-background.png" "$WORK/res/"
productbuild --distribution "$WORK/distribution.xml" --resources "$WORK/res" --package-path "$WORK/parts" "$OUT"
