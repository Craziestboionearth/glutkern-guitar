#!/bin/zsh
# Builds Glutkern, signs it locally (ad hoc) and installs the app, VST3 and AU for this user. Needs the full Xcode for the icon.
# An installed Glutkern is replaced. Your library in ~/Music/Glutkern is not touched.
set -e
cd "$(dirname "$0")"
if pgrep -x Glutkern > /dev/null; then echo "Glutkern is running. Please quit it first."; exit 1; fi
./build.sh Glutkern_Standalone Glutkern_VST3 Glutkern_AU
./icon.sh
cd glutkern; R=build/Glutkern_artefacts/Release
put() { codesign --force --deep --sign - "$1"; rm -rf "$2.new"; ditto "$1" "$2.new"; codesign --verify --deep --strict "$2.new"; rm -rf "$2"; mv "$2.new" "$2"; echo "installed: $2"; }
mkdir -p ~/Library/Audio/Plug-Ins/{VST3,Components}
put $R/Standalone/Glutkern.app /Applications/Glutkern.app
put $R/VST3/Glutkern.vst3 ~/Library/Audio/Plug-Ins/VST3/Glutkern.vst3
put $R/AU/Glutkern.component ~/Library/Audio/Plug-Ins/Components/Glutkern.component
