# UltraGate – Enhancements

What is done, the decisions behind it, and what is left. Items that are not done are suggestions, not commitments.
Section 9 lists everything still open. What each release changed is in [CHANGELOG.md](CHANGELOG.md); how to use the plugin is
in [TUTORIAL.md](TUTORIAL.md).

**Priority:** P1 = high value / low risk, P2 = worthwhile, P3 = nice to have.

| | Meaning |
|---|---|
| 🟢 | Done |
| 🟡 | Done, with follow-ups or limits worth knowing about |
| 🔴 | Open, P1: do before release |
| 🟠 | Open, P2: worthwhile |
| ⚪ | Open, P3: nice to have |

## Status at a glance (version 1.0.0)

| Item | Status |
|------|--------|
| 1 Preset selector | 🟢 Done (0.9.0), follows banks since 0.13.0 |
| 2.1 User presets (XML) | 🟢 Done (0.10.0), replaced by 2.5 |
| 2.2 Program-change options, glide time, gate envelope smoothing | 🟢 Done (0.11.0 to 0.13.0) |
| 2.3 Real factory presets | 🟢 Done (1.0.0): the plug-in itself ships only an **Init** preset; the installer adds the Starter, Essentials, Explorations and Motion banks (`generated/`) to the user's presets folder, and further banks are shared as files |
| 2.4 Import / export | 🟢 Done (0.16.0) |
| 2.5 Banks and preset management (with the 2.6 follow-ups) | 🟢 Done (0.13.0 to 0.21.0); the UI was checked by hand before 1.0.0 |
| 3.1 Interaction polish, 3.3 Step grid, 3.5 Level meters, 3.6 Tooltip corners, 3.7 Undo history list | 🟢 Done |
| 3.9 Debug report | 🟢 Done in 0.45.0 (SETTINGS > HELP > SAVE DEBUG REPORT: JSON + HTML); checked in a host before 1.0.0 |
| 3.10 In-app help | 🟡 Paged guide and tutorial, F1 and "Help on this" (0.46.0); pictures (0.47.0); POP OUT into a window of its own (0.47.1); read by eye in snapshots and tried by hand before 1.0.0 |
| 3.11 Colour roles | 🟡 Cyan = channel 1, amber = channel 2, green = global lit state, coral = needs a look, purple = macros (0.47.0); the gate knobs and the meters keep cyan / amber by choice; reviewed by hand before 1.0.0 |
| 3.2 Undo / redo, 3.4 Scaling and accessibility, 3.8 Layout | 🟡 Done; leftovers in each item |
| 4.4 Host sync and time signatures | 🟡 In progress, see [PLAN_timing.md](docs/PLAN_timing.md): phases 1 to 6 done (0.30.0 time signatures and the Standalone transport, 0.31.0 step sizes, lengths and the pattern parameters, 0.32.0 old-format presets and the Init bank, 0.33.0 the two-row grid, timing strip and attention system, 0.34.0 the tabbed settings panel and the docs, 0.35.0 the presets folder button, the banks script and the design notes' extension); the DAW pass was done before 1.0.0 |
| 4.1 Drive oversampling, 4.2 Parameter smoothing | 🟢 Done (0.25.0 to 0.28.0); listened to by hand before 1.0.0 |
| 4.5 DSP | ⚪ Idea for later (a sidechain trigger) |
| 4.6 Randomizer, Mutate, Animate | 🟢 Done: the Randomizer (0.36.0 to 0.38.0), Mutate (0.39.0), LEARN FROM MY LIBRARY and Mutate in GENERATE BANK (0.40.0), macros (0.41.0), the morph pad (0.42.0), the animator (0.43.0) and its shape (0.44.0); see [PLAN_generators.md](PLAN_generators.md). The ranges are a first pass: tune them by listening |
| 4.7 Generated banks | 🟢 Three banks of 127 presets in `generated/` (Essentials, Explorations, Motion), checked by measuring and by listening before 1.0.0; shipped by the installer |
| 4.3 Soft output clip | 🟢 Done (0.29.0); a limiter with gain reduction is not built |
| 5.1 Host validation | 🟡 pluginval passes at strictness 5 (0.25.0, 0.28.0, 0.31.0, 0.32.0, 0.33.0, 0.35.0, 0.36.0, 0.38.0, 0.38.1, 0.39.0, 0.40.0, 0.41.0, 0.42.0, 0.43.0, 0.44.0, 0.45.1, 0.46.0, 0.47.0, 0.47.2, 0.47.3 and 0.47.4 and 0.47.5, and 1.0.0 (in CI, with pluginval 1.0.4 pinned, and on an installed copy); 0.43.1, 0.45.0 and 0.47.1 were not run on their own); tried by hand in a real DAW before 1.0.0 |
| 5.2, 5.3 Testing | ⚪ Idea for later (mouse-driven UI tests, automation and threading stress tests) |
| 5.4 Continuous integration | 🟢 Done (1.0.0): on every push and pull request GitHub builds, tests, builds and tests the installer and runs pluginval; a `v<version>` tag publishes a release (0.47.5 was the rehearsal, a pre-release; 1.0.0 the first full release). Dependabot keeps the actions current |
| 6.4 JUCE licence and notices | 🟡 Done: AGPLv3 for everything (`LICENSE`, `THIRD_PARTY_NOTICES.md`), SPDX headers, ABOUT line, README section, fixture banks confirmed; still to do: notices in an installer, recheck the bundled libraries on a JUCE update |
| 6.1 Installer | 🟡 Done (1.0.0, Inno Setup): silent-install tests in CI and by hand; the dialogs and an all-users install tried by hand. Not code-signed yet (Windows may warn about an unknown publisher) |
| 6.2, 6.3 Other platforms, version stamping, 7 Licensing | ⚪ Idea for later |
| 8 Documentation | 🟢 Kept up to date at each release; the two design specifications are kept privately, not in the repository (1.0.0); README, CONTRIBUTING and SECURITY are in place |

---

## 🟢 1. Preset selector (P1)

The toolbar shows the loaded preset as "Bank / Preset" (or **Init**) between **<** and **>**, which step through the current
bank and wrap. Clicking the name opens the PRESETS panel (2.5); the mouse wheel and Up / Down over the name also step.
A `*` means a setting other than pattern memory and the active pattern differs from the loaded preset, so AUTO / MIDI pattern
switching can set it too. The selector reads the preset on the editor's 100 ms timer, so host program changes show within one
tick, and `updateHostDisplay()` tells the host about changes made in the editor.

---

## 2. Presets and state

### 🟢 2.1 User presets (P2)
History only. 0.10 to 0.12 saved each preset as one XML file in `%APPDATA%\UltraGate\Presets`. Those files are still read
and become JSON (see 2.5). Sessions of 0.12 and earlier still open: a named user preset is found in "Uncategorized", and a
factory program number can no longer be mapped, so those sessions show "Init". Names are cleaned for use as file names (no
`\ / : * ? " < > |`, at most 48 characters, no reserved names such as CON).

### 🟢 2.2 Program-change behaviour (P3)
Two options and a glide time in SETTINGS, applied whenever a preset is loaded (browser, toolbar, host or undo).
- **SMOOTH PROGRAM CHANGES** (default on) and **GLIDE TIME** (5 to 500 ms, default 50). A load arms both effect chains for
  the glide time, and delay time (as read position), feedback, level, filter cutoff / resonance / LFO depth, modulation rate /
  depth / width, EQ bands, drive, pan and LFO>pan glide with a time constant of a fifth of it (`ChannelChain::armSmoothing`,
  coefficient `1 - exp (-5 / window)`). On / off switches and type choices crossfade over 6 ms whatever the setting (4.2); the sync settings change the delay time, which glides. A very different
  delay time sounds as a short pitch bend, not a click. Ordinary knob moves and automation have their own 15 ms smoothing (4.2),
  which is always on.
- **RESTART PATTERN ON CHANGE** (default off). A load never restarted the step phase, which comes from the host's bar position;
  only the position inside a pattern chain carried over. When on, the chain is seeded as at a transport start. No effect in
  Selected mode or on undo / redo.
- **Gate envelope settings** are always smoothed, whatever these options say. Measured: the envelope counters run in samples, so
  changing decay from 200 to 400 samples half-way through a step jumped the level from 0.5 to 0.25 (a click, from automation as
  well as from a load). `GateSequencer::beginBlock` now rescales the counters with their lengths (also on tempo changes).
  Shuffle only moves a step boundary and never needed it.

### 🟢 2.3 Real factory presets (P2)
The plugin ships a **Starter** bank (`resources/banks/Starter.ugbank`, revision 2) with the single preset **Init** (since 0.32.0; the
ten randomised placeholders were removed, and `tools/make_starter_bank.py` now only writes the old-format test fixture
`Tests/fixtures/Starter.ugbank`). Banks are made and shared outside the plugin and copied into the presets folder (no downloads in
the app; the FOLDER button opens it, and `tools/make_bank.py` makes a bank from a JSON description).
Raise `bankMetadata.revision` when the shipped bank gains presets.

### 🟢 2.4 Preset import / export (P3)
Done in 0.16.0, see 2.5.

### 🟡 2.5 Banks and preset management (P1)

Every preset is a user-writable file; there is no read-only factory tier. Code: `PresetLibrary` (files), `PresetsPage`,
`SavePresetPage`, `BankNamePage`, `BankInfoPage` (UI), and the processor wrappers that keep the loaded preset and the host's
program list in step.

**Files and format**
- The **folder is the bank** and the **file name is the preset name**; presets outside any folder are the bank "Uncategorized".
  A preset file does not store its bank (it would disagree after a move in Explorer).
- `ultragate-preset` v1 JSON: `id`, `name`, `metadata` (author, category, tags, description, times) and `params` keyed by the
  stable ids `p000` to `p112`. Saving writes all 113 values, so a preset keeps its meaning if a default changes; loading accepts
  partial presets and rejects newer versions. Writes go through a temporary file. There is no display-only `values` block (it
  would go stale). The category list is fixed (`PresetLibrary::categories()`) because it drives the category filter.
- `bank.json` holds a bank's notes and play order, `banks.json` the order of the banks (kept with the library, not in
  `settings.xml`, so the library stays self-contained), `.ugbank` is a whole bank in one file. Play order: the `bank.json`
  order, then the rest by name with natural number order. Formats are described in TUTORIAL section 10.
- Built-in banks are embedded `.ugbank` files, installed on first use (not in the constructor: hosts and the build create
  plugins just to scan them) and recorded per bank and revision in `settings.xml`. A deleted bank stays deleted; a newer
  revision adds only the missing presets. Starter can be renamed or deleted on purpose.

**Host programs**
- The host always sees **128 programs**: VST3 hosts size their program list once, while the program bank changes at runtime.
  Program *n* is the *n*-th preset of the program bank (the bank of the last loaded preset), which is also the MIDI program
  change number. Unused slots are "(empty)"; with no presets, program 0 is "Init". Values are cached, so a host program change
  never reads a file; `<` / `>` re-read the file.
- A bank with more than 128 presets is only reachable up to the 128th from the host. This is a documented limit, not paging
  (MIDI program change cannot go past 127 anyway): such rows show an amber number and a tooltip, and saving a new one says so.
  The current program is clamped to the last slot.
- A new instance is "Init"; the `*` marker compares against the defaults then.

**Behaviour worth knowing**
- **Forms are in-panel, not modal** (modal loops in plugin windows are unreliable in some hosts), and open after the click that
  asked for them, because they replace the page that owns the button. File dialogs use `FileChooser::launchAsync`.
- **Import** never overwrites: a bank arrives as "Name (2)" if taken, single presets are numbered, and every preset gets a new
  id and creation time. Files over 20 MB or that are not a preset or bank are refused with a reason.
- **Ids.** Favourites and sessions find a preset by its id. `repairIds()` runs when the browser opens: it gives an id to a
  preset without one (and converts XML to JSON) and a new id to a copy.
- **Favourites** are ids in `settings.xml`. Deleting a preset in the plugin removes its star unless another file has the same
  id. A deleted bank keeps its stars (it can come back from the Recycle Bin). There is no scheduled clean-up, because a library
  that is only temporarily incomplete would lose its stars; BANKS offers "Remove favourites of missing presets...".
- **Bank delete** goes to the Recycle Bin (`PresetLibrary::setUseRecycleBin (false)` lets tests delete for real).
- **Renaming, moving and deleting are not undo steps.** They are file operations, a delete cannot be restored from the plugin,
  and a failing undo clears `juce::UndoManager`'s whole history. Instead `PresetRef` carries the preset's id (ignored by `==`),
  so undoing or redoing a *load* finds the preset again after a rename or move.
- **KEEP MY PATTERNS** (off by default; SETTINGS): `loadPresetInfo` replaces the pattern values (`ug::isPatternParameter`:
  indices 1 to 41, the steps, ties, four stored patterns and the active pattern) in its copy of the preset with the live ones,
  so no `*` appears and the undo step records what happened. It applies to loads, `<` `>` and host program changes; **INIT does
  not honour it**. Pattern mode and the switching flags still come from the preset.
