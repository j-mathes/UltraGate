# Changelog

All notable changes to UltraGate are recorded here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow
[Semantic Versioning](https://semver.org/).

## 1.0.0

The first stable release. It is the 0.47.5 plug-in (a 16-step gate of up to 32 steps with four patterns, any tempo and time signature, two effect channels, presets in banks, the Randomizer, Mutate and GENERATE BANK, macros, the morph pad and the animator, the help and tutorial, the debug report)
with an installer, a public repository and continuous integration. From here, parameter IDs and the preset, bank and session formats keep working through 1.x (see the README's Versioning section).

### Changed (preparing the public repository; no change to the sound or the files)
- **The project's address is in the program.** `Source/ProjectInfo.h` holds it once; the ABOUT tab has a VIEW SOURCE ON GITHUB button that opens it in your web browser only when you click it (UltraGate itself still makes no network requests, and the tab says so), the
  plug-in's vendor URL and copyright text, the installer's Apps & features links, the README, the notices and the debug report's footer point at it, and the HELP tab says to attach the debug report to an issue. The binaries now carry their copyright text.
- **An installer** (`installer/`, Inno Setup): the VST3 and the Standalone each go in a folder you choose (all users or just you, with a check that the folder can be written and a restart with administrator rights when it cannot), the four preset banks go in
  `%APPDATA%\UltraGate\Presets` (when a bank is there already you choose between keeping your presets, replacing the shipped ones and installing none), Microsoft's Visual C++ runtime is installed only when it is missing, and the uninstaller never removes presets.
  `installer\build-installer.ps1` builds and stages everything and compiles it; `installer\Test-Installer.ps1` tests it with silent installs into a throw-away folder.
- **GitHub Actions** (`.github/workflows`): `ci.yml` builds on Windows (Visual Studio 2022), runs the tests, builds and tests the installer and validates the VST3 with pluginval (version and checksum pinned) for every push to `main` and every pull request; `release.yml` publishes a release (installer, VST3 zip, `SHA256SUMS.txt`, the CHANGELOG section as notes) when a `v<version>` tag is pushed and the tag, `CMakeLists.txt` and the CHANGELOG agree. Dependabot keeps the actions up to date. Not run on GitHub yet.
- **Ready for contributors.** The README has a quick start for the installer and for building (Visual Studio 2022 Community is enough; nothing else has to be installed, because CMake fetches JUCE) and a section on the installer. New: `CONTRIBUTING.md` (building, testing, the golden tests,
  what a good change looks like), `SECURITY.md` (private reporting), a bug-report form that asks for the debug report, a feature-request form, a pull-request checklist and `.gitattributes`. A fresh clone of the repository builds (VST3, Standalone and tests, in about two minutes) and passes the tests.
- **The design specifications are no longer in the repository.** The two documents written for the first versions (a DSP one and a UI one) are kept privately. The comments in the code that pointed at them now say what they mean themselves, and the few
  phrases that referred to where the first parameter set came from now say "legacy". The planning notes (`PLAN_generators.md`, `PLAN_timing.md`) and the colour report (`UI_COLOR_REPORT.md`) moved to `docs/`.

## 0.47.5
### Changed (internal; refactoring pass, continued; no change to the sound or the files)
- **1. The generators are under golden test, and split.** The smoke tests now also hash what the Randomizer makes for 11 sets of options (default, from a sound, all modules with types, wide reach with a style, three ways of combining styles, half
  amount, patterns with Euclidean steps, 7/8 with pattern 3, and LEARN FROM MY LIBRARY), what Mutate makes for 7 (swap, crossover with and without a chosen partner, half divergence, effects only, patterns, 7/8), a learned profile, and a whole
  GENERATE BANK of each kind (names, categories, tags, descriptions and every value) and the profiles the fixture library teaches. Changing one constant in the Randomizer or in Mutate now fails them. With that in place `Mutator::mutate`
  (230 lines) is split into `swapModules`, `keepAnEffectOn` and one function for each way a pattern changes (flip, rotate, thin, fill, take another preset's pattern), and `Randomizer::learnProfile` (130 lines) into `observeGate`,
  `observeChannel` and `observePatterns`. The hashes are unchanged.
- **2. `PresetLibrary.cpp` is four files.** The 1,526 lines are now `PresetLibrary.cpp` (folders, banks, order, saving: about 690 lines), `PresetFormat.cpp` (what is in a preset, `bank.json` and `banks.json`, and how they are read and written),
  `PresetScanCache.cpp` (the cache that keeps a scan from reading every file again), `PresetBundles.cpp` (`.ugbank` bundles, the built-in banks, repairing ids, import and export) and `PresetLibraryInternal.h` for what they share. The public `PresetLibrary.h` is unchanged,
  and the code moved line for line.
- **3. Dead code and static-analysis sweep.** `clang-tidy` (unused declarations, redundant code, missing `override`/`const`, needless copies) over all of `Source` found very little. Removed four functions nothing called (`getMaxDelay`, `MotionTimer::isRunning`,
  `MacroStrip::showMenuFor`, `TimingStrip::getLengthButton`), marked the two `setName` overrides in the save and bank-name pages as `override`, and made `MetersPage::paintLevel` const.
- **4. Two more parts of the editor have their own classes.** `PanelForms` (`PanelForms.h/.cpp`) now holds SAVE, SAVE AS, PRESET INFO, NEW BANK, RENAME BANK, BANK NOTES and GENERATE BANK: what they ask the processor, what the footer says,
  and how each one leaves. `MacroAssigner` (`MacroAssigner.h/.cpp`) holds arming a macro, clicking knobs to assign them, and the macro items of a knob's right-click menu (with the range call-out). The panel titles are constants in `ug::panels`.
  `PluginEditor.cpp` is 1,522 lines (from 1,881). The tests pass; 15 of the 22 snapshots are byte-identical, and the others only differ in the animated meters and the Randomizer's dice.
- **5. The test suite is tidier and faster (about 45 s to 29 s).** Most fixed `pump (ms)` waits are gone: `eventually ([&] { CHECK (...); })` runs its checks again, with the message loop and timers running between, until they all hold (at most 3 s),
  and only reports the last try, so a state that never shows still fails with the check that failed. `openEditor (processor)` and `settle()` replace the twelve copies of create, size and wait. A wait that is the test (nothing happens, a double-click
  timeout) is still a `pump`. The longest tests are split along their own sections: `testAnimatorEngine`, `testRandomizerEngine`, `testTwoRowGridAndTimingStrip`, `testGenerateBank`, `testStandaloneTransport`, `testHelpGuideAndViewer` and
  `testDriveOversampling` are now cut into 46 functions, with the same checks in the same order.
- **6. Smaller items.** `DebugReport.cpp` (1,007 lines) is two files: the data (`DebugReport.cpp`: what is read from the plug-in, the JSON, and writing the files) and the page (`DebugReportHtml.cpp`: the HTML sections). The report's JSON and HTML are identical
  to before once the times and ids are masked. The four text styles that come back everywhere are named, `bodyFont()` (fields, 12), `noteFont()` (hints and messages, 11), `labelFont()` (11, bold) and `captionFont()` (10, bold), and replace 46 `uiFont (...)` calls in 18 files;
  the pictures are unchanged (14 of 22 byte-identical, the rest differ only in animated meters and dice). `PluginEditor.cpp` no longer includes six headers it stopped using. Not done: a precompiled header, because `PluginProcessor.h` is included by only nine files and the gain would be small.

## 0.47.4

### Changed (internal; refactoring pass, no change to the sound or the files)
- **Phase 0: golden output.** The smoke tests now render 14 fixed sounds (the default sound and the Randomizer's results for 12 seeds, in several time signatures, block sizes and with macros, morph and animator moving) and hash every output sample, and run
  5 series of timing changes (size, feel, length, FREE, shortened last step) over randomised patterns in 5 time signatures and hash every parameter after each change. A refactoring that changes one bit of what the plug-in plays, or one cell of what a
  timing change leaves, now fails a test. (Checked: changing one EQ constant by half a hertz fails all 14 sound hashes.) Three compiler warnings in the tests were fixed.
- **Phase 1: the test runner is split.** `Tests/SmokeTest.cpp` (11,360 lines, one `main()` with 71 blocks) is now 13 files by area (`CoreTests`, `PresetLibraryTests`, `LayoutTests`, `MeterTests`, `DspTests`, `RandomizerTests`, `MacroTests`,
  `HelpTests`, `PanelTests`, `BankGenerationTests`, `TransportTests`, `PatternTimingTests`, `EditorTests`), each test a named function that runs in the order it had, plus `GoldenTests`, `LicenseTests`, `TestSupport.h/.cpp` (the
  CHECK macro, the fake playhead, helpers and the `TestEnv` the tests share) and `Generators.cpp` (`--snapshot`, `--help-images`, `--help-window`, `--debug-report`, `--check-presets`, `--make-banks` are unchanged). All 2,265 checks moved
  unchanged, and the golden hashes are identical. A failed check now names its file. Temporary files and folders have a random name (not the time in milliseconds), `ctest -C Release` runs the suite, and the CMake list of test sources is explicit.
- **Phase 2: the persistence layer.** `PresetLibrary`: the preset data types are in `PresetTypes.h` (so `UndoHistory.h` no longer pulls in the whole library), every JSON file is written by one function, and `readFile` and `parseBundle` are
  split into the steps they were made of. `Settings` keeps one list of settings (the cache holds the same `Values` it hands out, instead of a second copy of every field) and names the elements of its file once. The debug report's HTML page is made by
  one function for each section (the page is byte-for-byte what it was, checked on a sample), and GENERATE BANK's `generateBank` is split into checking the request, gathering the Mutate sources, opening the bank and describing a preset.
- **Phase 3: the editor and the panels.** `PluginEditor.cpp` is a fifth shorter (2,335 to about 1,880 lines): the history menu, the LEGACY tag, the motion timer and the macro range call-out are in `HistoryMenu.h`, `EditorParts.h` and `MacroRangeEditor.h`;
  the help (over the plug-in, in its own window, dock back, close) is `HelpPresenter`; the import, export, SAVE DEBUG REPORT and restore dialogs are `LibraryFiles`; `showPanel` is a short dispatcher and one function for each panel.
  `SettingsPage` has its own header and its constructor is one function for each tab (`NudgeSlider` and `TempoSlider` are in `NudgeSlider.h`, so the Randomizer, GENERATE BANK and the transport bar no longer include the settings page), and the four small
  forms share `form::setUpButton` (`FormHelpers.h`). `MorphPad::paint` is split into background, corners, animator, shape frame and puck. The meters' loudness target has a theme colour (`loudnessTarget`: unchanged in the standard palette, a
  lighter violet in high contrast like the macros). The 21 panel snapshots are pixel-identical to before apart from the ones that move (meters, the Randomizer's seed).
- **Phase 4: the processor and the audio code.** `processBlock` is a short function that calls what it was made of, in the same order: `readBlockTiming`, `publishBlockTiming`, `beginProcessing`, `collectMidiNotes` and `renderSamples`. `changePatternTiming`
  is a pure `planTimingChange` (what the settings become), `timingUndoName` and the part that applies it; `setStateInformation` finds the session's preset in `presetOfSession`. `ParameterSpec` keeps the parameter model, and the layout
  that the host sees (`ParameterLayout.h`) and the wording of the undo list (`UndoWording.h`) have their own files, so `ParameterSpec.h` no longer includes the whole of JUCE's audio processors. The gate's 6 ms and 5 ms, the delay's 2 s, the EQ's three corners and
  the LFO increments are named constants with the same values. The 14 golden sound hashes and 5 timing hashes are unchanged, so the sound is bit-for-bit what it was.

Left alone on purpose: the meter analyser's percentile scans (a possible CPU spike, but measuring and changing it would alter the readings), and the macro layer's publication to the audio thread (one atomic at a time, so the audio thread can briefly
see half an edit; a double buffer would be a design change, not a refactor). `ChannelChain::reset` stays without `noexcept` because it allocates the delay line.

### Fixed (found by the refactoring scan)
- **A rename that fails halfway puts everything back.** Renaming a preset changes three things (its place in the bank's play order, its file name and the name inside the file). The order is written first and a step that fails undoes the steps before it, so the
  preset is never left with a new file name and an old name inside, or loses its place in the order. (Before, those two writes were not checked.)
- **Importing a bank says when its play order could not be saved.** The presets are added, and the message says they are listed by name.
- **A settings file that cannot be written is noticed.** The setting still applies until the plug-in is closed; `Settings::lastSaveFailed()` says so, and the debug report's PER USER options then have `settingsSaveFailed` (only then).
- **GENERATE BANK says what was written when a preset cannot be saved** halfway through a batch ("The 3 presets before it were written to the bank ...").

## 0.47.3

### Added
- **Licence.** UltraGate is released under the **GNU Affero General Public License v3** (`LICENSE`, copyright Jared Mathes), the licence JUCE's open-source option requires, for the code, the documentation, the help and
  its pictures. `THIRD_PARTY_NOTICES.md` explains why and lists what is built in (JUCE 8.0.4, the VST3 SDK under the GPLv3, zlib, libpng, libjpeg, FLAC and Ogg Vorbis).
- **Licence information everywhere it is needed.** Every source file carries an SPDX header (`AGPL-3.0-or-later`, copyright Jared Mathes); SETTINGS > ABOUT has a licence paragraph; the README has a License
  section; and the preset banks are recorded as UltraGate's own (made with the Randomizer and GENERATE BANK, then checked for clipping and audibility).

## 0.47.2

### Changed
- **Headings are white or light grey, not pale green.** In the help the pale-lime headings ("START HERE" in the contents, "The toolbar" in the text) sat next to the green control names and were hard to read. Page
  headings are white, section headings (the contents, the settings tabs, the Randomizer) light grey, and the green is kept for control names, bullets and step numbers. The pale tint is now only the step grid's
  ties and bar lines, favourites and locks.

## 0.47.1

### Changed
- **The help is back over the plug-in as it was in 0.46.0 (contents list on the left, a card on a dimmed backdrop), and PIN is gone.** The pinned card covered too much of the plug-in. In its place there is
  **POP OUT**: the help moves into a window of its own that you can drag beside the plug-in or onto another screen and resize, while the plug-in stays fully usable. **DOCK BACK** (in the window) puts it
  over the plug-in again, closing the window closes the help, **F1** over a control turns the help window to that page without taking the keyboard, and Esc in the plug-in leaves the window alone. The window opens
  beside the plug-in the first time and remembers where it was; the help opens the way you used it last (per user).
- Test flag: `--help-window <png> [page] [width height]` takes a snapshot of the help as it looks in its window. `--help-pin-right` and `--help-pin-left` are gone.

## 0.47.0

### Changed
- The meters' row label **LEVEL** was drawn smaller than **LUFS**, **IN** and **OUT**: the label font was set once and the first row then changed it for the second. All the labels are the same size now, and the label column is a little wider so that "LEVEL" fits (the bars lose a few pixels).
- **Colours now have one meaning each.** Cyan and amber used to be channel 1 and channel 2 and also the colour of lit buttons, the step cells, the ties, the toolbar and the panels. Now **cyan is channel 1** and Cyan and amber used to be channel 1 and channel 2 and also the colour of lit buttons, the step cells, the ties, the toolbar and the panels. Now **cyan is channel 1** and
  **amber is channel 2** (and the gate knobs and the meters keep them), and everything else that lights up is **green**: the toolbar and pattern buttons, the step grid (steps green, ties and bar lines pale
  green), the timing strip, the panels, sliders, the focus ring and the logo. **Coral** is for "this needs a look" (the timing strip's outline and badge, the LEGACY tag, a preset number past the host's list)
  and **purple** stays macros. The high-contrast theme has brighter versions of the new colours, and the debug report's page uses them too. See UI_COLOR_REPORT.md.
- The help's page text is laid out for the width the scrollbar leaves, so the right edge of a long page is no longer hidden under it.

### Added
- **Pictures in the help.** 22 crops of the real plug-in, with the control the page is about outlined in white, on most pages of the guide and tutorial (the window, the step grid, the gate knobs, the timing strip
  and panel, the patterns, the effect cards, the toolbar, the presets browser, the Randomizer, the macro strip, the MORPH panel, the transport, the meters and the settings). They are embedded in the plug-in
  (`resources/help`) and made by `UltraGateSmokeTest --help-images resources/help`, so each release shows the current look.
- **PIN.** The help can be pinned as a narrow card at the right (or left) edge of the plug-in. The plug-in stays usable next to it, clicking outside the card does not close it, CONTENTS is a menu, F1 over a
  control turns the page to that control, and UNPIN puts it back over the whole window. The side button swaps sides. How it sits is remembered (per user).
- Test flags: `--help-images <folder>`, `--help-pin-right` and `--help-pin-left` for the help snapshots.

## 0.46.0

### Changed
- **The help is now a paged guide, not a wall of text.** It used to be one block of small text that shrank to fit and ran off the card. It is now a window with a **contents list** on the left, one short page at a
  time on the right (it scrolls when a page is long), **BACK** and **NEXT** with "Page 3 of 25", and a **CLOSE** button (Esc, or a click outside, also close it). The text was rewritten from a first-time
  point of view: what UltraGate is, a tour of the window, knobs and buttons, then the step grid, gate knobs, timing, patterns, route, the effects, presets, undo, the Randomizer and GENERATE BANK, macros, the
  morph pad, the animator, the transport, meters, settings, the keyboard and what to do when something is wrong (25 pages).

### Added
- **A tutorial** next to the guide (the **TUTORIAL** tab, or SETTINGS > HELP > OPEN TUTORIAL): ten short lessons with numbered steps to follow with the plug-in open, from hearing the gate and drawing a rhythm to
  patterns, echo and filter, saving, macros, the morph pad and the dice.
- **F1** opens the guide at the page for the control under the mouse (the toolbar buttons, the gate knobs, the step grid, the timing strip, the pattern strips, ROUTE, the effect cards, the macro strip, the
  transport row and the meters). A knob's right-click menu has **Help on this**, and a macro name's menu has **Help on macros**.
- SETTINGS > HELP has **OPEN HELP GUIDE** (was OPEN FULL HELP) and **OPEN TUTORIAL**.
- Test flags: `--help-panel` and `--tutorial-panel` snapshots, with `--help-page n`.

## 0.45.1

### Fixed
- **1>2, 3>4 and 1>4 pattern chains could skip, repeat or jump back when SHUFFLE was above 0.** When the bar line fell inside an audio block (it nearly always does), the position ran past the end of the cycle and
  the shuffle pulled the first step of the new bar back into the last step of the old one. The step change, and with it the pattern chain, then ran again on every sample until the shuffle delay was over, so the
  pattern that played was down to chance (for example 1, 1, 1, 2, 1, 2, 2, 2, 2, ...) and the last step was triggered twice. The position is now wrapped into the cycle, so the chain advances exactly once per bar
  and a test checks it with the Standalone's block size. A step grid with no shuffle was not affected.

## 0.45.0

### Added
- **SAVE DEBUG REPORT** (SETTINGS > HELP). Asks for a name and saves two files with it: a formatted `.html` page and a `.json` file with the same data. They describe this instance as it is now: the plug-in
  version, host, system and audio settings, the timing, the loaded preset with every setting that differs from it (what the `*` means), all settings with readable values and macro effects, the four
  patterns, the macros, the morph snapshots and the animator, the options, the banks in the library, and the undo history. They hold no license key, user name, computer name or file path, so they can
  be attached to a bug report. The HTML needs no scripts or network and ends with the JSON in a collapsed block.
- `UltraGateSmokeTest --debug-report <file>` writes a sample report.

## 0.44.0

### Added
- **Shape the animator's path.** The MORPH panel has a new strip under the macros: **SIZE**, **STRETCH**, **ROTATE**, **MOVE X**, **MOVE Y** and **START** dials, **FLIP** and **RESET**. The path is flipped, stretched,
  made smaller, turned and moved on the pad and always stays inside it (SIZE is a share of the largest it can be at that stretch and rotation, and MOVE a share of the room that is left, so the puck never leaves the
  pad). START says where on the path a trip begins. The twelve path buttons still show the paths as they are drawn.
- **EDIT SHAPE** puts a dashed frame with two handles on the pad, and the pad then edits the shape instead of moving the puck: drag the path to move it, the square handle to size and stretch it (Shift keeps the
  proportions), the round handle to turn it (Shift: steps of 15 degrees), the wheel to size it, double-click to put it back. It stays on while the panel is closed and opened.
- **LOCK SHAPE** locks the shape against accidents: the handles, the dials, FLIP and RESET then do nothing. The lock is saved with the preset.
- The shape and the lock are saved with the preset, the bank files, the session and the undo history (optional keys in the `"animator"` object: `size`, `stretch`, `rotate`, `moveX`, `moveY`, `start`, `flip`, `locked`, written
  only when they are not as they are drawn), and a drag of the pad or of a dial is one undo step. A preset without them plays exactly as before.
- The note at the bottom of the MORPH panel is gone (the Help and the tutorial say it); the macro columns are a little shorter to make room for the strip.

## 0.43.1

### Changed
- **The knobs show no number**, as on a synthesizer: point at the **name under a knob** and it turns into the value, and it also does while you drag the knob. It is the value that is set; on a
  knob that a macro drives, the dot on the purple ring is where the macro has taken it (the number used to stay at the set value while the sound moved, which looked as if nothing was happening).
  The macro dials in the MORPH panel keep their numbers. Pointing at a knob still shows its name and value in the tooltip, and the status line shows the exact value while dragging.

## 0.43.0

### Added
- **The animator.** The MORPH panel now has an **ANIMATOR** that moves the puck along a path by itself. Twelve **paths** (square, circle, triangle, diagonal, wave, multi-wave, figure eight, two
  Lissajous curves and three roses), each a closed loop drawn on the pad with a fading trail behind the puck, a **REVERSE** switch, and a **speed**: with **SYNC** a trip takes 1/4 to 32 bars of the
  time signature, without it a rate from 0.02 to 5 Hz (dragging the slider is one undo step). **FOLLOW** is locked to the host's bar position while it plays (a loop, a jump or an offline render
  always gives the same movement) and free-running while the host is stopped (in the Standalone, the footer's transport counts as the host); **RETRIGGER** starts the path again when the pattern
  changes or the transport starts; **FREEZE** holds the puck. While the animator is on the pad and the keys leave the puck alone, and switching it on switches the morph on.
- **Animator** is a host parameter (p384, automatable, off by default; `kNumParams` is now 385), so it is saved with the preset and covered by undo. The path, direction, speed, SYNC and mode are saved
  with the preset, the bank files, the session and the undo history (an optional `"animator"` object inside the `"macros"` block, so an older UltraGate ignores it and a preset without it plays as before).
- The corner numbers inside the pad are gone (the numbers by the dice and store buttons say which corner is which).
- Smoother movement on screen: while the animator is on, the macro strip's dials and the marks on the driven knobs refresh at 30 Hz (they were on the editor's 10 Hz timer) and the MORPH panel at 30 Hz
  (15 Hz otherwise); the pad keeps the path it draws instead of building it again on every repaint. Nothing runs faster while the animator is off.
- RANDOMIZE, MUTATE and GENERATE BANK leave the animator as it is (MUTATE does not count a preset that differs only in the animator switch as another sound).
- **A third generated bank, UltraGate Motion** (in `generated/`, kept for later use like the other two): 127 presets of Essentials-style sounds that move by themselves. Each has the default macros, four random
  morph snapshots (macros 1 to 7 follow the puck; Gain stays put so the loudness does), and the animator running one of the twelve paths (forwards or reversed, mostly synced to 1/2 to 8 bars, some free-running,
  most locked to the bar and some restarting with the pattern). Besides the usual tests (audible, no clipping, really gates) every candidate was also played with the puck held on each of the four corners and
  had to be audible and not clip there. `UltraGateSmokeTest --make-banks <folder> --motion-only` makes just this bank and leaves the other two exactly as they are; its names avoid theirs.
- Starting playback (`prepareToPlay`) now starts the animator's path again, with the puck where the path begins (this also makes a bank render the same every time).

## 0.42.0

### Added
- **The MORPH panel.** A **MORPH** button at the right end of the macro strip opens a panel with a square XY pad. Its four corners each hold a **snapshot** of the eight macro values, and the
  **puck** plays the blend: each macro takes the mix of the four corner values, weighted by how close the puck is to each corner. Click or drag on the pad to place the puck (arrow keys
  move it, Shift moves it finely, **1** to **4** jump to a corner); the first drag switches the morph on, and the whole drag is one undo step. Beside each corner are two buttons:
  the **dice** draws random values for that corner, and the **store** button keeps the macro values as they are now. Each macro has a **MORPH switch** under its dial: off, the puck leaves that
  macro alone. A macro the puck drives shows the blended value on its dial (in the panel and in the strip) and its dial is switched off. **ALL ON**, **ALL OFF** and **CLEAR SNAPSHOTS**
  complete the panel, and a power button turns the whole morph on and off. The pattern is not morphed.
- **Morph X and Morph Y** are host parameters (automatable, shown as a percentage, default 0), so the puck can be automated; they are saved with the preset and covered by undo.
- Snapshots, the morph switches and the on/off state are saved with the preset, the bank files, the session and the undo history (an optional `"morph"` object inside the `"macros"`
  block, so an older UltraGate ignores it and a preset without it plays as before). Snapshot values are kept to four decimals, so a saved preset does not look modified.
- RANDOMIZE, MUTATE and GENERATE BANK leave the morph as it is (MUTATE does not count a preset that differs only in the puck position as another sound).
- `--morph` snapshot flag for the test program.

## 0.41.0

### Added
- **Macros.** Eight named macro dials in a strip above the transport row. A macro drives any number of continuous controls (the gate's attack, decay, shuffle and gain, and for each channel the
  delay feedback and level, the filter cutoff, resonance and LFO depth, the mod rate, depth and width, the EQ, the channel gain, pan and LFO to pan), each with its own **range and direction**:
  the control's value is what you set plus the range times the macro, kept inside its travel, so a **macro at 0 changes nothing**, a preset without macros plays as it always did, and assigning
  a control does not change what you hear. A control has one macro. **Assign** by clicking a macro's name (it lights up) and then the knobs (click a driven knob again to take it away; Esc
  or the name again stops), or right-click a knob > Assign to macro. A driven knob shows the macro's number, a ring for its range and a dot for where it is now; pointing at a macro
  highlights what it drives. Right-click a driven knob > Set the range (a slider, one undo step for the drag) or Remove. Double-click (or F2) renames a macro; right-clicking one has
  DEFAULT MACROS (Decay, Shuffle, Cutoff, Reso, Delay, Feedback, Delay 2, Gain) and Clear all macros. The macro values are host parameters (`p374` to `p381`).
- The names, assignments and macro values are **saved with a preset** (an optional `"macros"` block in the preset and bank files, so older presets and older versions are unaffected) and with
  the session; the preset shows a * when any of them changes, loading a preset brings its macros (or none), and every change is one undo step (the undo list says "Macro names and
  assignments"). Import, export, rename, move, "new format" copies and GENERATE BANK keep them.
- Help paragraph, TUTORIAL section 12, the `--macros` snapshot flag.

### Changed
- The window is 34 px taller (802 x 654 for a pattern of up to 16 steps, 680 for a longer one) for the macro strip; the transport row now sits level with the top row of the meters. A saved
  window size keeps its width and gets the new height.
- The parameter count is 382 (the macros are `p374` to `p381`). Everything that treated "the rest after the pattern cells" as cells (the pattern listeners, the patterns' lock-free masks)
  stops at the macros.
- MUTATE does not count a preset that differs from the current sound only in its macro values as another sound.

## 0.40.0

### Added
- **GENERATE BANK works in MUTATE mode.** Each preset of the batch is a different mutation of the current sound (one seed each, start seed, +1, +2, ...), made from the other
  presets of the SOURCE (the whole library or the loaded preset's bank, limited to the chosen categories, never the loaded preset). The sources are gathered once before
  anything is written, so the new presets are never sources of each other. With CROSSOVER each preset has its own partner, named in its description. The category stays the
  starting sound's, the tags are "Generated" and "Mutated", and the form says what the batch will do. When there is nothing to take from the batch stops with the reason and
  makes no bank.
- **LEARN FROM MY LIBRARY** (OPTIONS tab, Randomize mode). A chosen STYLE can use ranges learned from *your* presets of that category instead of the built-in ones: every band
  is the 10th to 90th percentile of what the presets hold (an effect's settings count only where the effect is on; the pattern's density and ties come from the steps in a bar of
  4/4) and every chance (shuffle, synced delay and LFO, each effect on, the pattern chain) is how often your presets do it. A category needs **at least 8 presets**; with fewer it
  keeps the built-in ranges. A note beside the button lists what was learned and what has too few presets. The safety limits still hold. RND and GENERATE BANK both use it
  (a batch learns once, before it writes). The option is saved per user.

### Changed
- The form's note says "RANDOMIZE / MUTATE panel"; `GenerateRequest` has `mutate` and `mutateSettings`, and the code that gathers the sources (`collectMutateSources`) is shared with
  the plug-in's Mutate action.

## 0.39.0

### Added
- **The Mutate engine.** `Mutator.h/.cpp` makes a sound from the presets that are already in the library, as Massive XL's Mutator does,
  with the Randomizer's modules, locks, DIVERGENCE (its AMOUNT), seeds and undo. **MODULE SWAP** replaces each included module, with the probability DIVERGENCE, by the same
  module of another preset (the types and switches come with it); **CROSSOVER** takes the modules from one partner (chosen by the seed, or given); **PATTERN MUTATION**
  flips, rotates, thins, fills or takes another preset's pattern (only from one with the same step size, feel and length), never leaves a pattern silent, and keeps ties on
  steps. A mutation always changes something when a source has something different to give, and a channel that had an effect on keeps one on. In the plug-in,
  `UltraGateAudioProcessor::mutate` builds the sources from the whole library or the loaded preset's bank, limited to the chosen categories, never the loaded preset
  itself, and records one undo step ("Mutate", "Mutate pattern", ...) with the effects gliding.
- **The RANDOMIZE / MUTATE panel**, rebuilt like Massive XL's: a **RANDOMIZE | MUTATE** switch, an AMOUNT (DIVERGENCE in Mutate) slider, **ALL**, the seed, and **MODULES** and
  **OPTIONS** tabs. MODULES is a tree of three columns (the gate, the pattern, the two channels); every module has a **trigger** (changes it alone, even when locked) and a
  **lock** (protects it from ALL, the toolbar button and GENERATE BANK), and each group has both for all of its modules. A text beside each module says what it holds now.
  **FOLLOW SELECTED** limits the pattern to the one the grid shows. OPTIONS holds SOURCE (library or bank, and the styles) and METHOD (SWAP or CROSSOVER) for Mutate, and
  CHANGE TYPES, REACH, STYLE, COMBINE and the pattern options for Randomize. The toolbar button reads **MUT** in Mutate mode. The mode, method and source are saved per user.

- **Two generated banks** in `generated/` (kept for later use, not shipped yet): **UltraGate Essentials** (TYPICAL reach) and **UltraGate Explorations** (WIDE reach, Euclidean
  rhythms, blended styles), 127 presets each with at least 7 in every one of the 14 categories (more for Drums, Synths, Bass and Guitars), each as a folder of presets and as
  one `.ugbank` file. They are made by `UltraGateSmokeTest --make-banks <folder>` (`Tests/MakeBanks.cpp`): every candidate is played through the plug-in and kept only when
  it is audible, does not clip a -12 dBFS test signal, really gates and plays patterns of at least three steps. Names, tags and descriptions say what is in each preset and
  its seed. `generated/README.md` explains them; a smoke test keeps them complete and importable.

### Changed
- The panel is 620 px wide and is called RANDOMIZE / MUTATE; the quick CHANGES and PATTERNS buttons are replaced by the module locks and FOLLOW SELECTED. GENERATE BANK
  is available in RANDOMIZE mode only for now.

## 0.38.1

### Changed
- **The tempo is easier to set** (SETTINGS | TRANSPORT and the footer's transport). You can **type** it (a box with BPM, Enter to apply, tenths allowed,
  20 to 400; Escape puts the old value back), and the slider is now straight (it was bent towards the slow end, which made the steps uneven, such as
  100.9 or 99.2 from 100.0): **dragging moves one whole BPM at a time**, so 99 and 101 are reachable. For tenths use the new **-** and **+** buttons or
  the arrow keys (0.1 BPM, Shift: 1, Page Up / Page Down: 10). The mouse wheel moves 1 BPM a notch (Shift: 0.1) instead of about six. The tab lists all the
  ways to set the tempo. The footer's tempo box behaves the same way (double-click it to type).
- **The footer meter shows the level and the loudness together**, in two rows labelled LEVEL and LUFS (IN and OUT in each), so the FOOTER: LEVEL / LOUDNESS
  switch is gone (from SETTINGS, the meters, and the right-click menu). It is a little wider and taller (330 x 34 px); the status line is a little shorter.
- **SETTINGS | METERS shows the meters and their settings on the tab itself**, so the separate METERS panel is gone; double-clicking (or right-clicking) the
  footer meter opens SETTINGS on that tab. SETTINGS is 620 px wide for it.
- **SETTINGS | ABOUT has its text on the tab** (version, what UltraGate is, where presets and settings are kept, formats) and no longer opens a separate about window.
- **Beat dividers are more pronounced:** a lighter, wider line after each beat, and a thicker amber line after the bar.
- **The Standalone window's minimise and close buttons are easy to see:** light symbols on raised buttons (the close button turns red under the mouse),
  on a title bar that follows the theme. Only the Standalone's own window is changed, never a host's.

### Removed
- The `footer` meter setting (an old settings file that has it is read without trouble).

## 0.38.0

### Added
- **GENERATE BANK...** (button at the bottom of the RANDOMIZER panel): a form that makes a series of variations of the current sound with the panel's
  options (modules, amount, reach, styles, pattern options) and writes them as presets. **NAME PREFIX** gives the names `Prefix-01`, `Prefix-02`, ...
  (three digits from 100; the name is kept within 48 characters); **HOW MANY** is 1 to 128; **NEW BANK** (named after the prefix unless you type a name;
  a number is added if the name is taken) or **ADD TO A BANK** (the numbers continue after the highest `Prefix-NN` already there); **START SEED** (empty: a new
  one; each preset gets the next seed, so a preset can be made again). A name that is taken is never overwritten. The category of each preset comes from its
  style (PICK ONE picks one per preset; with MIX the first chosen; with no style, the starting sound's category, or "Random"), the tags are "Generated",
  the styles and the starting sound's tags, the author is the default author, and the description says the seed and amount. The loaded sound is not changed.
  When it is done the browser opens on the bank. The last prefix and count are remembered per user.
- A GENERATE BANK paragraph in the in-app help and in the tutorial.

## 0.37.0

### Added
- **The RANDOMIZER panel and the toolbar's RND button.** RND is a split button like UNDO and REDO: the button randomizes with the saved options, its arrow opens the panel; the result is one
  undo step, and the status line says which seed made it. The panel (520 px) has: **RANDOMIZE** and a **SEED** box (empty: a new seed every time;
  **USE LAST** puts the last seed in the box to make that result again); **CHANGES** with DEFAULT, SOUND, EFFECTS and PATTERN as quick choices;
  one button for each module (GATE, PATTERN, MODE, ROUTING, TIMING, LEVELS, and DELAY, FILTER, MOD, EQ, CHANNEL for each channel; a lit module
  changes, the others stay as they are); **PATTERNS** (SELECTED, or any of 1 to 4); CHANGE TYPES, REACH (TYPICAL / WIDE) and EUCLIDEAN; AMOUNT;
  **STYLE** (any of the 14 preset categories) with COMBINE (MIX, PICK ONE, WIDEN) when two or more are chosen; and DENSITY, ACCENT and TIES for
  the pattern (AUTO: from the style). Every change is saved at once, per user. Every control has a tooltip.
- A short **RANDOMIZER** paragraph in the in-app help, and a Randomizer section (11) in the tutorial.

### Changed
- The toolbar made room for RND: the preset button is 174 px wide (it was 210) and UNDO and REDO are 60 px (they were 64).
- A seed the plug-in makes is a number from 1 to 999999999 (short enough to read and type).

## 0.36.0

### Added
- **The Randomizer engine** (no panel or button yet: they come in 0.37.0). It makes new values for chosen parts of a sound, keeping the module
  types and staying inside musical ranges: the gate, the pattern (inside its length, in any time signature), the pattern mode, and the delay,
  filter, mod, EQ and channel modules of both channels, each lockable; the routing, timing and levels are locked by default. AMOUNT, CHANGE
  TYPES, a TYPICAL or WIDE reach, the 14 preset categories as styles (several can be combined: MIX, PICK ONE or WIDEN), and a pattern
  generator with density, accent on the beats of the time signature, ties and an EUCLIDEAN mode. Every result has a **seed** and the same
  seed on the same sound gives the same result everywhere.
- In the plug-in a randomize is one undo step ("Randomize", "Randomize pattern", "Randomize sound" or "Randomize effects"), glides like a
  program change when SMOOTH PROGRAM CHANGES is on, and leaves the loaded preset loaded (it shows as modified).
- The Randomizer's options are saved per user in `settings.xml`.
- `PLAN_generators.md`: the plan for the Randomizer, Mutate and Animate.

## 0.35.0

### Added
- **FOLDER** in the preset browser, and **BANKS > Open the presets folder**, open the presets folder (`%APPDATA%\UltraGate\Presets`) in
  Explorer, creating it first if it is missing. **BANKS > Rescan the presets folder** reads it again after you copied a bank in, and
  says how many presets and banks it found. The plug-in still has no download feature and makes no network requests.
- **How to install a bank** in the in-app help ("MORE BANKS"), the tutorial (section 9, "Getting more banks") and the README: copy a bank
  folder (or loose `.ugpreset` files) into the presets folder and rescan; import a `.ugbank` file.
- **`tools/make_bank.py`** makes a bank in the new format, as a `.ugbank` file or a bank folder, from a short JSON description with
  readable names (step sizes, feels, lengths, patterns written as `x..x`, effect settings, any parameter by id) and stops with a message on a
  mistake. `tools/example_bank.json` is a worked example of seven presets; the smoke test reads its output
  (`Tests/fixtures/Example.ugbank`). It replaces `tools/make_starter_bank.py` for new banks; that script only writes the old-format test fixture.
- **Design notes** for what UltraGate adds to the legacy 113 parameters: the parameters 113 to 373, the timing
  of a block for any time signature, the pattern layout (AUTO, FREE, step sizes and feels, bar fit), the position and step maths, patterns,
  transport and jumps, the Standalone transport, the conversion of old presets, and the differences at 4/4.

### Changed
- The overview picture in the documentation no longer has white circles on it.

## 0.34.0

### Added
- **A tabbed SETTINGS panel.** It is wider (520 px) and has six tabs: **AUDIO**, **INTERFACE**, **TRANSPORT**, **METERS**, **HELP** and **ABOUT**.
  Every group of options is headed **PER SESSION** (saved with the project or the Standalone's state: OVERSAMPLE DRIVE and SOFT CLIP OUTPUT) or
  **PER USER** (saved on this computer, the same in every instance: all the others), and each option has a one-line explanation beside it.
  The panel opens on the tab it was left on.
- **The TRANSPORT tab** has the Standalone's tempo (a slider, 20 to 400 BPM) and time signature, which are the ones the footer's transport
  shows and the Standalone starts with, and **TAPS AVERAGED** (3 to 9, default 5), a new per-user setting for how many taps the TAP button
  averages. The controls are greyed out in a host, which supplies its own tempo and signature.
- **The METERS tab** has the footer meter's view (**FOOTER: LEVEL / LOUDNESS**) and **OPEN METERS PANEL**. The HELP and ABOUT tabs show a short
  summary (the keyboard shortcuts; the version) with **OPEN FULL HELP** and **OPEN ABOUT** for the full text.

### Changed
- HIGH CONTRAST and BEAT DIVIDERS are on the INTERFACE tab; SMOOTH PROGRAM CHANGES, its glide time, RESTART PATTERN ON CHANGE and KEEP MY
  PATTERNS on the AUDIO tab. The button **METERS...** is now **OPEN METERS PANEL** (METERS tab), and the HELP and ABOUT buttons are the tabs.
- The tap tempo averaged the last four intervals (five taps); that is still what the default of 5 taps does.
- The in-app help, the tutorial and the README describe the tabs, and the tutorial shows a pattern of two rows and the TRANSPORT tab.

## 0.33.0

### Added
- **Two-row step grid.** A pattern of up to 16 steps is one row, exactly as before (steps 40 x 34 px, ties 40 x 26 px, the window 802 x 620).
  A longer one (up to 32 steps) has a second row, so every step the pattern has can be seen and edited: then the steps (40 x 24 px) and
  the ties (40 x 18 px) are 30% shorter and the rows are 8 px apart with a thin line between them (so they do not read as a brick wall), so that the second row adds only 26 px, and the window grows by that much, with the same width,
  and shrinks back when the pattern gets shorter. The keyboard moves on between the rows (Up from a tie strip goes to the step above,
  Down from a step to the tie strip below), and Shift+click and Shift+Delete fill or clear every step (or tie) of the pattern, not a
  fixed 16.
- **Beat and bar lines that follow the time signature.** The faint line goes after every beat of the signature (every fourth step at
  1/16 in 4/4, every second in 7/8, six triplet steps) and an amber **bar line** marks where the bar ends (after step 12 in 3/4 at
  1/16). BEAT DIVIDERS in SETTINGS still hides the faint lines.
- **The timing strip** under the grid (replacing the TIMING button and its menu): one slim line with the time signature, tempo, step
  size and length (*7/8 · 128.0 BPM · 1/16 · AUTO 14 steps*), the bar and step while the transport runs, and a **v** button. It opens
  a panel over the top of channel 1 (the window does not grow) with AUTO / FREE, the length (- / + or a click on the number), step
  size, feel, bar fit and a read-only readout of where the timing comes from. Every change is one undo step and keeps the rhythm,
  as before. Escape closes the panel. Whether it is open is remembered (it starts closed).
- **Attention.** When something about the timing needs your eye, the strip gets an amber outline and a **!** badge with a one-line
  reason and opens by itself, showing a message with **GOT IT**, the controls it is about lit amber and a *(was 16)* hint on the
  length. GOT IT, or closing the panel, dismisses it, and it does not come back until the cause has ended and happens again.
  It is raised when the host changes the time signature and the length of an AUTO pattern with it; when the bar needs more than 32
  steps; when the bar is not a whole number of steps; when a preset of the original format was converted; and when a host sends no
  time signature. A loop or a jump of the host position is a brief note on the strip only. The message is exposed to screen readers,
  and the high-contrast theme uses a thick outline and the badge, not colour alone.
- **A LEGACY badge** on the toolbar's preset button while the loaded preset is of the original format (it was only in the browser).
- The pattern strips show a pattern of more than 16 steps as two lines of 16 cells, like the grid's two rows (steps 1-16 above 17-32, each with its
  tie line), so the second row can be seen in them too. A pattern of up to 16 steps looks as before. The ties of a strip are shifted to the right
  like the grid's.

### Changed
- **The window is 802 x 620 px for a pattern of up to 16 steps (as before) and 802 x 646 px for a longer one**: the timing strip sits in the
  step card under the grid (the grid's hint text moved to its tooltip) and adds nothing, and only the second row of the grid makes the page
  taller. The window follows the pattern's length by itself and keeps its width (a saved size keeps its width). With a second row the gate
  knobs sit in the middle of their taller card, and the chains, the transport row and the footer move down.
- The grid follows a change of the length or the step size at once, also while no audio runs (it used to read the length the audio
  thread last used).

### Removed
- The **TIMING** button between ROUTE and AUTO and its popup menu; the strip does all of it.

### Notes
- Only the version and the UI changed: the parameters, presets and sessions are exactly those of 0.32.0.

## 0.32.0

### Added
- **Presets of the original format are recognised.** A preset file written by 0.30.0 or earlier (preset version 1, or the oldest XML
  files) still loads and still plays as it did: it is converted in memory to 16 steps at 1/16, or to FREE, 16 steps, 1/32 when it
  used 2x SPEED. In the browser it carries an amber **LEGACY** tag, and the file on disk is never rewritten by itself.
- **SAVE does not overwrite an old preset.** It opens SAVE AS with the name "<name> (new format)", so the original stays untouched.
  The BANKS menu has **Save "X" as new format (a copy)** and **Save "Bank" as new format (a new bank)**, which make
  copies next to the originals (a numbered name if taken) with the same order and notes.
- **Old presets and old sessions in other time signatures.** One with an AUTO length plays as FREE, 16 steps as soon as the host
  (or the Standalone clock) reports a signature other than 4/4, so it keeps its 16 steps. This is not an undo step and does not
  mark the preset as modified.
- Importing a preset or bank file of the original format writes the new format; exporting always writes the new format. Preset and bank files now carry a `formatVersion` marker (2) next to `version`; a file without it is read by its `version`, and 1 is the original format.

### Changed
- **Built-in content is a single "Init" preset** in the Starter bank (revision 2), replacing the ten randomised placeholder
  presets. Existing installs keep the presets already on disk (they are old-format files and convert when loaded); a fresh install
  gets Starter with Init. Banks are shared outside the plugin and copied into the presets folder.
- Preset files are written as version 2 (all parameters except the 41 original pattern parameters). `bank.json` and `banks.json`
  are unchanged.

## 0.31.0

### Added
- **Step sizes and lengths.** The gate is no longer fixed at 16 sixteenth notes to a bar. The TIMING button (it replaces 2x SPEED) opens
  a menu with:
  - the **step size**: 1/4, 1/8, 1/16 (the default), 1/32 or 1/64, **straight, triplet or dotted**;
  - an **AUTO** length, where the pattern has as many steps as fit the bar (1/16 in 3/4: 12 steps, in 7/8: 14, in 5/4: 20) and starts
    again at each bar line, or a **FREE** length of 1 to 32 steps that repeats from the start of the project;
  - what to do when the bar is not a whole number of steps: leave the rest of the bar silent, or cut the last step at the bar line.
    A bar that needs more than 32 steps plays the first 32 and is silent after them.
  Changing the step size or the length moves your steps so that the rhythm stays (from 1/16 to 1/32 each step stays where it was in
  time), as one undo step. The cells of the grid past the pattern's length are dimmed.
- **Loops and jumps.** When the host loops or the position jumps, the step that is current plays again and a pattern chain (1>2, 3>4,
  1>4) starts over at its first pattern at the next cycle.
- Four patterns of up to 32 steps and ties each are **parameters of their own** (`p118` to `p373`), so a pattern no longer has to be
  swapped in and out of the grid; the step size, feel, length mode, length and bar fit are `p113` to `p117` (ordinary, automatable
  parameters). The cells are hidden from the host's automation list. Ids for steps 33 to 64 are kept free for a later version.

### Changed
- **Pattern changes (AUTO, MIDI) no longer copy steps around.** The grid, the strips, undo and "modified" now simply read and change
  the pattern's own parameters: an edit to a pattern that is not playing no longer needs a special case, and a pattern chain never makes
  a preset show as changed. KEEP MY PATTERNS now keeps the steps and ties, their step size and length, and the active pattern.
- **Presets and sessions of earlier versions are converted when they are read**, nothing needs to be done to them: the live steps and
  the stored patterns of the original become the four patterns, the 2x speed becomes sixteen 1/32 steps with a FREE length, and
  everything else is unchanged. In 4/4 they play as before; in another time signature a converted preset follows the bar (12 steps in
  3/4, not 16 spread over it). Saving writes the new format (preset version 2, see TUTORIAL section 10).
- The original's pattern parameters (`p001` to `p040`, `p054`) are no longer used or saved, and are hidden from the host's automation
  list.

### Removed
- The **2x SPEED** button and its parameter's effect. Use the 1/32 step size, or FREE with a length of 16.

### Notes
- For now the grid shows (and edits) the first 16 steps of a pattern. Patterns of up to 32 steps play, and load from presets, but a
  second row for steps 17 to 32 comes with the new layout. The TIMING button is a menu for now; a timing strip replaces it then.

## 0.30.0

### Added
- **Any time signature.** The gate used to assume 4/4. It now reads the host's time signature and where each bar starts, so a bar of
  3/4, 5/4, 7/8, 6/8, 12/8 or any other signature (1 to 32 beats, on a note value of 1, 2, 4, 8, 16 or 32) is spread over the 16
  steps. A host that sends no signature (or an impossible one) is taken as 4/4, and the footer says so. In 4/4 nothing changes. The
  channel LFOs that are synced to bars follow the bar length too. The step grid is still 16 steps over the whole bar; the step size
  and length options that come next replace this (see PLAN_timing.md).
- **A transport for the Standalone.** The Standalone has no host, so it runs its own clock: a row above the footer with PLAY / STOP,
  the tempo (drag, mouse wheel, arrow keys, or double-click to type 20 to 400), TAP for tap tempo (the average of the last four
  taps), and the time signature. The tempo and signature are saved with your settings; the Standalone always starts stopped. When
  stopped, the gate stands open and no step runs (it used to run free at 120 BPM), and PLAY starts at the first beat of a bar.
- **The host's tempo and signature are shown** in the same row when the plug-in runs in a host (read-only).

### Changed
- The window is 22 px taller (802 x 620) for the transport row. A saved window size keeps its width and gets the new height.

### Notes
- Tempo changes inside one block are still followed once per block: the plug-in interfaces give one tempo per block.

## 0.29.0

### Added
- **SOFT CLIP OUTPUT** in SETTINGS (off by default). The output normally stops dead at full scale; with this on, the signal is left
  alone up to about -3 dB and louder peaks are bent smoothly towards full scale instead, so they are rounded rather than flattened
  and nothing reaches 0 dB. It adds no delay and no pumping. It belongs to the plug-in instance and is saved with the session; it is
  not a parameter, so presets, host programs and sessions made earlier load and sound exactly as before. With it on, the clip
  markers and counts in the meters only fire for extreme overloads.

## 0.28.0

### Changed
- **Changing the ROUTE (Normal, Passthru, Bypass) no longer clicks.** It used to switch at once: Bypass takes the gate out of the
  signal, and Passthru adds the ungated input to the output and leaves the dry signal out of the delays. With the gate closed that
  was a jump from silence to the full signal. These now crossfade over about 6 ms, together with the effect and type switches of
  0.27.0. Where the routing is already set when the plug-in starts, it is used from the first sample.

## 0.27.0

### Changed
- **Switching an effect on or off, changing the filter mode, or changing the chorus / flanger / phaser type no longer clicks.**
  These used to change at once; they now crossfade over about 6 ms. Changing between chorus and flanger slides the delay line
  (a small pitch bend), and changing to or from the phaser fades between the two. An effect that is off is still exactly bypassed.
  A program or preset load that switches effects crossfades them too.

### Notes
- A 4x Drive oversampling level was built and measured, and removed: it is no better than 2x at moderate drive and only 1 to 2 dB
  better at full drive, because the drive curve makes very narrow pulses. See ENHANCEMENTS 4.1.

## 0.26.0

### Changed
- **Knob moves and host automation no longer step with the block size.** Every continuous effect setting (delay feedback and
  level, filter cutoff, resonance and LFO depth, modulation rate, depth and width, EQ bands, drive, pan and LFO>pan) used to be read
  once per block and used unchanged for all of it, so a move could step by up to a block (21 ms at 1024 samples). Each now moves
  towards its new value a sample at a time with a time constant of 15 ms, so the zipper noise is gone. The steady sound is the same.
- **The delay time glides** (40 ms) instead of jumping, so changing the time, the sync fraction, x2 or DOT, or the tempo bends
  the pitch of what is in the delay line, like a tape delay, instead of clicking.
- **The pan no longer jumps** when the channel LFO takes it over from the knob (LFO>PAN passing a hair above zero).
- With SMOOTH PROGRAM CHANGES off, a loaded preset still settles over about 90 ms because of the 15 ms knob smoothing; it no
  longer jumps. (Effect on / off switches and type choices got their own crossfade in 0.27.0.) 

## 0.25.0

### Added
- **OVERSAMPLE DRIVE (2x)** in SETTINGS (off by default). The DRIVE of the EQ stages runs at twice the sample rate, so the harsh
  harmonics it creates above the Nyquist frequency are filtered out instead of folding back as aliasing. It uses polyphase
  all-pass half-band filters, so it adds **no latency**; at moderate drive the aliasing drops by 35 to 95 dB, at full drive by
  about 20 dB, and the sound is otherwise unchanged. It belongs to the plug-in instance and is saved with the session; it is not a
  parameter, so presets, host programs and sessions made earlier load and sound exactly as before.

### Changed
- The test executable gets a 16 MB stack: `main` keeps a processor in nearly every test block and ran out of the default 1 MB.

## 0.24.0

### Added
- **Preview in the undo and redo lists.** A box at the top of the list says what picking the highlighted entry would change in
  total (for example "Gate Gain: 4.1 dB -> 1.6 dB", "Pattern 2: Steps 3-7 off", or the preset that would be loaded), as you
  point at an entry or move with the arrow keys. Nothing is changed while you look.

### Changed
- **Quick edits of one setting are one undo step.** Holding an arrow key on a knob, a run of mouse-wheel notches, or a few drags
  within about 0.7 seconds of each other used to leave a step for every key press or notch; they are now one step, named
  after the whole change. A pause, another setting, an undo, a button click, a grid stroke or a preset load starts a new step.

## 0.23.0

### Added
- **Level and loudness metering**, after WaveLab Pro's Level Meter and Loudness Meter:
  - **RMS (VU) meters** with a settable resolution, the recent lowest and highest RMS as range lines and the difference as the
    RMS range, and the **K-20 / K-14 / K-12** modes.
  - **True peak** (4x oversampled) as an option next to digital peaks, settable release and hold, and a clip count with every
    highest peak.
  - **Loudness** per ITU-R BS.1770-4 / EBU R128: momentary, short-term and integrated (gated) loudness, a target with a
    tolerance, the loudness range (LRA), the gate and true-peak LEDs, a loudness curve, and the EBU +9 and +18 scales.
  - A **METERS panel** (SETTINGS > METERS..., a double-click or right-click on the footer meter) with all of it and its
    settings, which are saved.
- **Footer meter views**: LEVEL (RMS bars with the peak behind them, and the highest peak as a number) or LOUDNESS (momentary and
  short-term bars, and the integrated loudness as a number), chosen in the METERS panel or by right-click.
- **Snapshots** of the METERS panel for the documentation (`--meters-panel`).

### Changed
- The footer meter is wider (300 px) and shows numbers; the status line moves left to make room. Its bars are now RMS bars with
  the peak behind them instead of peak bars (the peak tick and the clip marker stay).
- A click on the footer meter clears the clip markers, the highest values and the integrated loudness, after the double-click
  time so that a double-click can open the METERS panel.

## 0.22.1

### Fixed
- **The pattern strips' outline** no longer cuts across the last cells of a strip: the cells are a little narrower and end
  inside the outline.
- **The step grid now follows the selected pattern at once.** A new pattern only starts playing at the start of the next bar
  (and never while no audio runs, e.g. a Standalone with no audio device), but the grid used to keep showing the old pattern
  until then. The grid now shows the selected pattern straight away and edits go to it: the pattern's stored copy until the
  sequencer loads it, the live steps afterwards. Undo and redo of such edits follow the pattern too.
- **The pattern strips** agree with the grid: the outline marks the selected pattern, and the bright cells mark the pattern
  that is playing (a different strip only for up to a bar after a selection). Strip 1 no longer shows stale steps.
- **Undoing a step edit** made before a pattern switch changes the pattern it was made in, not the one playing now.

## 0.22.0

### Added
- **Click a pattern strip** (the four small strips under the step grid) to select that pattern, the same as its PATTERN
  button. The strips show a hand cursor and a tooltip.
- **BEAT DIVIDERS** in SETTINGS (on by default) shows or hides the faint line after every fourth step.
- **Right-click on a button that controls a setting** opens "Reset to default (...)"; **Home** does the same from the keyboard,
  as on a knob. This covers ROUTE, MODE, 2x SPEED, AUTO, MIDI SW, the effect on/off headers, SYNC, the filter and mod types,
  x2, DOT, and the delay time and LFO length buttons. The reset is one undo step.
- **Clear history** at the bottom of the UNDO and REDO lists.

### Changed
- A right-click on a button no longer presses it.
- The undo list says "Channel 1 Delay Time: ..." instead of "Ch1 ..." (the host still sees the short parameter names), and
  the gate attack and decay read "1.00 step" or "0.50 steps": singular only for exactly one.

### Fixed
- **Undoing a step or tie edit after AUTO or MIDI pattern switching** used to put the old value on whichever pattern was in the
  grid by then. It now changes the pattern that was edited (its stored copy) and leaves the playing pattern alone, for undo and
  redo alike.

## 0.21.1

### Changed
- **The main page layout is defined in one place.** The positions of the sequencer row, the gate band and both effect chains
  (five columns of cards, with named slots inside each card) now come from `Source/MainLayout.h` instead of numbers spread
  through the editor code, so adding a control, a card or a chain means editing that file. Nothing moves: the editor renders
  pixel-for-pixel as before, and a new smoke test checks that every slot stays inside its card and that nothing overlaps.

## 0.21.0

### Added
- **Remove missing favourites.** The BANKS menu has "Remove N favourites of missing presets..." (greyed out when there are
  none). Stars of presets that were deleted in Explorer, or were in a bank that was moved away, are not shown anywhere but
  stayed in the settings; this removes them after asking.

### Changed
- **Deleting a preset in the plugin removes its star**, unless another file with the same id is still in the library (a
  copy). Deleting a bank keeps the stars of its presets, because the bank goes to the Recycle Bin and can come back.

## 0.20.0

### Added
- **KEEP MY PATTERNS** in SETTINGS (off by default). With it on, loading a preset or a host program change leaves your steps,
  ties and the four stored patterns as they are, and loads everything else from the preset. The preset is not shown as
  changed because of it; UNDO restores your previous settings as usual. **INIT** always resets everything.

### Changed
- **SAVE AS** starts with the author you used last (empty if none) instead of the loaded preset's author, so a copy of someone
  else's preset no longer carries their name. Category, tags and notes still come from the loaded preset.
- **Faster scans of the preset library.** A preset file that has not changed (same size and modification time) is no longer
  parsed again on every scan, and edits made in Explorer are still noticed. Rescanning 300 presets went from about 70 ms to
  under 1 ms, which speeds up opening the browser and every save, rename or move.

## 0.19.0

### Added
- **Drag and drop in the preset browser.** Drag a preset to a new place in its bank (a line shows where it lands), or onto
  another bank in the left list to move it there. Drag a bank to reorder the banks. A preset now loads when the mouse button
  is released on it, so pressing on a row to drag it does not load it first.
- **Presets past the host's program list.** Your host (and MIDI program change) reaches the first 128 presets of a bank.
  Later presets still load from the browser and with `<` / `>`, and are marked: amber number, tooltip, a note on the bank,
  and a message when you save a new one past 128. The host's current program stays within range.

### Fixed
- **Undo and redo of a preset load** find the preset again by its id after it was renamed or moved, or its bank was renamed;
  before, the settings came back but no preset was loaded. If the preset was deleted, they come back without one.

### Notes
- Renaming, moving and deleting presets and banks are not UNDO steps: they change files (deleting goes to the Recycle Bin).

## 0.18.0

### Added
- **Order of presets.** **MOVE** now also has **Move up** and **Move down**, and **Alt+Up** / **Alt+Down** in the preset list
  do the same for the highlighted preset. The place is written to the bank's `bank.json`, so it is kept, and it decides the
  preset's program number for your host. The list can only be reordered while no search, filter or Favourites view hides
  presets.
- **Order of banks.** The BANKS menu has **Move bank up** and **Move bank down** (and Alt+Up / Alt+Down in the bank list).
  The order is kept in `banks.json` in the presets folder; banks it does not list follow by name, and **Uncategorized** always
  stays last.
- **Bank notes.** **Notes for "bank"...** in the BANKS menu opens a form for the bank's author and description (kept in
  `bank.json`, exported in `.ugbank` files). The notes show as a tooltip on the bank in the list.
- **The toolbar shows the bank** as well: "Bank / Preset *". A long bank name is shortened first, so the preset name and the
  * stay readable; the preset selector is 40 pixels wider.

### Changed
- **MOVE** is available with a single bank too (the order items still work).
- Renaming a bank keeps its place in the list; deleting one forgets it.

## 0.17.0

### Added
- **Favourites.** Click the star at the right of a preset in the browser (or select it and press **F**, or use "Add to
  favourites" in the BANKS menu) to mark it. The **Favourites** entry under All presets in the bank list shows the starred
  presets of every bank. Favourites are kept by preset id in the user settings, so they survive renaming and moving a preset.
- **Category and tag filters** next to the search box. They list the categories and tags found in your presets, combine with the
  search and with the Favourites list, and follow the library when it changes.
- **Id repair.** Opening the browser gives an id to every preset that has none (made by hand, or an XML preset of 0.10 to 0.12)
  and a new id to a copy of a preset, so favourites and sessions can tell presets apart. The first of the copies, in bank
  and play order, keeps the id. The files concerned are rewritten as JSON with everything else unchanged.

### Changed
- The bank list has a second fixed entry (Favourites); preset rows show a star.

## 0.16.0

### Added
- **Import and export.** The BANKS menu (button under the bank list, or a right-click on a bank) gained:
  - **Import presets or a bank...** opens a file dialog (several files at once). A `.ugbank` file becomes a new bank; a
    `.ugpreset` file goes into the selected bank. Presets from the XML era (0.10 to 0.12) import too.
  - **Export "bank" as a bank file...** writes the whole bank, with its notes and play order, as one `.ugbank` file.
  - **Export "preset" as a preset file...** writes the selected preset as a `.ugpreset` file.
  - Imports never overwrite anything: a bank whose name exists becomes "Name (2)", a preset whose name exists becomes
    "Name (2)", and every imported preset gets a new id. Files that are not presets or banks are refused with a reason.
  - The dialogs remember the folder they were last in.
- **Restore built-in presets.** "Restore missing built-in presets" brings back built-in presets you deleted without touching
  any you changed; "Reset built-in presets to the originals..." (asks first) also resets the ones you changed.
- The loaded preset's `*` marker now compares against what is on disk after an import or a restore.

## 0.15.0

### Added
- **Bank management in the browser.** The BANKS button under the bank list (or a right-click on a bank) opens a menu:
  - **New bank...** makes an empty bank (a folder).
  - **Rename...** renames the bank's folder; its presets, notes and order go with it.
  - **Delete...** asks first, then moves the bank's folder and its presets to the Recycle Bin.
  After a new or renamed bank the browser opens on it. The loaded preset and the host's program bank follow a rename; a
  session that names a moved preset finds it again by its id.
- **MOVE** puts the selected preset in another bank. It keeps its file name and id, leaves the old bank's order list and
  goes last in the new bank's (when that has one).
- NEW BANK and RENAME BANK are small forms in the side panel, like SAVE AS.

### Changed
- The bank list is a little shorter to make room for the BANKS button, and the browser's button row has a sixth button.
- Deleting a bank that holds the loaded preset leaves the settings as they are, but they no longer belong to a preset.

## 0.14.0

### Added
- **SAVE** button in the toolbar (and **Ctrl+S**): stores the current settings in the loaded preset. It lights up while the
  settings differ from the stored ones. With no preset loaded it opens SAVE AS.
- **SAVE AS** form (in the side panel, from the browser or from SAVE): name, bank (pick one or type a new one, which is
  created), category, author, tags and notes. It starts from the loaded preset's information, and the author starts from the
  name used last. Saving over a different existing preset asks first.
- **INFO** in the browser edits a preset's category, author, tags and notes without touching its settings. The saved
  information is stored in the preset file.
- **INIT** in the browser loads the default settings and unloads the preset, as one undo step ("Load Init").
- The browser's own SAVE (type a name, press SAVE) still works as a quick save and now keeps the information of a preset of
  that name.
- A brief "Saved ..." message in the footer after saving.

### Changed
- The browser has a second row of buttons (SAVE, SAVE AS, INFO, RENAME, DELETE) and an INIT button next to the search box.

## 0.13.0

### Added
- **Preset banks.** Presets now live in banks, which are folders in `%APPDATA%\UltraGate\Presets`. The PRESETS browser
  (the toolbar name) has a bank list on the left (with All presets) and the presets of the selected bank on the right, with
  a search box (name, category, tags) and SAVE / RENAME / DELETE. Saving goes into the selected bank. Presets outside any
  folder are in the bank "Uncategorized". Moving a file in Explorer moves the preset.
- **New preset file format**: JSON (`format` "ultragate-preset", `version` 1) with an id, the parameter values by id
  (`p000` to `p112`) and optional metadata (author, category, tags, description, created / modified time). A bank folder may
  contain `bank.json` with notes and the order of its presets. Presets written by 0.10 to 0.12 (XML) are still read and
  become JSON when saved again. A bank can also be a single `.ugbank` file; reading and installing them is built in (the
  in-plugin import and export come later).
- **Starter bank**: ten randomised placeholder presets, installed into the presets folder the first time the plugin is used
  (not when a host scans it). Deleting it keeps it deleted; a later version that adds presets installs only the missing ones.
- **Init**: the toolbar shows "Init" while no preset is loaded; a new instance starts as Init with the default settings.
- Sessions remember the loaded preset's bank, name and id. A preset that was renamed or moved since is found again by its id.

### Changed
- **The 128 factory programs are no longer part of the plugin.** The host still sees 128 programs, but program *n* is now the
  *n*-th preset of the bank you last loaded from (the first bank until then), in the bank's order, so a program change from
  the host or a MIDI controller loads the matching preset. Slots beyond the bank are named "(empty)" and ignored; with no
  presets at all, program 0 is "Init" and loads the default settings.
- The toolbar `<` / `>`, the mouse wheel and Up / Down step through the presets of the current bank (not through all
  presets), reading the preset's file again, so a preset edited in Explorer is picked up. Loading a preset is recorded as
  "Load preset <name>" (there is no separate "Load program").
- The browser panel is wider (two lists) and is called PRESETS.
- Sessions saved by 0.12 and earlier open with their settings, but their factory program number can no longer be mapped, so
  the toolbar shows "Init" (with a * if the settings differ from the defaults). A user preset they named is found in
  "Uncategorized".

### Removed
- The embedded factory bank, `FactoryPrograms` and the ALL / FACTORY / USER filter buttons.

### Fixed
- Changing ATTACK or DECAY (by hand, by automation, by loading a program, or through a tempo change) while a step was
  sounding made the gate jump in level and click. The step now keeps its level and only rises or falls at the new speed.
  SHUFFLE changes take effect at the next step boundary and never affected the level. Settings that are held still
  sound exactly as before.

## 0.12.0

### Added
- GLIDE TIME slider in the SETTINGS panel, from 5 to 500 ms (default 50 ms). It sets how long the effect settings take to
  glide when a program or preset is loaded. Double-click it to return to 50 ms; with the keyboard, the arrow keys change it
  by 5 ms (Shift: 1 ms) and Page Up / Page Down by 50 ms. It is saved as a user setting and is greyed out while SMOOTH
  PROGRAM CHANGES is off.

### Changed
- The glide window and its speed now follow the glide time (the glide is about 99% complete at the end of the window). The
  default behaves as 0.11.0 did.

## 0.11.0

### Added
- Two options in the SETTINGS panel for what happens when a program or preset is loaded. Both are saved as user settings.
  - SMOOTH PROGRAM CHANGES (on by default): the delay time, feedback and level, the filter, modulation and EQ settings, drive
    and pan glide to their new values over about 50 ms instead of jumping, so loading a program no longer clicks. The gate
    gain and channel gain already glided. On / off switches and type choices (such as low-pass to high-pass) still change
    at once, and so does everything when the option is off.
  - RESTART PATTERN ON CHANGE (off by default): after loading, the pattern chain (1>2, 3>4, 1>4) starts over at the next
    bar. With the option off the chain carries on from where it was. It has no effect in Selected mode.

### Changed
- The step phase is unchanged by a program load in either setting: it stays locked to the host position.

## 0.10.0

### Added
- User presets. Save the current settings under a name from the PROGRAMS panel (type a name, press SAVE or Enter),
  and load, rename or delete them there. They are listed under the factory programs, and ALL / FACTORY / USER buttons
  choose what the list shows. The toolbar `<` and `>` buttons
  step through the factory programs and then your presets. Loading a preset is one undo step, and undo restores the
  previous preset or program name as well.
- Presets are small XML files (`<name>.ugpreset`) in `%APPDATA%\UltraGate\Presets`, so they can be shared by copying the
  file. Saving over a different existing preset and deleting both ask for confirmation.
- The active user preset is saved with the session; a session that names a preset which no longer exists falls back to
  the factory program display.

### Changed
- The `*` marker compares against the loaded user preset when there is one.

## 0.9.0

### Added
- Toolbar with a program selector: **<** and **>** step through the 128 factory programs (wrapping around), the name opens
  the program browser, and the mouse wheel or Up / Down over the name also step. A * after the name means the settings
  changed since the program was loaded. The selector follows program changes made by the host.
- Side panels that slide in over the main page (click outside or press Escape to close):
  - PROGRAMS: a searchable list of the factory programs; click one to load it.
  - SETTINGS: the high-contrast theme, HELP and ABOUT.
- The toolbar buttons are laid out with a FlexBox, so more controls can be added without repositioning the others.

### Changed
- The HELP, ABOUT and HC buttons moved into the SETTINGS panel.
- The status line (exact value while dragging a knob) moved from the header to the footer.
- The Help text describes the toolbar and the programs.

## 0.8.1

### Changed
- Undo list wording is more specific:
  - Step grid edits name the cells, for example "Step 5 on", "Steps 3-7 off", "Steps 1, 5, 9 on", "All ties off".
  - Edits show the old and new value, for example "Gate Gain: 1.6 dB -> 4.1 dB" (with an arrow).
  - Buttons read from the user's point of view: "Auto pattern switching: On -> Off", "Ch1 Delay: On -> Off",
    "Ch1 Delay Time Mode: Free -> Tempo Sync", "Select pattern 3".
- The sync factor is shown as "x2" and "x1.5" instead of "x2.00" and "x1.50".

### Fixed
- The delay time and the channel LFO rate were shown with their synced label ("0.50 | 1/2 beat", "50 % | 2 Bars") even when
  the sync mode was "free". They now show seconds ("0.50 s") and a plain percentage. This applies to tooltips, the status
  line and host displays as well as the undo list.

## 0.8.0

### Added
- History lists for UNDO and REDO: the arrow on each button opens the recorded steps, newest first. Picking an entry undoes
  (or redoes) everything up to and including it. Steps are named after what they changed, for example "Gate Gain: 4.1 dB",
  "Gate Routing: Passthru", "Fill step row" or "Load program JB-Bass01". The list shows the 25 most recent steps.
- The Down arrow key opens the list when UNDO or REDO has keyboard focus.

### Changed
- The HELP and ABOUT buttons are narrower to make room for the split UNDO and REDO buttons.

## 0.7.0

### Fixed
- Tooltips no longer show white (unpainted) pixels outside their rounded corners. Tooltips now have square corners and are
  drawn over their whole window.

## 0.6.0

### Added
- Level meters in the footer: peak levels of the input (IN) and output (OUT), left over right, from -60 dB to 0 dB, with a
  peak-hold tick and a clip marker (click the meters to clear it).

### Changed
- The Help panel is larger and fits its text to the available space.

## 0.5.0

### Added
- The editor size is remembered: it is saved with the plugin state and restored when the editor opens again.
- Keyboard use: Tab moves between controls; Space or Enter presses a button; arrow keys adjust a knob (Shift for fine
  adjustment, Page Up / Page Down for larger steps, Home for the default, Enter to type a value); arrow keys move a cursor
  in the step grid, where Space toggles a cell and Delete erases it (Shift for the whole row). A focus ring shows the
  focused control when it was reached with the keyboard.
- Screen reader support: buttons, knobs and every step and tie cell have names, descriptions and, for toggles, a
  checked state.
- High-contrast theme, switched with the HC button in the header. The choice is saved as a user setting and applies to
  every UltraGate editor opened afterwards.

### Changed
- The Help panel text is smaller to fit the keyboard section.

## 0.4.0

### Added
- Step grid editing: right-click or Alt+click erases (drag to erase several cells), Shift+click fills or clears a whole
  row of steps or ties, and each stroke is one undo step.
- Beat dividers in the step grid, after every fourth step.
- Pattern overview strips under the step grid, showing all four patterns with the active one outlined.

### Changed
- Corrected the Help text for ties.

## 0.3.0

### Added
- Undo and redo for user edits: UNDO / REDO buttons in the header, plus Ctrl+Z and Ctrl+Y / Ctrl+Shift+Z.
  A dial drag, a typed value, a button click, a step-grid paint stroke and a program load are each one step.
  Automatic and MIDI pattern switching are not recorded.

### Changed
- The ABOUT button is narrower to make room for UNDO and REDO.

## 0.2.0

### Added
- Dial interactions: Shift-drag for fine adjustment, Ctrl-click to reset to default, and a right-click menu
  (reset to default / type a value).
- Dial tooltips now show the current value and update while hovering.

## 0.1.0

First version.

### Added
- 16-step gate sequencer with ties, shuffle, attack/decay envelope and 2x speed, synchronised to host tempo.
- Four patterns with Selected, 1>2, 3>4 and 1>4 modes, automatic switching and MIDI note switching.
- Two parallel effect channels, each with Delay, Filter, Mod (chorus / flanger / phaser) and EQ with drive.
- Gate routing modes: Normal, Passthru and Bypass.
- 128 factory programs, exposed to the host as programs.
- Resizable editor with step grid, tooltips and Help / About panels.
- 64-bit VST3 and Standalone builds (Windows).
- Optional license check, off by default (`ULTRAGATE_ENABLE_LICENSE_CHECK`).
