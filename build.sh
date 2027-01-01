#!/bin/zsh
# Builds Glutkern. Without arguments: app, VST3, AU and tests. With arguments: only those targets.
# Usage: ./build.sh [Glutkern_Standalone|Glutkern_VST3|Glutkern_AU|GlutkernTests|HostCheck ...]
set -e
cd "$(dirname "$0")"
[ -f glutkern/libs/JUCE/CMakeLists.txt ] && [ -f glutkern/libs/NeuralAmpModelerCore/Dependencies/eigen/CMakeLists.txt ] || git submodule update --init --recursive --depth 1
[ $# -gt 0 ] || set -- Glutkern_Standalone Glutkern_VST3 Glutkern_AU GlutkernTests
cmake -S glutkern -B glutkern/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build glutkern/build --parallel --target "$@"
echo "Done: glutkern/build/Glutkern_artefacts/Release"
