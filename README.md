# Glutkern

**An open source guitar rig for Mac and Windows.** Amps, pedals, cabinets, looper, drums, practice tools and live features in one app, also as a VST3 plugin and, on the Mac, an Audio Unit.

[Deutsche Fassung](README.de.md)

![Glutkern](docs/images/main.png)

## What it does

- **Sound:** a free signal chain with one or two parallel paths, 8 scenes per preset and morphing between them. Built-in tube amps and cabinets, plus your own [Neural Amp Modeler](https://github.com/sdatkinson/neural-amp-modeler) files (`.nam`) and impulse responses (`.wav`). Overdrive, fuzz, modulation, delay, reverb, poly octaver, harmonizer, talkbox, freeze, guitar synth, infinite sustain, glitch, slicer and more.
- **TONE3000:** sign in with your own account and load amp models inside the app. Powered by [TONE3000](https://www.tone3000.com).
- **Playing live:** setlists, a large stage view, solo boost, a second output without cabinet for a real amp, a pre-show check, MIDI foot controllers, phone remote.
- **Practising:** looper, drums, backing tracks with section changes, slow-down, timing coach, fretboard, tuner for single strings or all at once.
- **Recording:** dry takes you can re-amp later, a five minute look-back for riffs you forgot to record, video with sound.
- **Extras:** tone match, sound finder, virtual drop tunings, guitar as a MIDI keyboard, automatic backups, a Stream Deck plugin in [`streamdeck/`](streamdeck).

The interface speaks English, German, French, Spanish, Italian, Portuguese and Dutch.

## Status

Glutkern is a hobby project under active development. It is used on one Apple Silicon Mac, so expect rough edges elsewhere. Camera, second output, phone remote and virtual tuning have had little or no testing with real gear. Reports are welcome.

**Windows:** the Windows version builds, installs and passes the automatic tests on a Windows build machine. Nobody has played a guitar through it yet. There is no download in the releases so far, but you can build it yourself, see below. Video recording and talkbox control with your mouth need the camera and only exist on the Mac. "Guitar as MIDI keyboard" needs the free program [loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html) with a port named "Glutkern Gitarre".

## Download

For now there is a download for the Mac only. You need a Mac with Apple Silicon and macOS 13 or later.

1. Download the `.dmg` from the [latest release](https://github.com/Craziestboionearth/glutkern-guitar/releases/latest) and open it.
2. Drag Glutkern to Applications and open it.
3. macOS will say that it cannot check the app, because it is not notarised by Apple. Close the message, go to System Settings > Privacy & Security, scroll down and click **Open Anyway**. Apple describes this step [here](https://support.apple.com/guide/mac-help/open-a-mac-app-from-an-unidentified-developer-mh40616/mac). You only do it once per version.
4. Allow the microphone, so that Glutkern can hear your guitar.

The VST3 and Audio Unit are in the `Plug-ins` folder of the `.dmg`, with a short guide next to it.

## Build it yourself

### Mac

You need a Mac with Apple Silicon, macOS 13 or later, Xcode, CMake 3.24 or later and Ninja (`brew install cmake ninja`).

```bash
git clone --recurse-submodules --shallow-submodules https://github.com/Craziestboionearth/glutkern-guitar.git
cd glutkern-guitar
./install.sh
```

`install.sh` builds the app, VST3 and AU, signs them locally and puts them in `/Applications` and `~/Library/Audio/Plug-Ins`. To build without installing, use `./build.sh`. `./package.sh` makes the `.dmg`. The results are in `glutkern/build/Glutkern_artefacts/Release`.

### Windows

You need Windows 10 or 11 (64 bit), a processor with AVX2, and Visual Studio 2022 or later with "Desktop development with C++" and "C++ Clang tools for Windows". In PowerShell 7:

```powershell
git clone --recurse-submodules --shallow-submodules https://github.com/Craziestboionearth/glutkern-guitar.git
cd glutkern-guitar
./build.ps1
```

`./package.ps1` makes an installer and a `.zip`, the installer needs [Inno Setup 6](https://jrsoftware.org/isinfo.php). Use the ASIO driver of your audio interface if it has one.

### Your files

Your presets, models and settings live in the folder `Glutkern` inside your music folder.

No amp models or impulse responses are included. The built-in amps and cabinets work without any files.

## Take part

Bug reports, ideas, translations and code are welcome. Start with [CONTRIBUTING.md](CONTRIBUTING.md), and see [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) for how the code is organised. Code comments are in German. Issues and pull requests can be in English or German.

## Licence

Glutkern is free software under the [GNU Affero General Public License v3.0](LICENSE). You may use, change and share it. If you distribute a changed version or offer it over a network, you must publish its source under the same licence.

Libraries and samples by others are listed in [THIRD_PARTY.md](THIRD_PARTY.md).

Product names of amps, pedals and software belong to their owners. They only describe which sound a setting was inspired by, or which file format can be read. Glutkern is not affiliated with or endorsed by any of them.
