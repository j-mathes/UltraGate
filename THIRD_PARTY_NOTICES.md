# UltraGate: licence and third-party notices

## UltraGate

UltraGate is free software. It is released under the **GNU Affero General Public License, version 3, or (at your option) any later version** (AGPL-3.0-or-later); the full text of version 3 is in
[LICENSE](LICENSE). Copyright (C) 2026 Jared Mathes. Every source file carries an SPDX header (`SPDX-License-Identifier: AGPL-3.0-or-later`) with this copyright line.

This covers the source code, the documentation ([README](README.md), [TUTORIAL](TUTORIAL.md), the plans), the in-app help text, the
help pictures in `resources/help` and the test and tool sources. The preset banks are covered too, except as "Licence of the preset banks" says. In short: you may use, study, change and share it, including
commercially. If you give copies of it, or a changed version, to other people (or let them use it over a network), you must give them the source of
that version under the same licence and keep the copyright and licence notices.

UltraGate is provided without any warranty, as the licence says.

**Source code.** The source of every release, with the licence and these notices, is at <https://github.com/j-mathes/UltraGate>; each release is a tag
there. That is where anyone who has the plug-in, the Standalone or the installer can get the matching source, as the licence asks.

## Why the AGPL

UltraGate is built on JUCE, which is offered under the AGPLv3 or under a paid commercial licence. UltraGate uses JUCE under the AGPLv3, so the whole
plug-in has to be AGPLv3 too. (A closed-source or non-commercial-only release would need JUCE's commercial licence instead, and a different licence for
UltraGate itself.)

## Third-party software built into UltraGate

| Component | Version | Licence | Used for |
|---|---|---|---|
| [JUCE](https://juce.com) | 8.0.4 | AGPLv3 (used under this option; JUCE is also available under its commercial licence) | The plug-in and Standalone framework, the editor, the audio and file code |
| VST3 SDK (inside JUCE) | the one JUCE 8.0.4 bundles | Steinberg VST3 License **or** GPLv3 (used under the GPLv3, which is compatible with the AGPLv3) | The VST3 plug-in format |
| zlib (inside `juce_core`) | 1.2.3 as bundled | zlib licence | Compression (JUCE's zip and gzip support) |
| libpng and libjpeg (inside `juce_graphics`) | as bundled | libpng licence; the IJG licence | Reading and writing the PNG pictures of the help, and snapshots |
| FLAC and Ogg Vorbis (inside `juce_audio_formats`) | as bundled | BSD-style licences (Xiph.Org) | JUCE's audio file readers, compiled in with `juce_audio_utils` (UltraGate does not play or write audio files) |

JUCE's own licence terms and the licence texts of the libraries it bundles are in the JUCE source (`LICENSE.md` and the `modules` folders), which the build
downloads from <https://github.com/juce-framework/JUCE> at tag 8.0.4. "VST" is a trademark of Steinberg Media Technologies GmbH.

The list above is of what is compiled in. It should be checked again when JUCE is updated or a module is added to `CMakeLists.txt`.

## Used to build and test, not part of UltraGate

- [pluginval](https://github.com/Tracktion/pluginval) (host validation; run by hand, GPLv3) and the Windows and Visual Studio build tools.
- Python 3 with Pillow for `tools/make_bank.py` and the documentation pictures (not shipped).
- The preset banks `Tests/fixtures/Starter.ugbank` and `resources/banks/Starter.ugbank`: see "Licence of the preset banks" below.

## Licence of the preset banks

All the preset banks are UltraGate's own work and are under the licence above. They were made with the plug-in's own Randomize function and GENERATE BANK
(`resources/banks`, `Tests/fixtures/Starter.ugbank` via `tools/make_starter_bank.py`, and the banks of `generated/` from `Tests/MakeBanks.cpp`), and were then
checked for clipping and audibility (`Tests/MakeBanks.cpp`, `--check-presets`). They are random variations of UltraGate's own parameters and contain no
third-party material. The banks in `Tests/fixtures` are only used by the tests and are not shipped in the plug-in.

## Contributions

Unless you say otherwise, a contribution you send to the project is licensed under the same AGPLv3 and you confirm that you have the right to offer it.
The copyright of a contribution stays with its author, so a later change of licence needs the agreement of everyone who has contributed.
