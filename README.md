# UltraGate

A 16-step rhythmic gate with two parallel effect channels, for Windows (64-bit VST3 and Standalone).

[Source code](https://github.com/j-mathes/UltraGate) · [Releases](https://github.com/j-mathes/UltraGate/releases) · [Report a problem](https://github.com/j-mathes/UltraGate/issues)

[![CI](https://github.com/j-mathes/UltraGate/actions/workflows/ci.yml/badge.svg)](https://github.com/j-mathes/UltraGate/actions/workflows/ci.yml)

![UltraGate interface](docs/images/overview.png)

## Features

**The gate and the effects**
- A rhythmic gate with ties, shuffle, an attack / decay envelope and up to 32 steps, locked to the host's tempo, time signature and position
  (loops and jumps are followed). Steps are 1/4 to 1/64, straight, triplet or dotted; the length follows the bar (AUTO) or is yours (FREE).
  The Standalone has its own transport with tempo, tap tempo and time signature.
- Four patterns, chosen by hand, chained (1>2, 3>4, 1>4), switched automatically or by MIDI note.
- Two parallel effect channels, each with Delay, Filter, Mod (chorus / flanger / phaser) and EQ with drive.

**Presets and sound design**
- **Presets in banks:** a browser with search, category and tag filters, favourites, save / rename / delete, reordering, and import / export of
  presets and banks as files. The presets of the current bank are your host's programs. Only an Init preset is built in; more banks are shared as files.
- **Randomize and Mutate** (RND / MUT and the RANDOMIZE / MUTATE panel): a module tree with a trigger and a lock on each module. RANDOMIZE makes new
  values in a chosen style (optionally learned from your own presets) and can repeat a result from its seed; MUTATE borrows modules from your own
  presets (SWAP or CROSSOVER) and mutates the pattern. **GENERATE BANK** makes a numbered series of either as a bank.
- **Undo / redo** with history lists (Ctrl+Z, Ctrl+Y).

**Animate** (the strip above the transport row and the MORPH panel)
- **Macros:** eight named dials, each moving any number of continuous controls with its own range and direction. A macro at 0 changes nothing.
- **Morph pad:** four corner snapshots of the eight macro values, blended by a puck you drag or automate (Morph X / Y).
- **Animator:** moves the puck along one of twelve paths, locked to the host's bars (or free, in Hz). The path can be sized, stretched, turned,
  moved and flipped on the pad (EDIT SHAPE), always inside it, and its shape can be locked.
- Macros, snapshots and the animator are saved with the preset, automatable by the host where noted, and one undo step each.

**Everything else**
- **Level and loudness meters** for the input and output: peak (digital or true), RMS / VU with K-System modes, and EBU R128 loudness.
- **Accessibility:** full keyboard control, screen reader names, and a high-contrast theme.
- **In-app help:** a paged **guide** (a contents list, BACK / NEXT, written from a first-time point of view, with pictures of the real plug-in) and a ten-lesson **tutorial**, from SETTINGS > HELP.
  **F1** opens the guide at the page for the control under the mouse; right-click a knob > Help on this does the same. **POP OUT** moves the help into a window of its own, to put beside the plug-in or on another screen.
- **Colour roles:** cyan is channel 1, amber channel 2, green is everything else that lights up, purple is a macro and coral says something needs a look.
- **Debug report:** SETTINGS > HELP > SAVE DEBUG REPORT writes a JSON file and a formatted HTML page describing the plug-in, host, loaded preset (and what differs
  from it), every setting, the macros and the options, for bug reports. It holds no license key, user name or file path.
- A resizable editor (75% to 200%) that remembers its size; stereo in, stereo out.

## Quick start

**With the installer** (the easiest): download `UltraGate-<version>-Setup.exe` from the [Releases](https://github.com/j-mathes/UltraGate/releases) page and run it.
It asks whether to install for all users or just for you, lets you choose the folder for the VST3 plug-in (the standard VST3 folder is the default) and for the
Standalone, and offers the preset banks (Starter, Essentials, Explorations and Motion). The installer is not code-signed yet, so Windows may warn about an unknown publisher.

**By hand:** copy the `UltraGate.vst3` folder to `C:\Program Files\Common Files\VST3` (or to any folder your host scans for VST3 plug-ins).

Then rescan plugins in your DAW, insert **UltraGate** on a stereo track, press play, and click or drag in the step grid to draw a rhythm.

The [tutorial](TUTORIAL.md) walks through the interface step by step, and the plug-in has the same in its own **SETTINGS > HELP** tab (a guide and ten short lessons).

## Presets and banks

UltraGate has no download feature and makes no network requests. (The ABOUT tab has a button that opens this project's page in your web browser, only
when you click it; UltraGate itself never connects to the internet.) It ships with one preset, **Init**; banks are made and shared outside the
plug-in:

- **A bank folder** (a folder of `.ugpreset` files): press **FOLDER** in the preset browser (or BANKS > Open the presets folder), copy the folder
  into the folder that opens (`%APPDATA%\UltraGate\Presets`), then choose BANKS > Rescan the presets folder.
- **A `.ugbank` file**: BANKS > Import presets or a bank... (nothing is overwritten).

To make a bank yourself, `tools/make_bank.py` writes a `.ugbank` file or a bank folder from a short JSON description (see
`tools/example_bank.json`, and the tutorial's section 10).

```powershell
python tools/make_bank.py tools/example_bank.json --out banks
```

## The interface

| # | Area | What it does |
|---|------|--------------|
| 1 | Pattern 1-4 | Select the pattern to play and edit |
| 2 | Mode | Selected, 1>2, 3>4 or 1>4 |
| 3 | Route | Normal, Passthru or Bypass |
| 4 | AUTO / MIDI SW | Automatic pattern switching, MIDI pattern switching |
| 5 | Gate knobs | Attack, Decay, Shuffle, Gain |
| 6 | Step and tie grid | One row of up to 16 steps, two rows up to 32. Click or drag to paint, right-click to erase, Shift+click to fill every step of the pattern; the glowing cell is the playing step |
| 6a | Timing strip | Under the grid: time signature, tempo, step size and length. Its **v** button opens the timing panel (AUTO / FREE length, step size and feel, bar fit); it turns amber and opens by itself when something about the timing needs your attention |
| 7 | FX on/off | Click the DELAY, FILTER, MOD or EQ header to enable it |
| 8 | Effect knobs | Drag to change (Shift for fine), Ctrl+click to reset, right-click for a menu, double-click to type a value. A knob shows no number: point at its name and it turns into the value |
| 9 | Sync / time / x2 / DOT | Tempo-synced or free delay time and length multiplier |
| 10 | Channel | Gain, pan, LFO to pan, LFO rate (cyan = Channel 1, amber = Channel 2) |
| 11 | Macro strip | Eight macro dials and the MORPH button, which opens the pad and the animator |

The toolbar holds the preset selector (`<` "Bank / Preset" `>`; click the name to open the browser), SAVE, UNDO and REDO, RND (randomize, or MUT in Mutate mode; its arrow opens the RANDOMIZE / MUTATE panel), and
SETTINGS (six tabs: AUDIO, INTERFACE, TRANSPORT, METERS, HELP and ABOUT, with every option marked PER SESSION or PER USER). Under the effect channels are the macro strip and, under it, the timing row: in the
Standalone a transport (PLAY / STOP, tempo, TAP and time signature), in a host the host's tempo and signature. The footer
shows the version, a status line with the exact value while you drag a knob, and the input and output level meters.

## Building

You need:

- **Windows 10 or 11 (64-bit).**
- **Visual Studio 2022** with the **Desktop development with C++** workload. The free **Community** edition is enough, and so is the command-line-only
  **Build Tools for Visual Studio 2022**. (UltraGate is built with Visual Studio 2022 version 17.14; other versions are untested.)
- **CMake 3.22 or newer.** It comes with that workload.
- **Git.**
- **An internet connection for the first configure.** CMake downloads JUCE 8.0.4 (which includes the VST3 SDK) by itself, which takes a few minutes. Nothing else has to be installed.

In a *Developer PowerShell for VS 2022* (it has CMake on its path):

```powershell
git clone https://github.com/j-mathes/UltraGate.git
cd UltraGate
cmake -G "Visual Studio 17 2022" -A x64 -B build
cmake --build build --config Release --target UltraGate_VST3 UltraGate_Standalone
```

Output:

| Target | Path |
|--------|------|
| VST3 | `build\UltraGate_artefacts\Release\VST3\UltraGate.vst3` |
| Standalone | `build\UltraGate_artefacts\Release\Standalone\UltraGate.exe` |

### CMake options

| Option | Default | Effect |
|--------|---------|--------|
| `ULTRAGATE_ENABLE_LICENSE_CHECK` | `OFF` | When `ON`, the plugin passes audio through unprocessed unless a valid key file is found in `%APPDATA%\UltraGate` |
| `ULTRAGATE_BUILD_TESTS` | `OFF` | Builds the headless `UltraGateSmokeTest` executable |

Example: `cmake -B build -DULTRAGATE_BUILD_TESTS=ON`

### Tests

```powershell
cmake -B build -DULTRAGATE_BUILD_TESTS=ON
cmake --build build --config Release --target UltraGateSmokeTest
.\build\UltraGateSmokeTest_artefacts\Release\UltraGateSmokeTest.exe
```

The run ends with `ALL TESTS PASSED` on success. The same executable has a few tools:

| Command | What it does |
|---------|--------------|
| `UltraGateSmokeTest.exe --snapshot out.png` | Renders the editor to an image. Add `--standalone` and a panel flag such as `--presets-panel`, `--settings-panel`, `--randomizer-panel`, `--mutate-panel`, `--macros`, `--morph`, `--meters-panel`, `--two-rows`, `--help-panel` or `--tutorial-panel` (with `--help-page n` for the page) or `--high-contrast` (the `--snapshot` handling in `Tests/Generators.cpp` lists them all) |
| `UltraGateSmokeTest.exe --check-presets <folder>` | Lists the banks in a folder and checks that every preset in it loads |
| `UltraGateSmokeTest.exe --make-banks <folder> [--motion-only]` | Makes the generated banks (see [generated/README.md](generated/README.md)) |
| `UltraGateSmokeTest.exe --embedded-banks <folder>` | Writes the plug-in's built-in bank (Starter, with Init) as a folder of presets; the installer ships it that way |
| `UltraGateSmokeTest.exe --debug-report <file>` | Writes a sample debug report (`<file>.html` and `<file>.json`) from a throw-away library |
| `UltraGateSmokeTest.exe --help-images <folder>` | Makes the help's pictures (`<name>.png`: crops of the real plug-in with the control outlined); the app embeds `resources/help` |

### The installer

```powershell
installer\build-installer.ps1
```

builds the VST3, the Standalone and the test program, gathers everything the installer carries, checks that every preset it ships loads, and compiles
`dist\UltraGate-<version>-Setup.exe` (it prints the file's SHA-256). It needs [Inno Setup 6](https://jrsoftware.org/isinfo.php) (`winget install JRSoftware.InnoSetup`). It also
fetches Microsoft's Visual C++ runtime installer once, checking Microsoft's signature, to carry inside the installer for PCs that lack the runtime; this happens when the
installer is built, and the installer itself makes no network requests. `installer\Test-Installer.ps1` tests the result with silent installs into a throw-away folder (it
never touches your real VST3 folder or presets) and ends with the number of failed checks.

The project's address is written once, in `Source/ProjectInfo.h`; the plug-in's vendor URL and the installer read it from there.

### Continuous integration and releases

GitHub Actions (`.github/workflows`) builds UltraGate on Windows for every push to `main` and every pull request, runs the tests, builds and tests the installer, and
validates the VST3 with [pluginval](https://github.com/Tracktion/pluginval) at strictness 5. Pushing a tag such as `v1.0.0` (the version in `CMakeLists.txt`, with a
section for it in the CHANGELOG) runs the same checks and then publishes a release with the installer, a zip of the VST3 and `SHA256SUMS.txt`.

## Versioning

UltraGate uses [Semantic Versioning](https://semver.org/) (`MAJOR.MINOR.PATCH`). From 1.0.0 on, what you have saved keeps working: parameter IDs, the preset and bank
file formats (version 2, with older files read and converted) and the saved session format do not change in an incompatible way within 1.x; anything that would
break a saved session or preset waits for 2.0.0. Fixes and additions come in 1.x.y and 1.x.0. The versions before 1.0.0 were pre-releases.

- The version is set in one place: `project(UltraGate VERSION x.y.z ...)` in [CMakeLists.txt](CMakeLists.txt).
- It is used for the plugin version reported to the host, the footer and ABOUT panel in the editor, and the binary's version info.
- Changes are recorded in [CHANGELOG.md](CHANGELOG.md).

Saved sessions and presets store parameters by ID (`p000` to `p384`: the first 113 are the gate and effect parameters, the rest are the pattern cells, the macros, the morph
puck and the animator switch). IDs never change, and a new parameter takes the next free ID. Renaming or removing one breaks existing sessions, so treat
such a change as a breaking one.

## Project layout

| Path | Contents |
|------|----------|
| `Source/` | Plugin source: processor, gate sequencer, DSP, preset library, macros and animator, editor and controls |
| `Tests/` | The headless smoke test (`SmokeTest.cpp` starts it; the tests are in one file for each area, `TestSupport.h` is what they share, `GoldenTests.cpp` holds the golden output), the commands that make pictures and reports (`Generators.cpp`), and the generator behind the generated banks. `ctest -C Release` in the build folder runs the suite |
| `resources/banks/` | Built-in preset banks (`.ugbank`), embedded into the plugin at build time |
| `generated/` | Banks made with the Randomizer, kept for later use (see its README) |
| `tools/` | Developer scripts, such as the bank generator |
| `installer/` | The Windows installer: the Inno Setup script, the script that builds it and the one that tests it |
| `docs/` | The plans behind the Randomizer, Mutate, Animate and the timing work, the colour report, and `images/` used by the documentation |

## License

UltraGate is free software: you can redistribute it and change it under the terms of the
[GNU Affero General Public License](LICENSE), version 3 or (at your option) any later version. Copyright (C) 2026 Jared Mathes.
Every source file carries an SPDX header. If you share a copy or a changed version, or let others use one over a network, you must offer them its
source under the same licence. The source of every release is at <https://github.com/j-mathes/UltraGate> (each release is a tag there), and the plug-in's
ABOUT tab links to it.

- UltraGate is built on [JUCE](https://juce.com) 8.0.4, used under its AGPLv3 option, and on the VST3 SDK it bundles (used under the GPLv3). The
  libraries and their licences are listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
- The preset banks (`resources/banks`, `Tests/fixtures`) are UltraGate's own: they were made with the plug-in's Randomize function and GENERATE BANK,
  then checked for clipping and audibility. They are under the same licence.
- There is no warranty, as the licence says. VST is a trademark of Steinberg Media Technologies GmbH.

## More documentation

- [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md): the licence and what is built in
- [CONTRIBUTING.md](CONTRIBUTING.md): how to build, test and send a change; [SECURITY.md](SECURITY.md): how to report a security problem
- [TUTORIAL.md](TUTORIAL.md): using the plugin
- [CHANGELOG.md](CHANGELOG.md): what each version changed
- [ENHANCEMENTS.md](ENHANCEMENTS.md): what is done, what is left, and how it was built
- [PLAN_generators.md](docs/PLAN_generators.md) and [PLAN_timing.md](docs/PLAN_timing.md): the plans behind the Randomizer, Mutate and Animate, and the tempo and time signature work
