#!/bin/zsh
# Builds Glutkern and packs app, VST3 and AU into dist/Glutkern-<version>-macOS-arm64.dmg. Installs nothing.
# Without settings the files are signed locally (ad hoc), and macOS asks users to confirm the first start.
# With a paid Apple developer account, for a start without that step:
#   SIGN_ID="Developer ID Application: ..."   signs with that certificate
#   NOTARY_PROFILE=name                       also notarises (profile from: xcrun notarytool store-credentials)
set -e
cd "$(dirname "$0")"
: ${SIGN_ID:=-}
V=$(sed -nE 's/^project\(Glutkern VERSION ([0-9.]+).*/\1/p' glutkern/CMakeLists.txt)
[ -n "$V" ] || { echo "No version found in glutkern/CMakeLists.txt"; exit 1; }
./build.sh Glutkern_Standalone Glutkern_VST3 Glutkern_AU
./icon.sh
R=glutkern/build/Glutkern_artefacts/Release S=glutkern/build/dmg D=dist/Glutkern-$V-macOS-arm64.dmg
rm -rf $S $D; mkdir -p $S/Plug-ins dist
ditto $R/Standalone/Glutkern.app $S/Glutkern.app
ditto $R/VST3/Glutkern.vst3 $S/Plug-ins/Glutkern.vst3
ditto $R/AU/Glutkern.component $S/Plug-ins/Glutkern.component
ln -s /Applications $S/Applications
mkdir $S/Licences; cp LICENSE $S/Licences/Glutkern.txt; cp THIRD_PARTY.md $S/Licences/THIRD_PARTY.txt; cp docs/licences/*.txt $S/Licences/
# licence texts of the libraries, one file each, named after their folder
L=glutkern/libs N=glutkern/libs/NeuralAmpModelerCore
cp $L/JUCE/LICENSE.md $S/Licences/JUCE.txt; cp $N/LICENSE $S/Licences/NeuralAmpModelerCore.txt; cp $N/Dependencies/AudioDSPTools/LICENSE $S/Licences/AudioDSPTools.txt
for f in $N/Dependencies/eigen/COPYING.*; do cp $f $S/Licences/eigen-${f:e}.txt; done
find $L/JUCE/modules -type f \( -iname 'LICENSE*' -o -iname 'COPYING*' -o -iname '*Licence.txt' -o -iname '*License.txt' \) -not -path '*/AAX/*' -not -path '*/asio/*' -not -path '*/oboe/*' | while read f; do
  n=${${f:h}#$L/JUCE/modules/}; cp $f $S/Licences/JUCE-${n//\//_}.txt
done
sed "s/@VERSION@/$V/g" docs/dmg-readme.txt > "$S/Read me - Lies mich.txt"
if [ "$SIGN_ID" = - ]; then o=(); else o=(--options runtime --timestamp); fi
codesign --force --deep $o --sign "$SIGN_ID" $S/Plug-ins/Glutkern.vst3
codesign --force --deep $o --sign "$SIGN_ID" $S/Plug-ins/Glutkern.component
[ "$SIGN_ID" = - ] || o+=(--entitlements entitlements.plist)
codesign --force --deep $o --sign "$SIGN_ID" $S/Glutkern.app
for f in $S/Glutkern.app $S/Plug-ins/*; do codesign --verify --deep --strict $f; done
hdiutil create -quiet -volname "Glutkern $V" -srcfolder $S -fs HFS+ -format UDZO -ov $D
rm -rf $S
if [ "$SIGN_ID" != - ]; then
  codesign --sign "$SIGN_ID" --timestamp $D
  [ -z "$NOTARY_PROFILE" ] || { xcrun notarytool submit $D --keychain-profile "$NOTARY_PROFILE" --wait; xcrun stapler staple $D; }
fi
(cd dist; shasum -a 256 ${D:t} | tee ${D:t}.sha256)
echo "Done: $D"
