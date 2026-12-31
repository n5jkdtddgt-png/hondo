#!/bin/sh
# Packs the built plug-ins into dist/Hondo-1.0.0-macOS.pkg (macOS 12+, no admin password).
# usage: build-macos-pkg.sh [folder with VST3/ and AU/]
# HONDO_PKG_IDENTITY="Developer ID Installer: ..." signs it; without it, macOS warns on opening.
set -eu
root=$(cd "$(dirname "$0")/.." && pwd)
from=${1:-$root/build/Hondo_artefacts/Release}
out=$root/dist/Hondo-1.0.0-macOS.pkg
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
mkdir -p "$root/dist" "$tmp/res"

component() { # id, bundle, destination
    mkdir -p "$tmp/$1"
    ditto --norsrc --noextattr "$2" "$tmp/$1/$(basename "$2")"
    codesign --verify --deep --strict "$tmp/$1/$(basename "$2")"
    pkgbuild --quiet --analyze --root "$tmp/$1" "$tmp/$1.plist"
    # Otherwise the installer would update any other copy it finds on the disk instead.
    plutil -replace 0.BundleIsRelocatable -bool NO "$tmp/$1.plist"
    plutil -replace 0.BundleIsVersionChecked -bool NO "$tmp/$1.plist"
    pkgbuild --quiet --root "$tmp/$1" --component-plist "$tmp/$1.plist" --identifier "com.vdaudio.hondo.$1" \
             --version 1.0.0 --install-location "$3" "$tmp/$1.pkg"
}
component vst3 "$from/VST3/Hondo.vst3" /Library/Audio/Plug-Ins/VST3
component au "$from/AU/Hondo.component" /Library/Audio/Plug-Ins/Components

cp "$root/Installer/macos/"*.html "$tmp/res/"
{ cat "$root/LICENSE"; printf '\n\n'; cat "$root/THIRD_PARTY.txt"; } > "$tmp/res/license.txt"
set -- --distribution "$root/Installer/macos/distribution.xml" --resources "$tmp/res" --package-path "$tmp"
[ -z "${HONDO_PKG_IDENTITY:-}" ] || set -- "$@" --sign "$HONDO_PKG_IDENTITY"
productbuild "$@" "$out"
echo "$out"
