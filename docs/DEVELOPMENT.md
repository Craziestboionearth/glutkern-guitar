# Development notes

Glutkern is C++20 on JUCE. Names, comments and test messages in the code are German. `T("...")` looks up the translation of a German text.

## Layout

| Folder | Content |
|---|---|
| `glutkern/Source` | App and plugin |
| `glutkern/Tests` | `GlutkernTests` (test program) and `HostCheck` (small plugin host) |
| `glutkern/Daten` | Drum samples |
| `glutkern/Icon` | App icon |
| `glutkern/libs` | Submodules: JUCE, NeuralAmpModelerCore |
| `streamdeck` | Stream Deck plugin (Node.js). `bauen.mjs` generates manifest and icons |
| `werkzeug` | Developer tools. `werkzeug/tuning` holds the scripts behind the virtual tuning |

Good places to start reading:

- `Patch.h`: a sound as data. Chain, values per scene, mix, loading of older formats
- `Engine.h`: runs the chain and switches presets without gaps
- `Blocks.h`: list of all blocks with their knobs, and their signal processing
- `VoiceEngine.h`, `Voices.h`: built-in amps, pedals and cabinets
- `PluginProcessor.*`: state, presets, MIDI, library
- `PluginEditor.*` and the `*View.*` files: interface

## Rules that protect existing sounds

Presets, DAW projects and MIDI mappings refer to positions and keys. Therefore:

- **Blocks:** append new types at the end of `enum Type`. Never renumber. The short key in `info()` (such as `"drive"`) never changes.
- **Choices:** new entries of a selector go at the end of its list.
- **Global parameters:** append to `enum Global`, and keep `globalIds`, `globalNames` and `layout()` in the same order.
- **MIDI actions:** add new ones directly before `End`, and add the same line to `Tests/aktionen.h`.
- **Loudness:** if you change how loud a block is, raise `pegel::Stand` by one so that stored measurements are renewed.
- **New files in the library folder:** add them to `backup::partOf` and `backup::collect`. New secret settings need a name that `backup::isPrivate` recognises, so they never end up in a backup.

In the audio thread: no allocation, no locks, no file access.

## Tests

```bash
./build.sh GlutkernTests
./test.sh            # standard groups
./test.sh core midi  # only some groups
```

Always use `test.sh`. It gives every group its own temporary home folder. Started directly, the test program can write to your real settings. Lines start with `ok` or `FEHLER` (failure).

The groups `ausgang`, `blende`, `neu`, `tone3000` and `uebung` are not in the standard run, because they only pass with real amp models or presets in the library and no such files are included. Other modes of the test program need personal recordings, a preset library, a camera or a real Stream Deck. They are not part of the standard run.

The Stream Deck plugin has its own test:

```bash
cd streamdeck
npm install --no-save ws
node test.mjs "$PWD"
```

## Releases

1. Raise the version in `glutkern/CMakeLists.txt`.
2. Run `./test.sh`, then `./package.sh`. The `.dmg` and its checksum land in `dist/`.
3. Tag the commit `v<version>`, push the tag and attach both files to a GitHub release. The tag matters: the guide inside the `.dmg` links to the source of that version, as the AGPL requires.

`package.sh` signs ad hoc unless you set `SIGN_ID` and `NOTARY_PROFILE`, see the top of the script.

## Windows

A Windows version is in the works. The code so far only builds on the Mac: it uses macOS frameworks, has one Objective-C++ file and targets arm64.
