# Peculiar Equalizer

A four-band equalizer pedal with double knobs, for guitar, bass, keys and anything else. No latency. VST®3 for Windows and macOS, and Audio Unit for macOS.

![The window of Peculiar Equalizer](docs/gallery/window.png)

It's free. I'm sharing it so you don't have to build the same thing from scratch.

Inspired by the Boss PQ-4, a parametric equalizer pedal, and modelled from its schematic. There is no affiliation with its maker, the name belongs to its owner, and this is not an exact copy.

## Download and install

Get the zip for your system from the [Releases page](https://github.com/nucleonfx/Peculiar_Equalizer/releases) and follow `INSTALL.txt` in it. The plugin is not signed, so your system may warn about it. Only continue if you downloaded it from that page.

## Use

The [manual](docs/PeculiarEqualizer_Manual.pdf) explains every control.

- **Low** and **Presence**: broad bass and treble, up to about 18 and 20 dB up or down
- **Middle** and **High**: up to 18 dB up or down, around any frequency from 94 Hz to 1.8 kHz and from 445 Hz to 8.7 kHz
- **Level**, and a trim before and after the pedal
- Mono in is mono out, stereo in is stereo out

## Tested on

| System | Tested in |
|---|---|
| Windows | Reaper |
| macOS | Built automatically, not tested on a Mac yet |

## Build it yourself

You need Git, CMake 3.22 or later, and Visual Studio 2022 (Windows, with "Desktop development with C++") or Xcode (macOS). JUCE 8.0.18 is downloaded automatically.

```
git clone https://github.com/nucleonfx/Peculiar_Equalizer.git
cd Peculiar_Equalizer
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target PeculiarEqualizer_VST3
```

The plugin appears in `build/PeculiarEqualizer_artefacts/Release/VST3`. You can also fork the repository: GitHub then builds it for you after every push, under **Actions**. [docs/start.md](docs/start.md) explains the code.

If you share your own version, give it another name, plugin code and bundle ID, so that both can be installed side by side.

## Support

This is a hobby project. I can't promise support or updates.

## Use of AI

AI tools wrote part of the code and documentation, under my direction.

## Licence

Copyright (C) 2026 Rutger Ockhorst (Nucleon FX). Free software under the [GNU Affero General Public License, version 3 only](LICENSE) (`AGPL-3.0-only`), without any warranty. You may use, change and share it. If you share it, changed or not, you must also offer the source code under the same licence. Music you make with it is yours.

[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) lists the parts by others.

VST is a registered trademark of Steinberg Media Technologies GmbH.