- **SAVE AS** starts from the loaded preset's category, tags and notes, but the author is the one used last (empty if none)
  rather than the loaded preset's (`SavePresetPage::startingInfo`).
- **Scan cache.** `PresetLibrary::scanBank` re-reads only files whose size or modification time changed since they were
  cached (`scanFolder`, using `RangedDirectoryIterator`). A file modified in the last two seconds is always re-read, because two
  writes within the clock's resolution could look the same. This also notices edits made in Explorer and needs no change to the
  write paths. 300 presets: about 70 ms for the first scan, under 1 ms again. What remains per scan is the directory listing
  and one small `bank.json` per bank, which is not worth a file watcher at the sizes this is meant for.
- **Drag and drop** in `PresetsPage` (a `juce::DragAndDropTarget`; the editor's `Content` is the `DragAndDropContainer`). A preset
  can be dropped between the presets of its own bank or on another bank, a bank between the banks. A preset list row now loads
  on mouse **release**, so pressing on a row to drag it does not load it. Alt+Up / Alt+Down use
  `PresetsPage::orderKeyPressed`, called from a `KeyListener` because the lists use the arrow keys themselves.

**Left (hand checks, since the tests cannot reach them):** the drag gesture (mouse, cyan line, auto-scroll), the MOVE and
BANKS menus, the import and export file dialogs and the real Recycle Bin delete. Everything behind them is covered by the
smoke test (the library calls, `itemDropped`, `orderKeyPressed`, the forms, the processor wrappers).

---

## 3. UI

### 🟢 3.1 Interaction polish (P2)
Right-click on a dial opens a menu (reset, type a value); Shift while dragging is fine adjustment; Ctrl-click resets; tooltips
show the name and current value. A button that controls one setting (`addButton`'s `resetParam`) resets it to the default from a
right-click menu or Home (`StateButton::onResetToDefault`), as one undo step; a right-click never presses a button.

### 🟡 3.2 Undo / redo (P1)
`Source/UndoHistory.h/.cpp`. A dial drag, typed value, reset, button click (including multi-parameter ones), step-grid stroke
and preset load are each one step. UNDO / REDO buttons, Ctrl+Z, Ctrl+Y / Ctrl+Shift+Z. Undoing a preset load also restores the
previously loaded preset (or Init). Host automation, the AUTO / MIDI pattern mirroring and state restore are not recorded, and
restoring state clears the history. It keeps at least 100 steps; everything runs on the message thread.

The history is separate from the APVTS: an APVTS with an `UndoManager` would record every change, including the audio-thread
mirror, which cannot be excluded, so changes are recorded from parameter gestures instead.

A step or tie edit remembers the pattern it was made in. The grid shows the selected pattern, so an edit made before the
sequencer has loaded that pattern goes to its stored copy (`StepGridComponent::apply`, recorded by
`UndoHistory::recordStoredCellEdit`); otherwise it is a normal gesture on the live pattern, which `PatternMemory::livePattern`
names. When it is undone or redone, `UndoHistory::applyValue` changes that pattern's stored copy (its bit in the saved step or
tie mask) if the pattern is not live, and the live steps if it is, so the playing pattern is never changed by mistake.

Left: edits made from the host's own parameter UI are recorded only if the host sends gestures.

**Merging.** Edits of one setting that follow each other within 700 ms (`UndoHistory::kDefaultMergeWindowMs`) are one step: a
lone gesture on the setting that was edited last, while that edit is still the newest step, does not begin a step of its own,
and the `UndoManager` coalesces the two actions (`ParameterAction::createCoalescedAction`: first value to last value); the step
is renamed after the whole change. Not merged: a pause, another setting in between, an undo or redo, a group (a button click,
a grid stroke, a preset load), and the step, tie and pattern-memory settings. Holding a key or a run of wheel notches on a
knob is now one step instead of dozens.

**Log.** The `UndoManager` cannot list what an old step contains, so `UndoHistory` keeps a log beside it: for each step the
changes (setting, pattern, before, after), or the whole before and after of a bulk change with its preset. It follows the
manager (a new step drops the redo log, undo and redo move a step across, the oldest steps are dropped together) and is
what `UndoHistory::preview` reads.

### 🟢 3.3 Step grid (P2)
Right-click or Alt+click erases, dragging paints or erases, Shift+click fills a row (Shift+right-click clears it), a stroke is
one undo step. A faint divider after every fourth step (the BEAT DIVIDERS setting turns it off). The grid always shows the
selected pattern. The sequencer only loads a pattern at the start of the next cycle (and never while no audio runs), so until
then the grid reads and edits the pattern's stored copy (`PatternMemory::livePattern` says which pattern the sequencer's masks
hold). Four small strips show every pattern: the outline marks the selected pattern and bright cells mark the playing one.
Clicking a strip selects that pattern, as its PATTERN button does (the buttons are the keyboard route, so the strips are not
focusable).

### 🟡 3.4 Scaling and accessibility (P3)
- The editor size is saved with the plugin state and restored (75% to 200% at the design aspect ratio).
- Keyboard: Tab order through buttons, knobs and the grid; Space / Enter on buttons; arrows on knobs and in the grid; a focus
  ring when focus arrived by keyboard.
- Screen readers: names and descriptions for buttons, knobs and every step and tie cell (invisible per-cell components), with a
  checked state for toggles.
- High-contrast theme: a second palette (`ug::theme::applyPalette`), toggled in SETTINGS and saved per user. It is process-wide,
  so editors that are already open keep their colours until reopened.

Left:
- No test with a real screen reader (NVDA, Narrator, JAWS), so announcements and focus order are unverified.
- Value and lit-state changes are not announced as events; a screen reader sees the state when it queries.
- No large-text switch and no user colour scheme.

### 🟢 3.5 Level and loudness meters (P3)
**Footer meter** (since 0.6.0, reworked in 0.23.0) and the **METERS panel** (0.23.0), after the Level Meter and Loudness Meter
of WaveLab Pro 13.

*Audio thread.* `ug::MeterBus` (`MeterAnalyser.h`), one for the input and one for the output, is fed every sample pair and
publishes through lock-free holders and atomics (nothing locks or allocates in `processBlock`; the large histograms are on the
heap). It measures: the digital peak; a true peak (a 48-tap Blackman-windowed sinc in four phases, our own design, not the
table of BS.1770); a count of clip events (runs of samples at or above 0.9999); an RMS (a one-pole average of the square with a
settable time constant, 10 to 1000 ms; plain RMS, so a full-scale sine is -3 dB), published as the highest and lowest value
of each UI tick; and loudness per ITU-R BS.1770-4 (K-weighting for any sample rate, 100 ms sub-blocks; momentary = 400 ms
every 100 ms, short-term = 3 s every second, integrated gated at -70 LUFS and 10 LU below the average from a 0.1 LU
histogram; LRA per EBU Tech 3342 from the short-term values, gated at -70 LUFS and 20 LU below, 10th to 95th percentile;
the gate flag; a 1 LU loudness curve from -60 to 0 LUFS). A reset is a counter the UI raises and the audio thread applies at
the next block. The tests check it against EBU Tech 3341 and 3342 style signals: a stereo 997 Hz sine at amplitude A reads
20 log10(A) LUFS at 44.1, 48 and 96 kHz, a quiet part around a loud one is gated out, two levels 10 LU apart give a
10 LU range, and a signal at a quarter of the sample rate has a true peak 3 dB above its samples.

*UI.* `MeterDisplay` (`LevelMeter.h`) turns one tick (100 ms) of a bus into what is shown: peak bar with a settable release,
peak hold, the maxima, clip markers and counts, the recent lowest and highest RMS and loudness ("range lines", which move
back towards the signal with a settable inertia), the LEDs and the curve. `LevelMeterComponent` is the footer meter (LEVEL
view: the RMS bar with the peak behind it, a hold tick, a clip marker and the highest peak; LOUDNESS view: momentary and
short-term bars and the integrated number), which owns the displays. `MetersPage` is the panel; it only reads them. A click on
the footer meter resets after the double-click time so that a double-click can open the panel instead. Both draw from their
own size (the panel in a 580 x 472 design space scaled to the page), so a larger layout later needs no redraw of the meters. The
settings are `Settings::Meters` (a `<Meters>` element in `settings.xml`, written only when something differs from the
defaults and clamped when read). The footer got wider (300 px) and the status line moved left to make room.

*Follows WaveLab:* peak bars with release rate and hold time; digital or true peaks; the highest peak with the number of clips
in brackets and a reset; a VU (RMS) bar with a resolution (inertia) and range lines with their own inertia and the difference
between them; standard and K-20 / K-14 / K-12 modes; the loudness meter's momentary, short-term and integrated bars with a
target and acceptable deviation, the range as a box on the bars (or the maxima with MAX), LRA, the gate and true-peak LEDs, the
loudness curve and the EBU +9 and +18 scales.

*Our choices where the manual says nothing:* the RMS is a plain RMS (the manual does not say whether it adds 3 dB); the
zones of the loudness bars (cyan up to target + tolerance, amber up to target + 9 LU, red above); the LRA classes (below 4 LU
not enough, from 12 LU too much); one peak-hold time for the bars, ticks and the true-peak LED; one range inertia for the VU and
the loudness ranges; a fixed -60 to 0 dB range for the level bars; the integrated loudness and LRA are measured from the last
reset (or from the start of playback), not over a file.

