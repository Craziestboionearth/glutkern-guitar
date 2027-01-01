#!/bin/zsh
# Puts the app icon into the built app. Used by install.sh and package.sh. Needs the full Xcode.
set -e
cd "$(dirname "$0")/glutkern"
I=build/icon A=build/Glutkern_artefacts/Release/Standalone/Glutkern.app/Contents; mkdir -p $I
xcrun actool Icon/Glutkern.icon --compile $I --platform macosx --minimum-deployment-target 11.0 --app-icon Glutkern --output-partial-info-plist $I/part.plist > $I/log.txt || { cat $I/log.txt; exit 1; }
cp $I/Assets.car $I/Glutkern.icns $A/Resources/
for k in CFBundleIconFile CFBundleIconName; do plutil -replace $k -string Glutkern $A/Info.plist; done
