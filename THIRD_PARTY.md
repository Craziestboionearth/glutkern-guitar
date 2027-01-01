# Third-party components

Glutkern itself is licensed under the AGPL-3.0 (see [LICENSE](LICENSE)). It builds on the following work. The libraries are Git submodules, so their full licence texts arrive with them.

| Component | Used for | Licence |
|---|---|---|
| [JUCE](https://github.com/juce-framework/JUCE) 8.0.12 | App, plugin formats, interface, audio | AGPL-3.0 (JUCE is dual-licensed, Glutkern uses the AGPL option). JUCE bundles further libraries, listed in its `LICENSE.md` |
| [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) | Playing `.nam` files | MIT, Steven Atkinson |
| [AudioDSPTools](https://github.com/sdatkinson/AudioDSPTools) | Part of NeuralAmpModelerCore | MIT, Steven Atkinson |
| [Eigen](https://gitlab.com/libeigen/eigen) | Maths for NeuralAmpModelerCore | MPL-2.0, some files under other compatible licences |
| [nlohmann/json](https://github.com/nlohmann/json) | Reading `.nam` files | MIT, Niels Lohmann |
| [ASIO SDK](https://www.steinberg.net/developers/) headers, bundled with JUCE | Audio drivers on Windows | GPL-3.0 (ASIO is dual-licensed), Steinberg Media Technologies |
| [Microsoft WebView2](https://developer.microsoft.com/microsoft-edge/webview2/) loader | TONE3000 page on Windows, downloaded while building | BSD-3-Clause, Microsoft |
| [Big Rusty Drums](https://github.com/sfzinstruments/karoryfer.big-rusty-drums), Karoryfer Samples | Drum kit "rock" | CC0 1.0 |
| [Virtuosity Drums](https://github.com/sfzinstruments/virtuosity_drums), Versilian Studios and Karoryfer Samples | Drum kit "club" | CC0 1.0 |

The electronic drum kit, the icon and the interface graphics were made for Glutkern.

## Sounds

The built-in amps, cabinets and pedals are Glutkern's own signal processing. Their parameter values were fitted by measuring how existing gear simulations behave. No recordings, impulse responses, models or program code of other products are included.

## TONE3000

Access to TONE3000 goes through its public API with each user's own account and own publishable key. The repository contains no key. Tones belong to their creators and keep their licence. Anyone who distributes a build must follow the [TONE3000 API terms](https://www.tone3000.com/api/terms).

## Names

All product and company names are trademarks of their owners and are used for description only.