Left: the pan / balance meters, meter presets and colours, a settable level range (WaveLab's Global Range), the monitor modes
of a wave editor (edit cursor, selection, file rendering: they do not apply to a plug-in), a loudness history over time, and a
check of the true-peak filter against the BS.1770 table. Looked at by hand before 1.0.0: the panel's layout at other sizes, and
whether the readings agree with another meter (WaveLab, a loudness plug-in) on real material: both were checked by hand before 1.0.0.

### 🟢 3.6 Tooltip corner artifacts (P2)
Tooltips showed white outside their rounded corners on some hovers. JUCE 8.0.4's `TooltipWindow` is opaque with no per-pixel
alpha, and `LookAndFeel_V4::drawTooltip()` paints only a rounded rectangle, so the corners were never painted.
`UltraGateLookAndFeel` now fills the whole window and draws a square 1 px outline (and sizes the window from the same text
layout), so no pixel is unpainted; colours still come from the `TooltipWindow` ids, so high contrast applies. The smoke test
draws a tooltip onto a transparent image and checks every pixel is opaque. A semi-transparent custom window is the way back to
rounded corners if wanted, but a plain `TooltipWindow` subclass is not enough (the base class hardcodes the desktop flags), and a
tooltip drawn as a child of the editor cannot extend beyond the editor bounds.
Not verified: a real hover in Standalone and a DAW, at a display scale other than 100%. The artifact was intermittent, so
confirm over several launches.

### 🟢 3.7 Undo / redo history list (P2)
UNDO and REDO are split buttons: the arrow opens the recorded steps, nearest first, up to 25, with **Clear history** below them;
picking the Nth entry undoes (or redoes) N steps. The Down arrow key opens it (also the "show menu" action for screen readers).
Step names read like "Gate Gain: 1.6 dB -> 4.1 dB", "Channel 1 Delay: On -> Off", "Select pattern 3", "Steps 3-7 off", "Load
preset Tight Chop" and "Load Init" (the host still sees the short parameter names, "Ch1 ..."). Code: `UndoHistory`
(`getUndoNames`, `getRedoNames`, `undoSteps`, `redoSteps`, `setGroupName`) and split-button support in `StateButton`.

**Preview** (0.24.0). A box at the top of the list says what picking the highlighted entry would change. `UndoHistory::preview`
plays the nearest N steps of the log (3.2) on a copy of the settings, the way undo or redo would (including the rule that a
step or tie of another pattern changes that pattern's stored copy), and returns the net change of each setting, so steps that
cancel each other out show as no change; `describePreview` turns it into lines: "Gate Gain: 4.1 dB -> 1.6 dB", one line per
pattern for cells ("Pattern 2: Steps 3-7 off"), the preset a preset load would bring back, cut to seven lines. Nothing is
changed while looking, so the host is not told and the sound does not move. The menu has no callback for the highlighted item, so
the entries are custom items (`HistoryEntry`) that a `HistoryWatcher` timer polls at 15 Hz while the menu is open.
Left: the menu itself (hover, arrow keys, the box's size with 7 lines) is only seen in snapshots of its parts, not clicked; the
preview of a step that a later step changed in a way the log cannot see (host automation of the same setting) is only as good as the
current values.

### 🟡 3.8 Layout and navigation (P1)
Chosen direction: a toolbar plus slide-in panels, with tabs and a modest size increase left for the day a large new group of
controls (sidechain, modulation) appears.
- The main page keeps everything used while playing: the sequencer, patterns and both effect channels, in the default
  802x598 window (still 75% to 200%).
- The main page is a stack of bands (toolbar, controls row, gate band, two effect chains, footer). Every position on it lives in
  `Source/MainLayout.h` (bands, the five card columns shared by both chains, and named slots inside each card), so a new control,
  card or chain is a change to that file, and the widgets, cards and captions all read from it. The toolbar is a
  `juce::FlexBox` in `Content::layoutToolbar()`, so a new toolbar control is one more item. **Only about 9 px of the toolbar are
  left**, so a new control means narrowing another (the preset selector is 210 px). The layout was converted without moving a
  pixel (snapshots compared identical), and a smoke test checks the slots stay inside their cards and do not overlap.
  It kept two small oddities as they were: the card columns are not evenly spaced (gaps of 12, 13, 11 and 12 px), and the two
  gate knob columns overlap by 2 px.
- Panels slide in from the right below the toolbar with a dimmed backdrop; Escape or a click outside closes them
  (`SidePanel`, `PresetsPage`, `SavePresetPage`, `BankNamePage`, `BankInfoPage`). One panel shows one page at a time.
- The status line lives in the footer between the version and the meters.

Left: the panel slide animation and the stacking with the HELP and ABOUT overlays have only been seen in snapshots, not clicked
through by hand.

### 🟡 3.9 Debug report (P2)
SETTINGS > HELP > **SAVE DEBUG REPORT** asks for a name (the save dialog starts in the last folder used) and writes `<name>.json` and `<name>.html` from the same data
(`Source/DebugReport.h/.cpp`, namespace `ug::report`; `build` makes the data, `toJsonText` and `toHtml` render it, `write` saves both through temporary files).
- **Holds:** plug-in version, format and build, host, OS, CPU and JUCE, the audio settings, the timing the last block ran on, the active preset (its file's place in
  the library and its details) and what differs from it (the same comparison as the `*`, so an unmodified session lists nothing, and with no preset loaded the
  settings are compared with the defaults), the options (per session, per user, meters, transport, randomizer, generator, window), the four patterns, every
  parameter with its readable value and the macro that moves it, the macros, the morph snapshots and weights, the animator and its shape, the library's banks,
  the undo history, and all 385 raw values (`rawValues`, `p000` to `p384`). `reportVersion` is 1.
- **Does not hold:** the license key, the user name, the computer name, or any path: `%APPDATA%\...` is spelled out, anywhere else only the file name is kept.
- The HTML is one self-contained dark page with no scripts and no links out; text from a preset is escaped; the JSON is embedded in a collapsed block.
- Tests: the data's shape and values, the comparison, escaping, balanced tags, no leaks, `write` (extensions, a missing folder, failures) and the button;
  `UltraGateSmokeTest --debug-report <file>` writes a sample to look at.
- Not done: revealing the saved file in Explorer (the status line names it), a "copy to clipboard" button, and reports from the Standalone's audio device settings.

### 🟡 3.10 In-app help (P1)
The help was one block of small text that shrank to fit the card and ran off it. It is now two paged documents, the **guide** and the **tutorial**, shown by one viewer
(`Source/HelpViewer.h/.cpp`): a contents list (`HelpContents`) on the left, one page (`HelpPageBody`, in a `juce::Viewport`) on the right, BACK / NEXT / CLOSE and GUIDE / TUTORIAL tabs.
- **Text as data:** `HelpGuide.cpp` (25 pages in 6 sections) and `HelpTutorial.cpp` (a welcome page and ten lessons) hold the pages as raw strings in a small markup (`HelpContent.h`:
  paragraphs, `## ` sub-headings, `- ` bullets, `1. ` steps, `> ` tips, `**bold**` for control names, `` `code` ``). `HelpContent.cpp` parses them once; a page is a list of blocks, so a
  page can be added or reworded without touching the viewer. TUTORIAL.md stays the long reference.
- **Reading:** a fixed 13.5 px body, headings in white (section headings light grey), control names in green, a page of up to about 2,600 characters; a longer one scrolls (wheel, Up / Down, Page Up / Down). Keys: Left / Right turn the
  page, Home / End go to the ends, Esc closes; a click outside the card closes it.
- **Pictures (0.47.0):** `![caption](name)` puts `resources/help/<name>.png` on a page. The 22 pictures are crops of the real editor at 2x, taken by `UltraGateSmokeTest --help-images resources/help` from a
  fresh editor in a state set up in `writeHelpImages` (Tests/Generators.cpp) with the control outlined in white, and embedded as BinaryData (`HelpImages.h`); a test checks that every name on a page exists and
  that every picture is used. Regenerate them (and rebuild) when the look changes.
- **Pop out (0.47.1):** POP OUT moves the one viewer (`HelpViewer`, borrowed by a `HelpWindow`, a resizable native-titled `DocumentWindow` with its own tooltip window) out of the plug-in; in a window it
  is the whole page (`setWindowed`), DOCK BACK moves it home and closing the window hides the help. The move is done after the click (`callAsync`), so the viewer is not re-parented while its own button is
  being pressed. The window opens beside the plug-in on the side that has room, then where it was left (`Settings::helpWindow`, only when that is still on a screen); whether the help opens in a window is
  per user (`Settings::helpPopOut`). A pinned card (0.47.0, covering the right side of the plug-in) was tried and dropped: it hid too much of the UI.
- **Jumping in:** F1 opens the guide at the page for the control under the mouse (`Content::helpTopicAt`: a toolbar button by its name, the rest by where it is on the page, from `MainLayout.h`), a knob's
  right-click menu has **Help on this** (`LabeledKnob::onHelp`) and a macro name's menu **Help on macros**. A component can also carry a `helpTopic` property, which wins.
- **Tests:** the markup, every page's shape (unique ids, a title, a section, no stray markers, not too long), that every topic the editor links to exists, the viewer (buttons, tabs, contents, keys,
  scrolling to the end of every page, closing) and the real editor (SETTINGS > HELP > OPEN TUTORIAL, F1, Esc); `--help-panel` / `--tutorial-panel` with `--help-page n` take snapshots.
- **Not done:** links between pages, a search box, a click-to-enlarge on the pictures (they are shown at half size in the page), and a hands-on read-through by someone who has not used the plug-in.

---

## 4. DSP

### 🟢 4.1 Oversampling for Drive (P2)
The `k/(0.28k^2+1)` drive can alias: at full drive the gain is 31x and the output close to a square wave. Done in 0.25.0 as an
option, off by default, which keeps the original sound.

*Where it lives.* Not a parameter: a new one would change the 113-parameter map (`p000` to `p112`) that presets, host programs
and saved sessions use. It is a setting of the plug-in instance (`UltraGateAudioProcessor::getDriveOversampling`), saved in the
plug-in state as the property `driveOversampling` only when on, so a session without it (every session saved before) loads with
it off, and presets never carry it. It is a button in SETTINGS (a per-session setting among per-user ones, so the panel's note and
the button's tooltip say so) and is not undoable.

*How.* `dsp::HalfbandOversampler` (`Dsp.h`) wraps the memoryless drive: each sample goes up through a two-path polyphase
all-pass IIR half-band filter (7 first-order sections in 4 + 3, an elliptic half-band with the transition from 0.2 to 0.3 of the 2x
rate, at least 90 dB down beyond it, flat in the pass band), the drive runs on both samples, and both come back down through
the same filters. No FIR, so **no latency** to report or to compensate in the Passthru routing. The coefficients are the closed-form
elliptic design of Valenzuela and Constantinides (the algorithm of the HIIR library), worked out offline in Python and checked for
flatness and stopband depth before they were written down; they do not depend on the sample rate (the filter is relative to it).
With a stage that does nothing the whole is an all-pass (unity gain at every frequency, checked by the test), with a small
phase shift that grows towards Nyquist. It runs whenever the EQ stage is on and the option is, even at Drive 0, so crossing the
`< 0.001` bypass never changes the phase; its state is cleared when it starts running. Cost: about 2 x 7 sections x 2 samples x 2
channels x 2 chains per sample.

*Measured* (10 kHz sine at amplitude 0.5, 48 kHz; aliased products at 2 kHz and 18 kHz, which come from the 5th and 3rd harmonics):
at Drive 0.1 and 0.2 about 80 to 95 dB lower, at 0.4 about 35 to 45 dB lower, at 0.8 about 17 to 22 dB lower; the fundamental is
unchanged within 0.1 dB. At full drive the output is nearly a square wave whose 9th harmonic and above still fold back at 2x.

Not done, on purpose: **4x**. A cascade of two stages was built and measured (10 kHz sine, same test): at Drive 0.1 to 0.4 it is the
same as 2x (the aliasing is already at the filter's floor), and at 0.8 only 1 to 2 dB better, for three times the CPU. The reason
is the curve: `k/(0.28k^2+1)` falls after k = 1.9, so at full drive each half-cycle starts with a very narrow pulse whose spectrum
decays so slowly (about 1/n) that each doubling of the rate buys about 3 dB at best. It was removed again. If full drive needs to
be cleaner, the answer is a different drive curve, not more oversampling.

Left: the hard clip at +/-1 on the output still aliases unless SOFT CLIP OUTPUT (4.3) is on; the filter has only been
measured at 44.1 and 48 kHz-style rates in the test (it is sample-rate independent by construction); no listening test yet.

### 🟢 4.2 Parameter smoothing audit (P2)
Done in 0.26.0. **The audit.** Before, every continuous setting of the effect chains was read once per block (`beginBlock`) and
used unchanged for the whole block, so a knob move or an automation ramp stepped by up to a block (21 ms at 1024 samples at 48 kHz),
and a delay time change jumped the read position (a click). Only the channel gain and the gate gain (20 ms smoothers) and the
gate envelope lengths (rescaled counters, 2.2) were already smooth.

**Now.** `ChannelChain::advanceSmoothing` runs every sample. Each continuous setting moves towards the latest block's value with a
one-pole of 15 ms (`kKnobSmoothingSeconds`): delay feedback and level, filter cutoff, resonance and LFO depth, modulation rate,
depth and width, EQ bass, mid and treble, and drive. The **delay time** slides with 40 ms (`kDelaySmoothingSeconds`): the read
position moves, so a change bends the pitch of what is in the line, like a tape delay (chosen over a crossfade, which would need
a second tap; a jump of 4800 samples reads backwards for a moment, which is part of that sound). The **pan** is smoothed once,
after it has been worked out (the LFO takes it over from the knob when the LFO depth passes 0.01, which jumps the pan; smoothing
the two settings alone would not hide that). The program-change glide (2.2) still takes over while it is armed, then hands back.
The first block after `prepare` or `reset` takes its settings as they are (nothing to glide from). The steady-state sound is
unchanged; the smoothing settles to within 1e-6 of the value, then snaps to it. Cost: a dozen multiply-adds per sample per chain.

**Crossfades (0.27.0).** On / off switches and type choices fade over 6 ms (`kFadeSeconds`, `ChannelChain::advanceFades`) instead of
switching, so they no longer click. A stage that is on, or on its way to on or off, runs; an off stage does not, as before. Each of
the four stages (delay, filter, mod, EQ / drive) has a mix from 0 to 1 and the output is `dry + (wet - dry) * mix` (exactly the wet
or dry signal at 1 and 0, checked by the test). The filter computes its low-pass, high-pass and band-pass outputs together
(`StateVariableFilter::processAll`) and mixes them with weights that fade, so a mode change is a crossfade. Chorus and flanger
share a delay line, so a change between them slides its base position (the 40 ms glide of the delay time, a small pitch bend),
and the sweep and feedback scale at 15 ms; the phaser has another structure, so changing to or from it fades between the two
(both run during the fade). The sync fraction, x2 and DOT change the delay time, which already glides. The Drive oversampler restarts
from silence when its stage starts. A program load that switches effects now crossfades them too, whatever SMOOTH PROGRAM CHANGES says.

**Routing (0.28.0).** The ROUTE button changes three things at once in `processBlock`: whether the gate shapes the signal (Normal and
Passthru yes, Bypass no), whether each delay leaves out its dry signal (Passthru), and whether the ungated input is added to the final
mix (Passthru). Two `dsp::Fade`s with the same 6 ms (`gateFade`, `passthruFade`) now carry them: the gate shape is
`1 + (envelope - 1) * gateMix`, the delay's dry term is `(1 - passthruMix) * dry` (`ChannelChain::process` takes a float instead of a
bool), and the dry add is `input * passthruMix`. At a mix of exactly 0 or 1 the arithmetic is the old one. They start in whatever routing is
set when `prepareToPlay` runs. Test: with the gate closed, Normal to Bypass or Passthru, and back, move the output from silence to
the signal (a step of 0.5 if instant) with steps below 0.1, and end where a run that started in that routing is; the tests fail
if the fade is made instant.

**Side effect.** SMOOTH PROGRAM CHANGES = off means "no glide"; the 15 ms knob smoothing is always on, so a loaded preset still takes
about 90 ms to settle completely (six time constants), not zero. The tooltip says so.

**Tests.** The settings reach 63 % of a step after one time constant (15 ms, and 40 ms for the delay), identically for blocks of 1,
64 and 1000 samples; the first block and a reset snap; a delay time change has no jump
(largest output step 0.15, a sine of this size has 0.03) and then the output is the input delayed by the new time; the pan
crossing the LFO threshold moves in steps below 0.002 where it used to jump by 0.15. Existing tests that pinned a pan jump "at
once" now describe the smoothed behaviour. The crossfades: the delay, filter and mod stages switched off and on, the filter mode
low-pass to high-pass, and chorus to flanger to phaser, each with the biggest step in the output below 0.1 (a sine of this size has
0.03; an instant switch gives 0.2 to 0.5), the delay and chorus changes at four different phases of the signal; an off stage is
exactly the input again; the first block and a reset snap. Checked by mutation: with the fade made instant, these tests fail.

Left: the LFO rates and the gate's shuffle are not smoothed (a rate change moves the phase on without a jump; shuffle moves a
step boundary); the pattern selection changes on a bar line. No listening test yet.

### 🟢 4.3 Soft output clip option (P3)
Done in 0.29.0: an option, off by default, which keeps the hard clip.

*What it is.* A memoryless soft clip as the last stage of `processBlock` (after the Passthru dry add, before the output meters),
`dsp::softClip`: `y = x` up to a knee of 0.7 (-3.1 dBFS), then `0.7 + 0.3 tanh ((|x| - 0.7) / 0.3)`, odd. It has the same slope as the
signal at the knee (no corner), is monotonic, passes 0.928 at 1.0, and never reaches 1.0 for a sensible input (about 0.9999 at
2.1). So it needs no hard clamp after it, and the clamp is replaced rather than added to. The choice was a soft clip rather than a gain-reduction
limiter: no latency to report (a lookahead limiter would also change the reported latency when switched), no pumping, and nothing to
align in Passthru or the meters. The price is that it is a waveshaper: it distorts the peaks that reach the knee, and it is not
oversampled, so a heavily clipped signal still aliases (less than the hard clip, whose corner is infinitely sharp). A real limiter
that turns the level down is a different feature.

*Where it lives.* Like the drive oversampling (4.1): not a parameter (the 113-parameter map is untouched), a setting of the plug-in
instance saved in the plug-in state as the property `softClip` only when on, so every session saved before loads with it off, and a
preset never carries it. A button in SETTINGS; not undoable. Switching it while audio runs changes the curve only above the knee,
by at most about 0.07 at full scale, so it has no fade.

*Meters.* The clip markers and counts (a sample at or above 0.9999) rarely fire with it on, because the output stays below 0 dB;
the peak meters show the real output level. The true-peak LED is unaffected.

*Tests.* The curve (untouched to the knee, odd, slope 1 above it, rising, bounded); in the processor with the gain pushed: off gives
exactly 1.0, on gives the soft clip of the same signal sample by sample, and a quiet signal is bit-identical either way; the session
round trip with a session that does not mention it; the SETTINGS button.

Left: oversampling the soft clip; a knee setting (0.7 is our choice); a gain-reduction limiter (with a lookahead and its latency).

### 🟡 4.4 Host sync improvements and time signatures (P2)
The scope grew from "use the host's time signature" to "any tempo and time signature, from the host and the Standalone", with
step sizes, longer patterns, a new preset format and a redesigned timing UI. The decisions and the six phases are in
[PLAN_timing.md](docs/PLAN_timing.md). All six phases are done (0.30.0 to 0.35.0), and the hands-on DAW pass was done before 1.0.0. The implementation notes, phase by phase:

<details>
<summary>Phases 1 to 6 (0.30.0 to 0.35.0)</summary>

**Done in 0.30.0 (phase 1, the timing core).**
- `BlockTiming` (Timing.h) carries the time signature (`numerator`, `denominator`, `barQuarters`), where the bar started
  (`barStartPpq`) and whether the signature was really given (`signatureKnown`). `finish()` works out `samplesPerBar` (one bar at the
  tempo, for any signature) and takes the host's last-bar-start when it is believable (not after the position, not many bars away),
  otherwise bar lines at multiples of the bar length from position 0. An invalid or missing signature is 4/4 and not "known".
- `GateSequencer::beginBlock` finds the position in the bar from the bar start and the bar length, so 16 steps are spread over a bar of
  any length. In 4/4 the position agrees with the old formula to within rounding (checked over a range of positions).
- The bar-synced channel LFO uses `ppq / barQuarters / bars`.
- The Standalone has its own clock, `TransportClock` (TransportClock.h): atomic tempo, signature and play request, and a position that
  only the audio thread advances. Starting begins at the first beat. It is used when the processor `usesInternalClock()` (the Standalone;
  tests switch it on). The tempo and signature are user settings (`<Transport>` in `settings.xml`, written only when not 4/4 at 120).
- **Stopped, the Standalone gate stands open** (`BlockTiming::parked`): the sequencer returns an envelope that rises to 1 over 6 ms
  and holds, shows no step, and keeps the pattern counters ready so PLAY continues from that level without a click. This is our reading
  of "when stopped the gate holds still"; a host that is stopped still runs the pattern free, as before.
- `TransportBar` (TransportBar.h/.cpp): PLAY / STOP, tempo as a `juce::Slider` bar (drag, wheel, arrow keys, double-click to type),
  TAP (`TapTempo`: average of the last four intervals, a gap over 2 s starts over), and the signature as two drop-down buttons. In a
  host it only shows the host's tempo and signature, with a note when 4/4 is assumed.
- The window grew by 22 px (802 x 620) for a transport row between the chains and the footer (MainLayout `kTransport`, `kFooter`).

*Tests.* The signature rules and bar lengths; `finish()` with and without a host bar start, with bad starts and before the project
start; the 4/4 position against the old formula; the step the plug-in reports for 16 signatures at three tempos (step 1 at the bar line
and steps 2, the middle and the last in the middle of their step; in 0.31.0 the number of steps is what the bar holds at 1/16);
a host bar start that is not a multiple of the bar length; the timing the footer
shows (7/8, none sent, nonsense); a bar-synced LFO in 3/4, 4/4 and 7/4; tap tempo; the clock (stopped, started, tempo and signature
limits); the gate stopped and playing in the plug-in; a 7/8 bar of 84000 samples on the Standalone clock; saving and restoring the
settings (and not saving them from a plug-in in a host); the transport row's place on the page and its widgets. A mutation (a fixed
4-beat bar in the sequencer) fails three of these.

**Done in 0.31.0 (phase 2, the pattern engine).**
- **Parameters.** `kNumParams` is 374. `p113` to `p117` are the step size (`StepSize`: 1/4 to 1/64), the feel (`StepFeel`), the
  length mode (0 AUTO, 1 FREE), the FREE length (1 to 32, `decodePatternLength`) and the bar fit. `p118` to `p373` are the steps and
  ties of the four patterns, 64 per pattern (`idx::patternStep (p, n)`, `idx::patternTie (p, n)`; `cellOf (index)` goes back). Steps 33
  to 64 will be appended as ids 374 and up, so nothing here has to move. The cells are bool parameters hidden from automation. The
  original's `p001` to `p040` and 2x speed `p054` stay as parameters (ids are frozen) but nothing reads or saves them
  (`isLegacyPatternParameter`; `defaultValue` is 0 for them, `legacyDefaultValue` is the original's).
- **Engine.** `PatternMemory` is one step mask and one tie mask per pattern (atomic, 32 bits) kept in step with the cell parameters by
  the parameter listener. There is no more swapping of the live pattern with stored copies, no 16-bit float-encoded masks, and the
  mirror of the audio thread now only publishes the active pattern (pattern chains, MIDI). `GateSequencer` keeps `patternNumber` (the
  chain), `previousPattern` and `playingPattern` (what is read) apart, so seeding the chain for a jump cannot change the pattern that
  is playing. `PatternLayout.h` (`computePatternLayout`) decides the number of steps, the step length, the cycle and the silent end
  from AUTO / FREE, the step size and feel, the bar and the bar fit. AUTO that fits exactly uses the old position formula
  (`floor (position / cycle * steps)`), so 4/4 at 1/16 is unchanged; the other cases use the step length and leave a silent end
  (`currentStep` 0) or cut the last step. FREE counts quarter notes from the project start modulo the cycle (the Standalone clock
  starts at 0). Shuffle and the envelope lengths follow the step length.
- **Loops and jumps.** `BlockTiming::numSamples` lets the sequencer work out where the position should be at the next block; a
  difference of more than 0.01 quarter notes plus a quarter of the block means a jump, and it plays the current step again
  (`lastStep = -1`) and seeds the chain like a transport start, so the chain lands on its first pattern at the next cycle.
- **Re-sampling.** `resamplePatterns (values, factor, newSteps)` moves step i to `round (i * factor)` for all four patterns (steps
  past the new end are dropped, steps that meet become one, ties are kept). `UltraGateAudioProcessor::changePatternTiming` is the
  user-level change (step size, feel, AUTO / FREE, FREE length, bar fit) with the factor `old step / new step` for a new step size
  (the FREE length follows, so the duration stays) or `new length / old length` for a new FREE length, as one undo step named
  "Timing: ...". AUTO to FREE starts at the length AUTO had and moves nothing. Host automation and presets do not re-sample.
- **The original's patterns.** `convertLegacyPatterns` (ParameterSpec.cpp) turns the original's values into the new ones: the
  active pattern's steps and ties are the live `p001` to `p032`, the other patterns are the 16-bit masks `p033` to `p040`; 2x speed
  becomes 1/32 with a FREE length of 16, otherwise AUTO 1/16 with 16 steps. It runs when a preset file or bundle of version 1 (or the
  XML of 0.10 to 0.12) is read (preset version is now 2, bank.json and banks.json stay at 1), and when a session has no
  `patternFormat` property (`UltraGateAudioProcessor::convertLegacySession`).
- **Undo.** All the machinery for edits in a pattern that is not in the grid (`recordStoredCellEdit`, the live pattern source) is
  gone: every cell is a parameter and an undo step is the parameter change. The preview shows a cell as number n for step n and
  `kMaxSteps` + n for tie n, with its pattern.
- **UI (0.31.0, replaced in 0.33.0).** The TIMING button opened a popup menu and the grid showed the first 16 steps; both were stand-ins
  for phase 4 (below).

*Tests (0.31.0).* The decoders and their round trips; the layout for AUTO and FREE (4/4, 3/4, 7/8, 5/4, 1/32, triplets, dotted with
and without the shortened last step, 64 steps capped at 32, a step longer than the bar, FREE limits); the parameter ids, names,
values and automation flags; the step reported for seven layouts (1/32 in 4/4, triplets, 7/8 at 1/8, 5/4 at 1/4, the shortened bar,
the silent end, FREE 12 in 7/8 and the same step after a jump of 300 quarter notes, lengths 1 and 32); the pattern chain after a
loop with and without handling (a mutation without it fails); the conversion of the original's values, a preset file of version 1
with 2x speed, a session of the original played through the plug-in, and a session of this version that is not converted again;
a chain never marking a program as modified; the re-sampling of values (finer, coarser, shorter, merged steps) and
`changePatternTiming` (one undo step, the steps where they were in time, AUTO to FREE, FREE length, step size with the length, bar
fit and feel); KEEP MY PATTERNS with the new parameters; the grid and the strips on the cells of any pattern; the undo
preview of cells.

**Done in 0.32.0 (phase 3, presets and sessions).** Preset files are version 2 (marked `formatVersion` 2; the scan cache keeps `PresetInfo::formatVersion` next to `legacy`); a version 1 file or an old XML file is flagged (`PresetInfo::legacy`, kept in the scan cache) and converted in memory, never rewritten. SAVE on such a preset opens SAVE AS with "<name> (new format)"; the BANKS menu has "Save as new format" for a preset and a bank (copies, same order and notes). An AUTO length in a converted preset or session becomes FREE, 16 steps once the signature is known and is not 4/4 (`legacyTimingPending`, resolved in `timerCallback`, not an undo step). The Starter bank holds one Init preset (revision 2); the old ten presets live on as the test fixture `Tests/fixtures/Starter.ugbank`.

**Done in 0.33.0 (phase 4, the UI).** The window is 802 x 620 for a pattern of up to 16 steps (one row, the original cell sizes) and 802 x 646 for a longer one (two rows with steps and ties 30% shorter and 8 px between the rows, `StepGridComponent::kTwoRowsExtra` = `layout::kSecondRowExtra` = 26). `MainLayout.h` is given for one row; `Content::setRows` moves everything under the gate band (the chains, the transport row, the footer, the cards) by the extra height, grows the gate cards, re-centres the gate knobs and moves the strip and the pattern strips, and the editor's `fitToContent` resizes the window at the same width (the aspect ratio and size limits follow the design height; `sanitisedSize` takes the rows). `TimingStrip` is one component that is the 20 px strip inside the step card (`timingStrip (extra)`, in place of the old hint line, whose text is now the grid's tooltip) when collapsed; open, it keeps that line where it is and adds a body that starts at the top of channel 1 (`timingPanel (extra)` is the component's bounds; `hitTest` lets clicks through everywhere else, so the pattern strips beside the line stay usable); the strip shows the reason instead of the summary while an attention is active. The grid (`StepGridComponent`) lays out its cells for its rows (`Geometry` in the .cpp), is as tall as they need, and has a second row above 16 steps (the length comes from the editor's `shownSteps`, worked out on the message thread by `currentLayout()`, so the grid follows a change even when no audio runs). The pattern strips (`PatternPreviewComponent::stepCell` and `tieCell`) draw a pattern of more than 16 steps as two lines of 16 cells in the same 296 x 16 px area. Beat lines follow the signature's denominator and an amber bar line follows the bar (`setMarks`, `endsOnMultiple`); a whole-row fill is "every step of the pattern". `TimingAttention` (header only, driven by a `TimingSnapshot` once per refresh) decides what to say: a host signature change that changes the length, a capped or remainder bar, a converted preset, a host without a signature (after about a second), and a brief note for a loop or jump (`GateSequencer::jumpedInBlock`, counted by the processor in `getPositionJumps`). The processor also publishes `TimingDisplay::valid` and `bar`. The panel being open is a user setting (`timingExpanded`, default off); an attention opens it for as long as it is needed and is not remembered. The toolbar's preset button carries a LEGACY badge for a converted preset. The TIMING button and its menu are gone. The mock-ups only helped to decide the look; the plan (an extra row only when needed, no window growth for the strip) was followed.

*Tests (0.33.0).* The grid's geometry and hit tests for one and two rows, editing the second row (a click, the whole-row fill with its undo name, the keyboard), the beat and bar lines (`endsOnMultiple` for 4/4, 7/8 and triplets, and the pixels), the attention logic for every reason (once per cause, not again after GOT IT, re-armed when the cause ends and returns, not for the Standalone, not before the first real timing, priority and the count of others, the brief loop note), the processor's bar and jump counter, and the strip in a real editor: its bounds collapsed and open, the buttons and their undo steps, the second row appearing, Escape, an attention that opens it by itself and GOT IT, and the saved size.

**Done in 0.34.0 (phase 5, settings tabs and docs).** `SettingsPage` (its own file, `SettingsPage.cpp`; the declaration is still in `SidePanel.h`) has six tabs (`AUDIO`, `INTERFACE`, `TRANSPORT`, `METERS`, `HELP`, `ABOUT`) in a 520 px panel (`layout::kSettingsPanelWidth`, as wide as the presets panel). The page is a list of `Item`s (tab, height, gap, a function that places it), so a tab is laid out top to bottom from its items; headings say PER SESSION or PER USER. New actions: the footer view, the Standalone's tempo, signature and tap count, whether the clock is the Standalone's (a host's controls are greyed out, noticed by the 10 Hz timer), and `tabChanged`, which the editor keeps in `Content::settingsTab` so the panel opens where it was left. `GlideSlider` became `NudgeSlider` (the step sizes are fields; `GlideSlider` is an alias). `Settings::tapTaps()` (3 to 9, default 5, written to `settings.xml` only when not the default) and `TapTempo::setTaps`, which sets how many intervals the average holds (taps - 1, 2 to 8, default 4, so the old behaviour is the default) and starts over when it changes; `TransportBar::tap` applies the setting on every tap. HELP and ABOUT show a summary and a button for the overlay, which is unchanged. The snapshot tool has `--settings-interface`, `--settings-transport`, `--settings-meters`, `--settings-help` and `--settings-about`. The in-app help, `TUTORIAL.md` and `README.md` describe the tabs; the tutorial has two new pictures (`two-rows.png`, `settings-transport.png`).

*Tests (0.34.0).* The tabs (what is on each, only the current tab's controls are visible, every control inside the page, the tab buttons, the callbacks of the METERS, HELP and ABOUT buttons, the footer toggle), the TRANSPORT tab's sliders (values, the callbacks, keyboard nudges, greyed out for a host), `Settings::tapTaps` (default, limits, only written when not the default) and `TapTempo::setTaps` (the last intervals only, limits, a change starts over).

**Done in 0.35.0 (phase 6, presets folder, banks script).** `PresetsPage` has a FOLDER button under the bank list (beside BANKS) and two BANKS menu items, "Open the presets folder" and "Rescan the presets folder", driven by two actions: `openFolder` (the editor makes the folder with `PresetLibrary::ensureFolder()` and opens it with `File::startAsProcess()`; the page reports a failure in its message line) and `rescanFolder` (`proc.refreshLibrary()`, then the page reads the library again with `libraryChanged` and counts what it found). Nothing in the plug-in downloads anything. `tools/make_bank.py` writes a `.ugbank` or a bank folder from a JSON description (strict: an unknown key, name or out-of-range value stops it with the path of the mistake; ids are `uuid5` of bank and preset name so that building again gives the same file; `--created` fixes the time stamp). `Tests/fixtures/Example.ugbank` is its output for `tools/example_bank.json`, and the smoke test checks what the plug-in reads from it (new format, categories, the patterns as bit masks, the timing parameters, the chain, the effects). In-app help ("MORE BANKS"), TUTORIAL (sections 9 and 10), README and CHANGELOG describe it. The pluginval pass (strictness 5, 47 VST3 validator tests, none failed) was run by hand on the 0.35.0 build; the hands-on DAW pass was done before 1.0.0.

*Tests (0.35.0).* `ensureFolder` makes a missing folder, the FOLDER button runs its action (and does nothing without one), and the example bank (every preset is new-format, the patterns, step sizes, feels, lengths, chain mode and effects come out as described).

</details>

**Done in 1.0.0.** The hands-on DAW pass, the licence decision and the release (see section 9 for the one open check).

### ⚪ 4.5 Sidechain-triggered gate (P3)
An optional sidechain bus input that triggers steps from level detection.

### 🟢 4.6 Randomizer, Mutate and Animate (P2)
Planned in [PLAN_generators.md](docs/PLAN_generators.md); all of it is built. What each release added (the implementation notes follow, one block for each, and each release's user-visible changes are in the [CHANGELOG](CHANGELOG.md)):

| Release | What |
|---------|------|
| 0.36.0 | The Randomizer engine: modules, styles, profiles, seeds |
| 0.37.0 | The RANDOMIZE panel and the RND button |
| 0.38.0 | GENERATE BANK |
| 0.38.1 | UI polish: the tempo control, the footer meter, the Standalone's title bar |
| 0.39.0 | The Mutate engine and the module-tree panel |
| 0.40.0 | Mutate in GENERATE BANK, LEARN FROM MY LIBRARY |
| 0.41.0 | Macros |
| 0.42.0 | The MORPH panel |
| 0.43.0 | The animator (0.43.1: knobs without numbers; also the generated Motion bank) |
| 0.44.0 | The animator's shape |

The notes below are in release order for 0.36.0 to 0.40.0 (Randomizer and Mutate), then run from the animator back to macros (0.43.0, 0.44.0, 0.43.1, the Motion bank, 0.42.0, 0.41.0), then LEARN FROM MY LIBRARY (0.40.0, step 2).

<details>
<summary>0.36.0: the Randomizer engine</summary>

**Done in 0.36.0 (the Randomizer engine, no UI yet).** `Randomizer.h/.cpp` (no JUCE objects, so it is the same in the plug-in, in a batch and in the tests): `randomize (values, context, options)` takes the 374 values and returns new ones for the included modules only. The modules are `rmGate` (attack, decay, shuffle), `rmPattern` (steps and ties of the selected pattern, or of the patterns of a 4-bit mask, inside the pattern's current length), `rmPatternMode` (p047 and p049; MIDI switching is never touched), `rmRouting`, `rmTiming` (the step size and feel only), `rmLevels` and, per channel, delay, filter, mod, EQ and channel. By default the routing, timing and levels are locked. **Every random number is `randomUnit (seed, key)`**, a splitmix hash of the seed and a key (module and purpose), not a draw from a running generator: a module's result does not depend on which other modules are included, and a seed means the same on every machine and build (a golden test notices a change). `AMOUNT` moves a continuous value towards the fresh one (a choice changes with that probability). `CHANGE TYPES` also changes the filter and mod type, the delay sync mode and multiplier, the LFO sync mode and the effect on / off switches; a channel that had an effect on keeps the ones that were on. The values come from a `Profile` (21 bands with a skew, and 8 chances): `Classic` is the typical range of the reference scan of the original programs, the 14 styles (the preset categories, in the order of `PresetLibrary::categories()`) start from it, several styles are combined by MIX (a profile per parameter), PICK ONE or WIDEN, and `Reach::wide` widens every band by 80 % of its width each side and moves the chances towards 50 %; the caps (feedback 0.7, resonance 0.8, drive 0.2, decay 0.9) hold in every case. The pattern generator uses the density and tie chance of the profile (or the options), ACCENT (steps on the beat of the time signature, `4 / denominator` quarters, are likelier) or EUCLIDEAN (exactly round (density x steps) steps with a random rotation); no pattern is ever silent, and ties only sit on steps. `UltraGateAudioProcessor::randomize (options)` applies the result like a preset load (changed parameters only, the pattern memory follows, the glide when SMOOTH PROGRAM CHANGES is on), records one undo step with `UndoHistory::recordBulkChange` ("Randomize", "Randomize pattern", "Randomize sound", "Randomize effects"), leaves the loaded preset loaded (it shows as modified) and returns the seed (made when the options carry none). `Settings::randomizer()` keeps the options per user (`<Randomizer>` in `settings.xml`, written only when not the default; the seed is not kept; a damaged file is repaired).

*Tests (0.36.0).* Repeatability and golden values for a seed; each module changes only its own parameters (every module, 150 seeds, types on); no module and AMOUNT 0 change nothing; a lock does not move the other modules; the types stay unless CHANGE TYPES is on and a channel keeps an effect; TYPICAL stays inside the bands and every reach inside the caps (2000 seeds); the pattern in 4/4, 3/4, 7/8 and FREE lengths 1, 5 and 32 (inside the length, never silent, ties on steps only, other patterns untouched), the selected and the chosen patterns; EUCLIDEAN counts and ACCENT; the order of the categories, bass without ties, and MIX, PICK ONE and WIDEN of two styles; the undo names; in the plug-in one undo step that restores exactly, redo, the same seed gives the same result, the preset and the clock are untouched, no module means no step; the settings round trip and repair. A mutation check (a locked module included anyway) fails many of them.

</details>

<details>
<summary>0.37.0: the panel and the RND button</summary>

**Done in 0.37.0 (the panel and the toolbar button).** `RandomizerPage.h/.cpp`: a page for the side panel (`layout::kRandomizerPanelWidth` 520) that keeps a copy of the `RandomizerOptions` and saves it through `Actions::setOptions` (the editor passes `Settings::setRandomizer`) on every change, so the toolbar button and the panel always use the same options. Its parts, top to bottom: RANDOMIZE and the SEED box (a `juce::TextEditor` limited to 18 digits; empty is seed 0, which the processor replaces by a new one) with USE LAST and the last seed; the quick choices (`kScopeMasks`); one button for each of the six general modules and the five modules of each channel; the pattern choice (SELECTED, or any of 1 to 4: `togglePattern` goes back to SELECTED when none is left, and the choices are dimmed through `isButtonEnabled` while the PATTERN module is off); CHANGE TYPES, REACH, EUCLIDEAN and COMBINE (enabled with two styles or more, its tooltip explains the current mode); AMOUNT; the 14 styles; and DENSITY, ACCENT and TIES (AUTO buttons for the density and the ties: -1 in the options; 0 % ties is a value, not AUTO). A 10 Hz timer follows the last seed when the toolbar button made a result. The editor's RND button (`randomizeToolbarButton`, between REDO and SETTINGS) calls `randomizeNow (Settings::randomizer())`, which runs `proc.randomize`, remembers the seed (`lastRandomSeed`) and says it in the status line; the arrow of the split button (like UNDO and REDO: `hasDropDown`, `onDropDown`) opens the panel. The button's click is not wrapped in `runUndoable`: the randomize records its own bulk step. To make room the preset button is 174 px (`kPresetButtonWidth`), UNDO / REDO 60 px and RND 44 px. A made seed is 1 to 999999999. `StateButton::isEnabledNow()` is new (for tests). The snapshot tool has `--randomizer-panel` (it uses the button's `openDropDown()`).

*Tests (0.37.0).* The page in the size the panel gives it: every control inside the page and no two buttons overlapping; the defaults and that every click is saved at once; the quick choices and the modules (including the second DELAY button being channel 2); SELECTED and the patterns 1 to 4 (adding, removing, none left, dimmed with the PATTERN module off); CHANGE TYPES, REACH and EUCLIDEAN; styles and COMBINE (disabled with fewer than two, cycles through its three modes); the sliders and AUTO buttons (0 % ties is not AUTO, keyboard nudges); RANDOMIZE passes the options and the typed seed, USE LAST fills the box; in a real editor the RND button fits the toolbar, does not touch its neighbours, randomizes as one undo step, does not open the panel, opens it with its arrow, and the panel's button randomizes too.

</details>

<details>
<summary>0.38.0: GENERATE BANK</summary>

**Done in 0.38.0 (GENERATE BANK).** `GenerateBank.h/.cpp`: `generateBank (GenerateRequest, GenerateSource)` writes `count` presets (1 to 128) made by `randomize` with the seeds `startSeed + i` (a start seed of 0 is made: `1 + nextInt (999999999 - count)`). `ug::generate` has the naming helpers (`numberWidth`: 2 digits, 3 from 100, 4 from 1000; `cleanPrefix`: `PresetLibrary::sanitiseName`, shortened to `48 - 1 - width` characters, trailing `-`, `.` and spaces removed; `presetName`; `highestNumber`; `freeBankName`, which numbers a taken bank name with " (2)"; `describeOptions`). A new bank is made with `createBank`; an existing bank is scanned and numbering starts after the highest `Prefix-NN` (case does not matter); a name that is taken is skipped, never overwritten. Metadata: the category comes from `primaryStyle (options)` (PICK ONE uses the pick of the seed, MIX and WIDEN the lowest chosen style, none the source's category or "Random"), the tags are "Generated", the chosen styles and the source's tags, the author is `Settings::defaultAuthor()`, the description says the seed, the amount and the source preset. `GenerateBankPage` is the form (an in-panel page like the others, `panelGenerate`); `RandomizerPage::Actions::generateBank` (the GENERATE BANK... button) opens it from `PluginEditor` after the click (`showPanelLater`, because the button's panel is replaced). DONE opens the browser on the bank (`pendingBank`) and CANCEL goes back to the RANDOMIZER panel. `Settings::Generate { prefix, count }` is per user and written only when not default (prefix at most 40 characters, count 1 to 128). `UltraGateAudioProcessor::currentValues()` and `randomizerContext()` are new public helpers.

*Tests (0.38.0).* The naming helpers (widths, the 48-character limit, the highest number, case, other prefixes); a new bank with names, seeds (a preset equals one `randomize` with its seed), categories, tags and description; a taken bank name is numbered and nothing is overwritten; continuing after the highest number in an existing bank, three digits from 100; PICK ONE, MIX and no style; the errors (count, prefix, no module, missing bank) write nothing; the largest batch (128); the settings round trip and repair; the form (live example names, nothing is run without a bank, the request it builds, DONE and CANCEL); and in a real editor RND arrow -> GENERATE BANK... -> GENERATE makes the bank, remembers the prefix and leaves the loaded sound alone.

</details>

<details>
<summary>0.38.1: UI polish</summary>

**Done in 0.38.1 (UI polish).** `TempoSlider` (in `SidePanel.h`, a `NudgeSlider`) is the one tempo control: straight (no skew), `snapValue` rounds a drag to a whole BPM (`DragMode != notDragging`), the arrow keys step 0.1 (`step`), Shift 1 (`fineStep`), Page Up / Down 10, and `mouseWheelMove` moves 1 BPM a notch (Shift 0.1). The settings tab has a `juce::TextEditor` (`Tempo value`, committed by Enter or when it loses focus, clamped and rounded to 0.1, Escape restores) and `-` / `+` buttons; the footer's `TransportBar` uses the same slider class as a `LinearBar` with a drag sensitivity of 450 px. `LevelMeterComponent` is 330 x 34 (`kRowHeight` 16, `kRowGap` 2, `kLabelWidth` 32): `paintRow (bounds, level)` draws the LEVEL row and the LUFS row, so `Settings::Meters::footerView` and the FOOTER buttons are gone (an old `footer=` attribute is ignored). `layout::footerMeters()` is at (436, kFooter.y - 17) and the status line is 302 px wide. The METERS side panel is gone: `SettingsPage::Actions::createMetersView` returns a `MetersPage` that the METERS tab owns and places in the room that is left (`layout::kSettingsPanelWidth` is 620); the footer meter's double-click calls `Content::showSettingsTab (metersTab)`. `showAbout` and the about overlay are gone (the ABOUT tab holds the text). Beat dividers are `textSecondary` at 0.8 alpha, 2 px wide, and the bar line is 3 px. `UltraGateLookAndFeel::createDocumentWindowButton` and `drawDocumentWindowTitleBar` make the Standalone's title bar legible: the editor puts its look on the `juce::DocumentWindow` it sits in (`parentHierarchyChanged`, Standalone only) and takes it off in its destructor. The snapshot flags `--meters-panel` and `--about-panel` now show the METERS and ABOUT tabs.

*Tests (0.38.1).* Typing a tempo (decimals, a comma, junk, below and above the range), the arrow keys (0.1 and Shift 1), `snapValue` (drag vs. keys), the wheel, the `-` / `+` buttons, the footer slider (straight, same keys, `snapValue`), the two-row meter painting at three sizes, the METERS tab holding a visible `MetersPage` inside the page (and hidden on other tabs), the ABOUT tab with no button, and the footer layout (version, status, meters and transport do not overlap, the meters stay on the page).

</details>

<details>
<summary>0.39.0: Mutate, the engine and the panel</summary>

**Done in 0.39.0, step 1 (the Mutate engine).** `Mutator.h/.cpp`: `mutate (current, context, sources, RandomizerOptions, MutateSettings, MutateReport*)` works on the 374 values like `randomize` and takes its modules, DIVERGENCE (`amount`), patterns and seed from `RandomizerOptions`; `MutateSettings` has the method (`swap` or `crossover`), the scope (`bank` or `library`, used by the processor) and the partner index. `moduleParameters (module)` is the table of the parameters each module owns (a test checks that everything the Randomizer can change belongs to a module, and that the modules do not overlap). A random number is `randomUnit (seed + kSalt, module * 4096 + k)`, so a result for one module does not depend on the others and Mutate and Randomize do not make the same choices from one seed. SWAP: for each included module up to 8 draws look for a source that has something different to give; CROSSOVER: one partner (given, or drawn from the sources that are a different sound); a module is replaced when its roll is below DIVERGENCE, and when none is, the one nearest to being chosen is (a mutation always changes something). A channel that had an effect on keeps one on. PATTERN MUTATION runs 1 to 3 operations (DIVERGENCE above 0.4 and 0.8) on each chosen pattern inside its length: flip (with now and then a tie), rotate, thin (every second step), fill (mostly beside existing steps) or another preset's pattern (weights 0.40 / 0.15 / 0.10 / 0.10 / 0.25, the last only from a source with the same step size, feel and length that has a step in the pattern); never silent, ties only on steps. `MutateReport` has the changed modules, the partner and how many sources were usable. `UltraGateAudioProcessor::mutate (options, settings, const PresetRef* partner)` builds the sources from `PresetLibrary::scan()` (the loaded preset is never one; with styles only presets of those categories; a given partner is added even when outside them) and returns a `MutateOutcome` (`done`, `noSources` or `unchanged`, the seed, how many sources, the changed modules, the partner's name); `applyGeneratedValues` is the code `randomize` and `mutate` share (changed parameters, pattern memory, glide, one bulk undo step).

*Tests (0.39.0, engine).* The module table (disjoint, in range, complete against the Randomizer); locks over 200 mixed seeds (only included modules change, only the selected pattern, the report matches, an effect stays on); MODULE SWAP (every changed module equals that module of some source, from several sources); CROSSOVER (one partner, a given partner is used, a source that is the current sound is not, DIVERGENCE 1 takes every included module); DIVERGENCE 0, no module, no source, only copies; a low DIVERGENCE still changes something (98 of 100 seeds); determinism and variety; pattern mutation (only chosen patterns and cells inside the length, never silent, ties on steps, a one-step pattern survives, another preset's pattern only with the same rhythm); undo names; and in the plug-in the sources by scope and category, one undo step, undo and the same seed, a made seed, the partner and its name, and nothing recorded without a source. A deliberate break of the locks was caught by three checks.

**Done in 0.39.0, step 2 (the panel).** `RandomizerPage` is rebuilt as a module tree (`ModuleTree.h/.cpp`: `LockButton` with unlocked / locked / mixed states, `GroupButton`, `SlotButton`, `ModuleSlot`, `ModuleGroup`; `ModuleSummary.h/.cpp`: `describeModule`, `describePattern` and `describeModules` give the text beside each module and in messages). `Settings::Generator { mutate, method, scope }` (an element `<Mutate on= method= scope=>`, written only when not the default) keeps the mode; the module mask, amount, styles and the rest stay in `Randomizer`. `PluginEditor::runGenerator` randomizes or mutates by mode and returns a `RunResult` (a long text for the panel, a short one for the status line); the toolbar label is RND or MUT. Semantics: ALL uses the saved options and respects locks; a slot trigger changes that module even when locked; a group trigger changes its unlocked modules (all of them when the group is entirely locked); the pattern group follows FOLLOW SELECTED (the selected pattern, else the mask, else all four); a group lock locks everything when any module is unlocked, else unlocks everything. In MUTATE mode the options that only make fresh values are dimmed and GENERATE BANK is disabled (a batch that uses `mutate` is the next step). The panel is 620 px wide. *Tests:* the saved mode and its repair from a damaged file, `describeModules`, and the panel block (tree layout, triggers, locks, groups, FOLLOW SELECTED, both modes, the toolbar label, the result line, GENERATE BANK enablement).

</details>

<details>
<summary>0.40.0: Mutate in GENERATE BANK</summary>

**Done in 0.40.0, step 1 (Mutate in GENERATE BANK).** `GenerateRequest` has `mutate` and `mutateSettings` (method, scope; the partner is always chosen by each preset's seed); `GenerateSource` has `loaded` (the loaded preset, never a source) and `scopeBank` (the loaded preset's bank, or the host program bank). `collectMutateSources (loaded, bankScope, scope, styles)` in `GenerateBank.cpp` returns the values and refs of the sources (bank or library, chosen categories, not the loaded preset); `UltraGateAudioProcessor::mutate` uses it too. `generateBank` gathers the sources once before it writes anything (so the new presets are never sources of each other), stops with a reason and no bank when there are none ("no other preset to take from") or when every one is the same sound as the current one (a probe `mutate` with the first seed reports `usable == 0`), then makes preset *i* with `mutate (source.values, context, sources, options with seed start + i, settings with partner -1)`, the same as one MUT with that seed. The category is the starting sound's (the one chosen style when there is no category, else "Random"), the tags "Generated" and "Mutated" plus the styles and the starting sound's tags, and the description "Generated by Mutate (SWAP), seed N, divergence P %, from "X"" with ", with "Partner"" for CROSSOVER. `describeOptions (options, &mutateSettings)` writes the form's line ("Mutates ... DIVERGENCE ... SWAP, taking from the whole library"); `GenerateBankPage::Start` has `mutate` and `mutateSettings`, which the editor fills from `Settings::generator()`. *Tests:* the source gathering (bank, case, categories, loaded preset, missing bank, library), a batch equal to `mutate` with the same seeds, the tags, category and description, a CROSSOVER batch with named partners and locked modules unchanged, the loaded preset left out and styles choosing the sources, the two error cases (no bank is made), the description lines, and the form passing the mode on.

</details>

<details>
<summary>0.43.0: the animator</summary>

**Done in 0.43.0 (the animator).** `Animator.h/.cpp` (`namespace animator`, no JUCE objects beyond strings): `pathName`, `pointAt (path, phase)` (twelve closed curves inside the unit square: square, circle, triangle, diagonal, wave, multi-wave, figure eight, Lissajous 3:2 and 3:4, roses of 3, 4 and 5 petals; open shapes go out and back so every path is continuous at the wrap), `position (settings, phase)` (REVERSE is `1 - phase`), `tripBars (index)` (1/4 to 32 bars), `quantisedHz`, and `Engine`, the clock the audio thread runs once per block: `advance (settings, Block { playing, bars, blockBars, blockSeconds, pattern }, enabled)` returns the phase. FOLLOW while playing is `bars / trip` (no state, so a loop, a jump or an offline render repeats); stopped (or after a stop) a clock of bars carries on from the last block's end; a free (Hz) trip counts seconds. RETRIGGER measures from `anchorBars`, set when the pattern (`patternMemory.livePattern`) changes, the transport starts, the animator is switched on or the mode is chosen. FREEZE holds the phase it had; FOLLOW then goes straight to the clock. Disabled, nothing moves. **Settings:** `AnimatorSettings { path, reverse, sync, bars, hz, mode }` is in `MacroLayer::animator` (so presets, undo, the session and the bank files carry it; `"animator"` object inside the optional `"macros"` block, tolerant of damage, `hz` quantised to four decimals; a layer is empty only when the animator is default too). **Parameter:** `kNumParams` 385, `idx::animatorOn` p384 (bool, off, automatable; `isAnimatorParameter`, not written to a preset when off); `isPuckParameter` is now only the two coordinates. **Audio side:** `applyMacroLayer` publishes the settings as atomics and puts the puck where the path has it; `runAnimator` (first thing after the timing in `processBlock`) advances the engine and stores `animX`, `animY` and `animPhase`; `livePuck()` is the animator's place while `animatorOn` is set, else Morph X and Y, and `macroValue` uses it. **Processor:** `setAnimatorEnabled` (switches the morph on first as its own undo step; the parameter is a gesture so the host sees it), `setAnimatorSettings (settings, undoName)`, `getLivePuck`, `getAnimatorPhase`; `applyDefaultMacros` keeps the animator. **UI:** `MorphPage` has the animator in its right-hand column (ANIMATOR ON / OFF, twelve `PathButton`s drawn with their paths, REVERSE, SYNC, a speed slider that is steps when synced and a skewed 0.02 to 5 Hz otherwise, FOLLOW / RETRIGGER / FREEZE); the speed drag previews through `previewMacroLayer` and records one step when it ends (starting from the layer the drag began with); `MorphPad` draws the path and a fading trail while animating and ignores the mouse and keys; the corner numbers inside the pad were removed (the ones by the buttons stay). **Smoothness:** the editor's `MotionTimer` (30 Hz) runs `refreshMacros` only while the animator is on (started and stopped by `Content::refresh`, which stays on the 100 ms timer); `MorphPage` switches its timer between 15 and 30 Hz; `MorphPad` caches the drawn path (by path index and pad area; REVERSE does not change the curve). A puck moved by host automation alone still refreshes at the slower rates. *Tests:* the paths (inside, closed, continuous, wrapping, named), the trip lengths, the engine (locked phase and jumps, stopped carry-on, retrigger on start and on pattern, freeze, disabled, free Hz), the layer (round trip, default not written, damage), the parameter, the processor (the on switch and its undo steps, settings steps, the macro and the controls following the puck on every path position, reverse, retrigger, freeze, free, off again), presets, sessions, GENERATE BANK, MUTATE, and the panel in a real editor.

</details>

<details>
<summary>0.44.0: the animator's shape</summary>

**Animator shape (0.44.0).** `AnimatorSettings` gained `size`, `stretch`, `rotate`, `moveX`, `moveY`, `start`, `flip` and `locked` (`isPlainShape`; `operator==` and the file format include them: optional keys, written only when they differ from the defaults; `animator::sanitised` limits and quantises every field, also in `fromVar`). `animator::Shape` (`makeShape`, `at`, `framePoint`): the base curve (about the middle of the pad) is flipped, stretched (`sx1`, `sy1`: only one is below 1), turned and made smaller (`f = size * fit`, where `fit <= 1` is what keeps the stretched, turned curve inside the pad at SIZE 100 %, from the maximum reach of 1024 samples of the curve) and moved by `moveX` and `moveY`, which are shares of the room left on each side (`roomPos/NegX/Y`, from the shaped curve's extent), so a path never leaves the pad (`at` also clamps); MOVE Y is up when positive. `plain` (no geometry) returns `pointAt` unchanged, and REVERSE and START change the phase before the curve (`t = (reverse ? 1 - phase : phase) + start`). `movedTo`, `rotatedTo` and `scaledTo` are the inverse: from a place of the pad they give the settings (the move divides the shift by the room; the rotation handle is above the frame, so straight up is 0 degrees; the corner handle gives the stretch from the ratio of the pulled width and height and the size from what is left, with `keepRatio` changing only the size), `plainShape` resets. **Audio:** `applyMacroLayer` publishes the new fields as atomics and `runAnimator` makes the shape again only when the settings change (`animShape`, `animShapeFor`; `prepareToPlay` resets it). **UI:** `MorphPage` has `ShapeDial` (a `KnobSlider` with a label that shows the value on hover, like the knobs; a drag previews with `previewAnimator` and is one step through `shapeGesture`), the EDIT SHAPE, LOCK SHAPE, FLIP and RESET buttons (EDIT is kept in the editor, `Actions::isEditingShape`), and `MorphPad` draws the shaped path, the dashed frame and the handles (`getHandles`: kept on the pad so they can be reached; `dragAt`), takes the drags (`dragMove`, `dragRotate`, `dragScale` through `Callbacks::shapeDrag`), the wheel and the double-click, and does nothing while the shape is locked; the path is cached by the settings and the pad's size. *Tests:* the limits and quantising, the plain shape, size, stretch, flip, rotation (a turned square keeps touching the edges; every path, turn, stretch and move stays inside the pad), move, START, the inverse functions, the file format and damage, the processor (the puck on the shaped circle), and the panel (the dials, a drag as one step, FLIP, RESET, EDIT with the move, turn, Shift steps, size, wheel and double-click, the lock and EDIT off).

</details>

<details>
<summary>0.43.1: knobs without numbers</summary>

**Knob readout (0.43.1).** `UltraGateLookAndFeel::drawRotarySlider` skips the number when the slider has the property `noReadout` (set by `LabeledKnob`; the macro strip's dials already had no text and the MORPH panel's keep theirs). `LabeledKnob` paints `getLabelText()`: the short name, or `formatParameterValueShort` of the parameter's own value (the set value, never the macro's effective one) while `isShowingValue()` (the mouse is over the 13 px label strip, `updateHover` from an event of the knob or, through `slider.addMouseListener (this, false)`, of its dial, decided by the event's position; or the dial is being dragged). The value follows the dial and the host's automation while shown. The doc images made at 0.43.0 still show the old numbers; they are made again at the next build. *Tests:* the property, the label text on the label, on the dial, off the knob, while dragging, following a change, and on a knob a macro drives.

</details>

<details>
<summary>The generated Motion bank</summary>

**Generated Motion bank (0.43.0).** `Tests/MakeBanks.cpp` has a third spec, UltraGate Motion (`BankSpec::motion`, seeds from 9000000): Essentials-style sounds plus `motionLayer (values, seed)` (`macros::defaultLayer`, four `morph::randomise` snapshots, the morph mask 127 so Gain stays put, an animator from `randomUnit (seed, 9100 + n)`: path, reverse 30 %, SYNC 88 %, 1/2 to 8 bars, 0.1 to 0.4 Hz, FOLLOW 70 % or RETRIGGER) and `animatorOn` set; `render` takes the macro layer (`previewMacroLayer`, set before the values) and `cornerRejection` plays each candidate with the animator off and the puck on each corner (audible, no clipping). About 12 % of candidates survive (most are dropped for clipping), so the generator needs about 1000 renders (five minutes). `--make-banks <folder> --motion-only` writes only this bank and reads the names of the banks already in the folder so that it does not repeat them. `prepareToPlay` now resets the animator engine and puts the puck at the start of the path, so a render always starts the same way. The bank test checks every preset (eight macros, the morph on for 1 to 7, differing snapshots, the animator on, tags, description, the puck parameters at 0), that the names are new, that a preset loads with its layer, and that the other two banks have no motion.

</details>

<details>
<summary>0.42.0: the MORPH panel</summary>

**Done in 0.42.0 (the MORPH panel).** `Macros.h/.cpp`: `MorphSettings { enabled, mask (default 0xFF), snapshot[4][8] }` (`isDefault`, `drives`) lives in `MacroLayer::morph`, so presets, undo, sessions and bank files carry it with the names and assignments (`"morph"` object inside the optional `"macros"` block: `enabled`, `mask` only when not 255, `snapshots` 4x8; tolerant of damage; a layer is empty only when the morph is default too). `namespace morph`: `cornerX/Y`, `weights` (bilinear), `blend`, `randomise (seed)`, `store`, `clearSnapshots`. Snapshot values and assignment amounts are quantised to four decimals (`quantised()`, in `randomise`, `store`, `assign` and `fromVar`) because without it a saved preset looked modified for ever. **Parameters:** `kFirstPuckParam` 382, `kNumParams` 384, `idx::puckX/puckY` (`isPuckParameter`; names "Morph X/Y", default 0, a percentage, automatable); `isMacroParameter` ends at `kFirstPuckParam`; a puck at 0 is not written to a preset. **Audio side:** `applyMacroLayer` publishes `morphSnapshot[32]`, then `morphMask`, then `morphOn`; `macroValue (macro)` is the bilinear blend of the four snapshots when the morph is on and the macro's bit is set, otherwise the macro parameter, and `effectiveValue` uses it (the macro's own parameter value is kept underneath). **Processor operations** (each one undo step through `setMacroLayer`): `setMorphEnabled`, `setMorphSwitch`, `setAllMorphSwitches`, `randomizeSnapshot (corner, seed)` (switches the morph on), `captureSnapshot (corner)` (stores `macroValue`), `clearSnapshots`, with `getMacroValue` and `isMacroMorphed`; `applyDefaultMacros` and `clearMacros` keep the morph, INIT or loading a preset replaces the whole layer. **UI:** `MorphPage.h/.cpp` (`MorphPad` with keys, `CornerButton` dice or store, a `Column` per macro with a dial and a MORPH switch, the power button, the readout and weights, ALL ON / ALL OFF / CLEAR SNAPSHOTS, a 15 Hz timer; when a macro leaves the morph its dial returns to the macro's own value), `MacroStrip` (a MORPH button at the right end, slots (width - 74 - 4) / 8 wide, a morphed dial shows the value, is disabled and dimmed), `Content::puckGesture` (the first drag switches the morph on and opens one undo group "Move the morph puck" plus change gestures on both puck parameters). `Mutator::sameSound` ignores everything from `kFirstMacroParam` up. *Tests:* weights and blend, snapshots, file round trip and damage, undo, an audio test with the puck, presets, sessions, GENERATE BANK, MUTATE with a puck-only difference, and the panel in a real editor (button, open and close, layout, dice and store, dials following, pad mouse events and keys, switches, buttons). `--morph` snapshot flag.

</details>

<details>
<summary>0.41.0: macros</summary>

**Done in 0.41.0 (macros).** `Macros.h/.cpp` (no JUCE objects beyond string and var): `MacroLayer { names[8], assignments }` and `MacroAssignment { param, macro, amount }`; `macros::isTarget` (the continuous knobs; the delay time and LFO rate are excluded because they are steps while synced), `effective (stored, amount, macro)` = `clamp (stored + amount * macro)`, `defaultAmount (stored)` (to the far end of the travel), `assign` / `unassign` / `clearMacro`, `defaultLayer (stored)` (the eight default macros), `describeTargets`, and `toVar` / `fromVar` (the preset file's `"macros"` block, tolerant of damage). **Parameters:** `kFirstMacroParam` 374, `kNumMacros` 8, `kNumParams` 382; `idx::macro (n)`; `isMacroParameter`; defaults 0, shown as a percentage, automatable; `isCellParameter` ends at `kFirstMacroParam` (the pattern listeners and masks too). Because the macro values are parameters they are in the undo history, the modified check, the session and the preset values for free. **Layer:** `UltraGateAudioProcessor::macroLayer` (message thread, under `macroLock`) and, for the audio thread, `macroSlot[kNumParams]` (the macro, -1 for none) and `macroAmount[kNumParams]`, published by `applyMacroLayer`; `effectiveValue (index)` applies the macro and is what `readChainParams`, the gate's attack, decay and shuffle and the gain smoother read (every block; the chains already smooth per sample, so a moving macro does not step with the block). `getMacroLayer`, `setMacroLayer (layer, undoName)`, `assignMacro`, `unassignMacro`, `setMacroAmount`, `renameMacro`, `applyDefaultMacros`, `clearMacros`, `previewMacroLayer` (a drag, no undo step), `getEffectiveValue`, `getMacroOf`. **Undo:** `UndoHistory::recordBulkChange` takes an optional layer before and after (`ApplyValues` gets a `const MacroLayer*`); a change of the layer alone passes the same values twice, a preset load records both layers, and the preview says "Macro names and assignments". **Presets:** `PresetInfo::macroLayer`; `PresetLibrary::readFile` / `save` take the layer; every place that reads a preset and writes it again (rename, update info, import, "new format" copies, bundles, export, repair ids, the scan cache) keeps it; the format version stays 2 (the block is optional, a macro at 0 is not written, an older UltraGate ignores both); `loadPresetInfo` applies the preset's layer, `setActivePreset` remembers it as the reference for the * (`activeReferenceMacros`), the session keeps it as a `macros` property (JSON). `GenerateSource::macroLayer`: a batch keeps the starting sound's macros. `Mutator`: `sameSound` ignores the macro values. **UI:** `MacroStrip.h/.cpp` (eight `Slot`s: a `KnobSlider` attached to the macro's parameter, the number, the name and "n controls" or "click controls"; click the name arms, double-click or F2 renames, right-click a menu; `Actions` for the editor), `LabeledKnob` (`MacroInfo`, `paintOverChildren`: range ring from the stored position, a dot at the live one, the number badge, a thicker ring when highlighted; `onAssignClick` through `KnobSlider::interceptMouseDown`; `extendContextMenu`), `Content` (`assigningMacro`, `hoveredMacro`, `assignClick`, `addMacroMenuItems`, `refreshMacros`, Esc via `cancelAssigning`) and `MacroRangeEditor` (a call-out slider; it previews while dragged and records one step when it closes, and only touches the processor while the editor is alive). **Layout:** `layout::kMacroBand` (y 578, 32 px) and `kMacroBandHeight` 34 move the transport row (now level with the meter's top row) and the footer; `kDesignHeight` is 654 (680 with two rows). The strip is under the chains, so `Content::setRows` moves it with them. `theme::macro` (violet, brighter in high contrast). *Tests:* the model (targets, arithmetic, assigning, names, the default set, file round trip and repair), the parameters, the processor (assign, undo and redo, the modified check, the range, rename, defaults, clear, and an audio test that a macro at 1 silences the gate and a macro at 0 sounds as if there were none), presets (layer and values kept, a preset without macros clears them, undo of a load restores them, INIT, sessions, rename, info, move, "new format", export and import of a preset and a bank, a damaged block, GENERATE BANK, MUTATE), the editor (strip place, dials both ways, names and counts, badges, arming, assigning and taking away, a control that cannot be driven, Esc, renaming, the knob's menu, the range as one step, two rows) and the layout.

</details>

<details>
<summary>0.40.0: LEARN FROM MY LIBRARY</summary>

**Done in 0.40.0, step 2 (LEARN FROM MY LIBRARY).** `RandomizerOptions::learn` (saved as `learn=` in `<Randomizer>`) and `RandomizerContext::learned` (a pointer the caller keeps alive). `Randomizer.h/.cpp`: `LearnedProfiles { profile[14], presets[14], has (style) }` (`kMinPresets` 8), `learnProfile (presets, base)` and `learnProfiles (byStyle)`; `resolveProfile (options, learned)` uses a style's learned profile when `options.learn` is on and `learned->has (style)`, else `profileFor`. `learnProfile` takes, for every `BandSlot`, the 10th to 90th percentile (linear between neighbours; a band narrower than 0.02 is widened by 0.01 each side; the skew of the built-in band stays; fewer than 4 samples keep the built-in band) and, for every `ChanceSlot`, the fraction of the presets (or channels) that do it, kept within 0.05 to 0.98. An effect's settings (delay feedback and level, the free delay time, the filter, the mod, the EQ) are sampled only where `fxOn` is set; the delay time and the LFO rate only in free mode; the pattern density is steps on over the steps in a bar of 4/4 (the preset's own step size and feel) for every pattern that has a step, and the tie chance is tied steps over steps on. `GenerateBank.cpp`: `learnProfilesFromLibrary()` scans the library and groups the values by `meta.category` (case does not matter); `describeLearned` writes the note. `UltraGateAudioProcessor::randomize` and `generateBank` learn when `options.learn` and a style is chosen (a batch once, before it writes, so the presets of the batch are not learned from each other); Mutate ignores it. The panel has `LEARN FROM MY LIBRARY` and a note (`updateLearnNote`; the library is read when the tab opens or the button is pressed, not on every change; `Actions::learnedSummary`). *Tests:* the learned band, a filter that is off not counting, the density and tie chance, the kept skew, too few samples, 8 presets learn and 7 do not, learned ranges used only with LEARN on and a context that has them, none chosen means Classic, the library grouping and the note, a batch following the learned decay (and the built-in one with LEARN off or too few presets), the panel button and note in both modes, and the saved option.

</details>

### 🟡 4.7 Generated banks (P2)
Three banks of 127 presets each, made with the Randomizer and kept in `generated/` (not shipped yet; see its README for the recipe): **UltraGate Essentials** (TYPICAL reach), **UltraGate Explorations** (WIDE reach,
Euclidean rhythms, blended styles) and **UltraGate Motion** (Essentials-style sounds with the default macros, four random morph snapshots and the animator on a path). Every candidate is played through the plug-in
and kept only when it is audible, does not clip and really gates (Motion presets must also behave with the puck on each corner); the sounds were checked by measuring, not by listening. What is left: listen and keep the
good ones (2.3), make them again when the Randomizer's ranges are tuned, and optionally vary the shape of the Motion paths.

---

## 5. Quality and testing

### 🟡 5.1 Host validation (P1)
**pluginval passes** (strictness 5, run by hand on 2026-11-24 on the VST3 of 0.25.0, again on 0.28.0 after the smoothing,
crossfade and routing changes, on 0.31.0 after the time signature, transport and pattern parameter changes, with 374
parameters, on 0.32.0 after the preset format and Init bank changes, on 0.33.0 after the two-row grid, timing strip and window resizing, and on 0.35.0 (with the tabbed settings and the presets folder button) on 0.36.0 (the Randomizer engine, 374 parameters unchanged), on 0.41.0 (382 parameters), on 0.42.0 (384 parameters, the morph puck), on 0.43.0 (385 parameters, the animator) and on 0.44.0 (385 parameters, the animator's shape), on 0.45.1 (385 parameters, the debug report and the pattern chain fix), on 0.46.0 (385 parameters, the paged help) and on 0.47.0 (385 parameters, the colour roles, pictures and the pinned help) and on 0.47.2 (385 parameters, the help in a window of its own and the neutral headings) and on 0.47.3 (385 parameters, the licence, notices and headers) and on 0.47.4 (385 parameters, the refactoring pass: the test suite, persistence, editor and processor code) and on 0.47.5 (385 parameters, the refactoring follow-ups: the generators under golden test, the library and report split, the editor's forms and macro assigning in their own classes, the faster test suite); 0.43.1, 0.45.0 and 0.47.1 were not run on their own; the VST3 validator ran 47 tests, none failed): every test, including opening the editor cold
and warm and while processing, audio processing at 44.1, 48 and 96 kHz with blocks of 64 to 1024, plugin state, automation (with
sub-blocks of 32), editor automation, automatable parameters, the VST3 validator, the locale, bus layouts and editor DPI
awareness. It reported 128 programs, no latency (also with Drive oversampling, which is zero-latency by design) and a tail length
of 2 seconds (the longest delay). Re-run it after changes to the audio path, the state or the editor. The command line and
the output are not kept here; run it on `build\UltraGate_artefacts\Release\VST3\UltraGate.vst3`.

Still open: nothing has been loaded in a real DAW yet, so check by hand in at least one host (two if possible):
- the program list: 128 slots, the first bank's presets named, the rest "(empty)", and MIDI program change loading presets (the
  VST3 wrapper reads the program count once, which is why it is fixed);
- first run: the Starter bank is installed when the plugin is first prepared or its editor opened, and nothing is written while
  the host only scans it;
- Ctrl+S, Ctrl+Z and the arrow keys reaching the editor (hosts keep some keys), file dialogs and popup menus inside the plugin
  window, and window resizing;
- saving and reloading a project (preset, bank and settings come back), and several instances sharing the presets folder.

### ⚪ 5.2 UI interaction tests (P2)
The smoke test renders a snapshot but does not drive the mouse. Add tests for step and tie painting, pattern buttons, cyclers,
the multiplier toggles and the browser (star clicks, right-click and MOVE menus, drag gestures, file dialog callbacks).
Popup menus and native dialogs are the hard part: wrap them behind injectable functions, as the SAVE AS form's confirmation
already is.

### ⚪ 5.3 Automation and threading checks (P2)
Stress test parameter automation from a second thread while processing, and run under ThreadSanitizer or similar where available.

### 🟢 5.4 Continuous integration (P2)
A GitHub Actions workflow (`.github/workflows/ci.yml`, running on GitHub since 1.0.0): on every push to main and every pull request it builds the VST3, the Standalone and the test program on `windows-2022` (Visual Studio 2022), runs
`UltraGateSmokeTest`, builds and tests the installer, and validates the VST3 with pluginval 1.0.4 (pinned, checked against its SHA-256) at strictness 5. `.github/workflows/release.yml` publishes a release when a `v<version>` tag is
pushed: it checks the tag against `CMakeLists.txt` and the CHANGELOG, runs all of the above, and attaches the installer, a zip of the VST3 and `SHA256SUMS.txt` with the CHANGELOG section as the notes. Still open: caching JUCE, and running the tests
with the licence check compiled in. The pluginval download is retried up to five times, because GitHub's download servers sometimes fail (a `jwt:expired` error stopped one run).

---

## 6. Build and distribution

### 🟢 6.1 Installer and packaging (P3)
An installer (`installer/`, Inno Setup; built by `installer\build-installer.ps1`, tested by `installer\Test-Installer.ps1`): the VST3 and the Standalone each in a folder you choose, all users or just you, the four preset banks into
`%APPDATA%\UltraGate\Presets` with a keep / replace / none choice, Microsoft's Visual C++ runtime only when it is missing, and an uninstaller that never removes presets. Not code-signed yet (Windows may warn about an unknown publisher).

### ⚪ 6.2 Other platforms (P3)
macOS (VST3 and AU) and Linux builds. This needs a review of path handling in `LicenseManager` and of the MSVC-only compile
options in `CMakeLists.txt`.

### ⚪ 6.3 Version stamping (P3)
The version is already shown in the footer and ABOUT (from `project(... VERSION ...)`). Still open: embed the git revision at
configure time.

### 🟡 6.4 JUCE licence and third-party notices (P1)
**Decided (0.47.3): the whole project is AGPLv3, copyright Jared Mathes** (`LICENSE`, the official text; `THIRD_PARTY_NOTICES.md`). JUCE 8 is offered under the AGPLv3 or a commercial licence; UltraGate uses
it under the AGPLv3, so the plug-in has to be AGPLv3 too (a closed-source or non-commercial-only release would need the commercial licence). CC BY-NC-SA was considered and rejected: it is not open source,
Creative Commons advises against it for software, and it is not compatible with the AGPL. The VST3 SDK inside JUCE is dual-licensed (Steinberg VST3 License or GPLv3) and is used under the GPLv3.
Documentation, the in-app help and its pictures are under the same licence (one licence for everything), because they are compiled into the plug-in.
**Still to do:** notices in an installer (when there is one); check the list of
bundled libraries in THIRD_PARTY_NOTICES.md when JUCE is updated; and, if outside contributions are accepted, decide whether to ask for a contributor licence agreement (it is what would allow selling a
closed-source version later).
**Done (0.47.3):** every source file (`Source`, `Tests`, `tools`, `CMakeLists.txt`) has a two-line SPDX header (`AGPL-3.0-or-later`, copyright Jared Mathes); a licence paragraph in SETTINGS > ABOUT and a License section in the README; the preset banks are confirmed as UltraGate's own (made with Randomize and GENERATE BANK, checked for clipping and audibility) and say so in THIRD_PARTY_NOTICES.md. The headers say "or any later version"; change to `-only` by find and replace if that is not wanted.

---

## ⚪ 7. Licensing (P3)

The current key check is a placeholder (`UG-XXXX-XXXX-CCCC` with a simple checksum) and is compiled out by default
(`ULTRAGATE_ENABLE_LICENSE_CHECK=OFF`). If licensing is ever used for real, it needs a signed-key scheme, an activation UI and
clear unlicensed-state messaging in the editor.

---

## 🟡 8. Documentation (P2)

- Keep `README.md`, `TUTORIAL.md` and `CHANGELOG.md` up to date with behaviour changes, and refresh `docs/images/` when the UI
  changes (`UltraGateSmokeTest.exe --snapshot` renders the editor). Each release also adds its implementation notes here.
- The two design specifications written for the first versions (a DSP one and a UI one) are kept privately and are not part of the repository.
- `docs/UI_COLOR_REPORT.md` is the colour scheme as of 0.33.0 plus the macro colour added since; refresh it when the palette changes.

---

## 9. Open items

Everything not done, in a suggested order. The numbers point to the items above.

> [!IMPORTANT]
> 🟢 1.0.0 was validated with pluginval in CI and on an installed copy, and tried by hand in a DAW. One check is left.

**🔴 Open**
1. **A screen-reader check** (NVDA or Narrator) of the toolbar, the browser lists and the forms (3.4).

**Ideas for later versions** (nothing here is needed for 1.0.0): sign the installer (6.1) so Windows does not warn about an unknown publisher; cache JUCE in CI to shorten the build (5.4);
a real licensing scheme only if one is wanted (7); large text and user colour schemes (3.4); mouse-driven UI tests (5.2) and automation and threading stress tests (5.3); macOS and Linux (6.2).
When the Randomizer's ranges change, they should come as new banks next to the shipped ones, so presets people rely on keep their sound.
