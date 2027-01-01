#!/bin/zsh
# Runs test groups, each in its own temporary home folder, so your real library and MIDI mapping stay untouched.
# Usage: ./test.sh [group ...]     group:part runs one part of a group     JOBS=4 sets how many run at once
cd "$(dirname "$0")"; W=$PWD; T=$W/glutkern/build/GlutkernTests_artefacts/Release/GlutkernTests; MODEL=$W/glutkern/libs/NeuralAmpModelerCore/example_models/wavenet_a1_standard.nam
[ -x $T ] || { echo "Run ./build.sh GlutkernTests first."; exit 1; }
[ $# -gt 0 ] || set -- zusammen ab messung harmonizer core midi bestand auftritt bewegung board boost brummen drums effekte factory fern finder freeze gate griffbrett handy kette langsam live looper midiaus morph mund nachklang pedale pegel poly raw:aufnahme raw:dateien raw:takt raw:wiedergabe ruhe saiten setlist sicherung song sustain synth talkbox tone3000 tonmatch tuning umbau verlauf wechsel wege
rm -rf .test; mkdir -p .test/log
one() {
  local m=$1 H=$W/.test/$1; mkdir -p $H/Music/Glutkern/Modelle; cp $MODEL $H/Music/Glutkern/Modelle/
  HOME=$H CFFIXED_USER_HOME=$H perl -e 'alarm 540; exec @ARGV' $T ${m%%:*} $H/Music/Glutkern/Modelle ${${m#${m%%:*}}#:} > .test/log/$m.txt 2>&1; local e=$? ok=$(grep -c '^ok' .test/log/$m.txt) bad=$(grep -c '^FEHLER' .test/log/$m.txt)
  echo "$m: exit $e, $ok passed, $bad failed"; grep '^FEHLER' .test/log/$m.txt | cut -c1-260; [ $e = 0 ] && [ $bad = 0 ] && [ $ok -gt 0 ] || touch .test/failed
}
for m in "$@"; do while [ ${#jobstates} -ge ${JOBS:-4} ]; do sleep 0.3; done; one $m & done; wait
if [ -e .test/failed ]; then echo "FAILED, logs in .test/log"; exit 1; fi; echo "All groups passed."
