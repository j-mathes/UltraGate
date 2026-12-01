# Contributing to UltraGate

Thank you for looking. UltraGate is free software under the [GNU Affero General Public License, version 3 or later](LICENSE), and contributions are welcome:
bug reports, fixes, presets and banks, documentation, and ideas.

## Reporting a problem

Open an [issue](https://github.com/j-mathes/UltraGate/issues/new/choose). The fastest way to a fix is the debug report: in UltraGate open
**SETTINGS > HELP > SAVE DEBUG REPORT** and attach the two files it makes. They describe the plug-in as it is now (the loaded preset and what differs from it, every
setting, the macros, the morph and the animator, the options and the undo history) and hold no license key, user name, computer name or file path.

For a security problem, please follow [SECURITY.md](SECURITY.md) instead of opening a public issue.

## Building and testing

[README.md](README.md#building) has the requirements and the commands. In short, with Visual Studio 2022 (the free Community edition is enough), CMake and Git:

```powershell
cmake -G "Visual Studio 17 2022" -A x64 -B build -DULTRAGATE_BUILD_TESTS=ON
cmake --build build --config Release --target UltraGate_VST3 UltraGate_Standalone UltraGateSmokeTest
.\build\UltraGateSmokeTest_artefacts\Release\UltraGateSmokeTest.exe
```

The test run takes about half a minute and ends with `ALL TESTS PASSED`. It never touches your real settings or presets: it works in temporary folders.
Please run it before you send a change, and add or update a test for what you change. A pull request is built and tested on GitHub too (the same build, tests, installer and pluginval checks).

- **Golden tests** (`Tests/GoldenTests.cpp`) hash the audio the plug-in makes, the timing, and what the Randomizer, Mutate and GENERATE BANK produce. A change that is
  *meant* to change the sound or the generated presets will fail them; run once, copy the new value that is printed (`golden <name> 0x...`) into `kGolden`, and say in
  your description why the output changed. A change that is *not* meant to change them must leave them alone.
- The `--snapshot` command of the test program renders the editor to a picture, which is the easy way to check a change to the interface (see the README).

## What a good change looks like

- **Small and focused.** One thing at a time. For a big change, open an issue first to talk it through.
- **In the style of the code around it**: C++17, JUCE conventions, braces on their own lines, a space before the parenthesis of a call. Comments say *why*, and only where the
  code needs it.
- **Real-time safe.** Keep the audio thread free of allocation and of anything that can wait.
- **Windows first.** UltraGate is built and tested for 64-bit Windows (VST3 and Standalone). Other platforms are not supported yet.
- **No network.** UltraGate makes no network requests, and that is a promise to its users. A change that adds one will not be accepted.
- **New dependencies** need a talk first: everything built into UltraGate has to be compatible with the AGPL and listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
- **Every source file starts with an SPDX header**:

  ```cpp
  // SPDX-License-Identifier: AGPL-3.0-or-later
  // Copyright (C) 2026 Your Name
  ```

  You keep the copyright of what you write. By sending a change you agree that it is released under AGPL-3.0-or-later like the rest of the project.
- **Record it** in [CHANGELOG.md](CHANGELOG.md) under "Unreleased", in the words a user would use.

## Presets and banks

Banks are shared as files (see the README). To send one, open an issue or a pull request with the `.ugbank` file, and say that you made it yourself and that it may be released
under the same licence. `tools/make_bank.py` makes a bank from a short JSON description, and `UltraGateSmokeTest.exe --check-presets <folder>` checks that every preset in a folder loads.

## Sending a pull request

1. Fork the repository and make your change on a branch.
2. Build, run the tests, and look at the result with `--snapshot` if you changed the interface.
3. Open the pull request. The template has a short checklist.
