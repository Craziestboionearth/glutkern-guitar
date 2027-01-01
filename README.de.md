# Glutkern

**Ein quelloffenes Gitarren-Rig für Mac und Windows.** Amps, Pedale, Boxen, Looper, Schlagzeug, Übungshilfen und Live-Funktionen in einer App, dazu als VST3-Plugin und auf dem Mac auch als Audio Unit.

[English version](README.md)

![Glutkern](docs/images/main.png)

## Was es kann

- **Klang:** freie Signalkette mit einem oder zwei Wegen, 8 Szenen je Preset und Morphen dazwischen. Eingebaute Röhrenamps und Boxen, dazu eigene Dateien für [Neural Amp Modeler](https://github.com/sdatkinson/neural-amp-modeler) (`.nam`) und Impulse (`.wav`). Overdrive, Fuzz, Modulation, Delay, Hall, Poly-Oktaver, Harmonizer, Talkbox, Freeze, Synth-Gitarre, Endlos-Sustain, Glitch, Slicer und mehr.
- **TONE3000:** mit dem eigenen Konto anmelden und Amp-Modelle in der App laden. Powered by [TONE3000](https://www.tone3000.com).
- **Live:** Setlists, große Bühnenansicht, Solo-Boost, zweiter Ausgang ohne Box für einen echten Amp, Auftritts-Check, MIDI-Fußschalter, Handy-Fernbedienung.
- **Üben:** Looper, Schlagzeug, Backing-Tracks mit automatischen Wechseln, langsamer abspielen, Timing-Coach, Griffbrett, Tuner für eine oder alle Saiten.
- **Aufnehmen:** rohe Takes, deren Sound du später änderst, ein Rückblick auf die letzten fünf Minuten, Video mit Ton.
- **Extras:** Tone-Match, Sound-Finder, virtuelle tiefere Stimmungen, Gitarre als MIDI-Keyboard, automatische Sicherung, ein Stream-Deck-Plugin in [`streamdeck/`](streamdeck).

Die Oberfläche gibt es auf Deutsch, Englisch, Französisch, Spanisch, Italienisch, Portugiesisch und Niederländisch.

## Stand

Glutkern ist ein Hobbyprojekt und wird laufend weiterentwickelt. Es läuft bisher auf einem einzigen Mac mit Apple-Chip, anderswo ist mit Ecken und Kanten zu rechnen. Kamera, zweiter Ausgang, Handy-Fernbedienung und virtuelles Tuning sind mit echtem Gerät kaum oder gar nicht getestet. Rückmeldungen sind willkommen.

**Windows:** Die Windows-Version lässt sich bauen und installieren und besteht die automatischen Tests auf einem Windows-Baurechner. Mit einer echten Gitarre hat sie noch niemand gespielt. In den Veröffentlichungen gibt es noch keinen Download, du kannst sie aber selbst bauen, siehe unten. Video-Aufnahme und Talkbox-Steuerung mit dem Mund brauchen die Kamera und gibt es nur auf dem Mac. „Gitarre als MIDI-Keyboard“ braucht das kostenlose Programm [loopMIDI](https://www.tobias-erichsen.de/software/loopmidi.html) mit einem Anschluss namens „Glutkern Gitarre“.

## Herunterladen

Bisher gibt es nur einen Download für den Mac. Du brauchst einen Mac mit Apple-Chip und macOS 13 oder neuer.

1. Lade die `.dmg` aus der [neuesten Version](https://github.com/Craziestboionearth/glutkern-guitar/releases/latest) und öffne sie.
2. Zieh Glutkern auf Applications (Programme) und öffne es.
3. macOS meldet, dass es die App nicht prüfen kann, weil sie nicht von Apple beglaubigt ist. Schließ die Meldung, öffne Systemeinstellungen > Datenschutz & Sicherheit, scroll nach unten und klick auf **Dennoch öffnen**. Apple beschreibt den Schritt [hier](https://support.apple.com/de-de/guide/mac-help/mh40616/mac). Das ist einmal pro Version nötig.
4. Erlaube das Mikrofon, damit Glutkern deine Gitarre hört.

VST3 und Audio Unit liegen im Ordner `Plug-ins` der `.dmg`, mit einer kurzen Anleitung daneben.

## Selbst bauen

### Mac

Du brauchst einen Mac mit Apple-Chip, macOS 13 oder neuer, Xcode, CMake ab 3.24 und Ninja (`brew install cmake ninja`).

```bash
git clone --recurse-submodules --shallow-submodules https://github.com/Craziestboionearth/glutkern-guitar.git
cd glutkern-guitar
./install.sh
```

`install.sh` baut App, VST3 und AU, signiert sie lokal und legt sie in `/Applications` und `~/Library/Audio/Plug-Ins`. Nur bauen geht mit `./build.sh`, die `.dmg` macht `./package.sh`. Die Ergebnisse liegen in `glutkern/build/Glutkern_artefacts/Release`.

### Windows

Du brauchst Windows 10 oder 11 (64 Bit), einen Prozessor mit AVX2 und Visual Studio 2022 oder neuer mit „Desktopentwicklung mit C++“ und den „C++-Clang-Tools für Windows“. In PowerShell 7:

```powershell
git clone --recurse-submodules --shallow-submodules https://github.com/Craziestboionearth/glutkern-guitar.git
cd glutkern-guitar
./build.ps1
```

`./package.ps1` macht ein Installationsprogramm und eine `.zip`, für das Installationsprogramm braucht es [Inno Setup 6](https://jrsoftware.org/isinfo.php). Nimm den ASIO-Treiber deines Audio-Interfaces, wenn es einen hat.

### Deine Dateien

Presets, Modelle und Einstellungen liegen im Ordner `Glutkern` in deinem Musikordner.

Amp-Modelle und Boxen-Impulse sind nicht dabei. Die eingebauten Amps und Boxen brauchen keine Dateien.

## Mitmachen

Fehlerberichte, Ideen, Übersetzungen und Code sind willkommen. Los geht es mit [CONTRIBUTING.md](CONTRIBUTING.md), der Aufbau steht in [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md). Issues und Pull Requests gern auf Deutsch oder Englisch.

## Lizenz

Glutkern ist freie Software unter der [GNU Affero General Public License v3.0](LICENSE). Du darfst es benutzen, ändern und weitergeben. Wer eine geänderte Fassung weitergibt oder über ein Netzwerk anbietet, muss ihren Quellcode unter derselben Lizenz veröffentlichen.

Fremde Bibliotheken und Klänge stehen in [THIRD_PARTY.md](THIRD_PARTY.md).

Produktnamen von Amps, Pedalen und Programmen gehören ihren Inhabern. Sie beschreiben nur, woran sich ein Klang orientiert oder welches Dateiformat gelesen werden kann. Glutkern steht mit keinem von ihnen in Verbindung.
