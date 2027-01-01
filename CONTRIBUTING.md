# Contributing to Glutkern

Thank you for helping. English and German are both fine. / Deutsch und Englisch sind beide willkommen.

## Reporting a problem

Open an issue and include your macOS version, Mac model, audio interface, sample rate and buffer size, and whether you use the app, VST3 or AU. Steps to reproduce help most. Please check screenshots and presets for private data first.

## Changing code

1. For anything larger, open an issue first so we can agree on the direction.
2. Fork, create a branch, run `./build.sh` and `./test.sh`.
3. Keep a pull request to one topic and say what you tested, especially what you heard with a real guitar.

Rules that keep existing presets and projects working are in [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md). Please read them before adding blocks, parameters or MIDI actions.

## Translations

All texts are in `glutkern/Source/Sprachen.h` and the `Sprachen*.inc` files. Each line holds the German key followed by English, French, Spanish, Italian, Portuguese and Dutch. Corrections are easy first contributions.

## What we cannot accept

- Amp models, impulse responses, samples or presets that you did not make yourself, unless their licence allows redistribution. Name the source and licence in the pull request.
- Logos or artwork of other companies.
- Keys, passwords or personal data.

## Licence

By contributing you agree that your work is published under the AGPL-3.0, the licence of this project.
