# Plan: any tempo and time signature (ENHANCEMENTS 4.4, host sync)

Status: APPROVED DECISIONS. Phases 1 to 6 (0.30.0 to 0.35.0) are done; what is left is the pluginval pass, the hands-on DAW pass and 1.0.
Mock-ups (session folder, not in the repo): `files/mockups/` (E1-E3 strip, F1-F2 compact grid and attention states, D settings tabs).

Decisions confirmed: 256 step parameters now with 33..64 reserved; no old mask parameters in new-format presets;
versions 0.30.0 to 0.35.0 with 1.0 held back; no built-in factory banks (see section 3).

## 1. Agreed musical model
- Time source: host when there is one, otherwise the Standalone clock. No manual override inside a host.
- Standalone: real transport (PLAY/STOP, tempo typed or tapped, time signature), saved per user, in the footer.
  Stopped = the gate holds still. In a host the footer shows host tempo and signature read-only.
- One step size and one length per preset, shared by all four patterns.
- Step size: 1/4, 1/8, 1/16 (default), 1/32, 1/64; feel straight, triplet, dotted.
- Length: AUTO (as many steps as fit the bar) or FREE (user number). App maximum 32 steps, storage ID range reserved for 64.
- AUTO cap: 32 steps. If the bar needs more, the pattern plays the first 32 steps and the rest of the bar is silent; the strip says so.
- Bar not a whole number of steps: BAR FIT choice, "whole steps" (remainder silent) or "last step shortened". User picks; default whole steps.
- Compound meters are treated like any signature (bar = beats the host reports).
- Pattern changes happen at the end of the pattern (cycle wrap). In AUTO that is the bar line.
- Free mode anchor: project start modulo the pattern length (deterministic across loops and locates).
- Loop/locate: re-trigger the current step, restart the pattern chain at pattern 1 at the next cycle start.
- Host signature change mid-song: AUTO follows at the next bar. Host-driven changes are non-destructive
  (steps beyond the length are kept but not played, and return when the length does).
  User-initiated changes of step size or length re-sample the pattern (rhythm kept) and are undoable.
- Tempo changes inside a block cannot be followed (one tempo per block in JUCE/VST3). Re-anchor every block; document it.
- 2x SPEED is removed (replaced by step size). Channel LFO "bars" and bar-synced LFOs follow the bar length.
- Delay sync note values stay as they are (independent of the signature).

## 2. Data model
- Legacy parameters p000..p112 frozen. Their IDs never change.
- New parameters appended after p112:
  - Settings: step size, feel, length mode, length, bar fit.
  - Pattern data: 4 patterns x 32 steps x (on, tie) = 256 parameters now.
  - IDs for steps 33..64 are reserved (not registered yet) so a later release can append them.
- Legacy p001..p041 (16-bit masks) stay registered and valid so old sessions and legacy presets load. In new-format
  use, all steps live in the new step parameters and the old mask parameters are not written (they keep their defaults).
  Old sessions are converted on load into the new step parameters.
- A state property `formatVersion` marks new-format sessions. A session without it is legacy.

## 3. Presets
- New JSON `ultragate-preset` v2 with `format`, `formatVersion`, the new settings and pattern data.
- Legacy = a preset (or session, or host program) without the v2 marker, i.e. the 113-value format.
- Legacy playback: converted on load in memory to the new model: 16 steps at 1/16 (AUTO where it fits, otherwise FREE), 2x SPEED becomes 1/32.
  In 4/4 this must play bit-exactly as today (test).
- The UI flags a converted preset "LEGACY" and offers "Save as new format": writes a new preset, the legacy file stays untouched.
- Export always writes v2, labelled. Legacy presets stay exportable as legacy until updated.
- No factory banks are built into the plug-in. The 10 randomised placeholder presets of the Starter bank
  (`resources/banks/Starter.ugbank`, `tools/make_starter_bank.py`) are removed. The only built-in content is one simple
  preset, "Init", in the new format: 4/4 semantics, 16 steps, 1/16, AUTO, the original program-1 values. It is
  installed on first use like the Starter bank was, and is an ordinary user-writable preset.
- Banks and presets are made available outside the plug-in (any time, in any form the author likes) and the user copies
  them into the presets folder, `%APPDATA%\UltraGate\Presets`, or uses the existing Import for a `.ugbank` or preset file
  (Import never overwrites). The plug-in has no download feature and makes no network requests, and no "get more banks" link.
- New button "OPEN PRESETS FOLDER" (in the BANKS menu and in the preset panel) opens that folder in Explorer, creating it
  first if it does not exist. Written instructions go in README, TUTORIAL and the in-app Help: copy a bank folder (or loose
  `.ugpreset` files) into the folder, then reopen or refresh the browser; a `.ugbank` file is imported, not copied.
- Every sub-folder of the presets folder is a bank and all banks are listed together in the browser; only the host's 128 program slots follow one bank at a time (the bank of the last loaded preset).
- The 128 host programs keep mapping to the program bank's presets: with only Init installed, slot 1 is Init and the
  rest read "(empty)". Existing installs keep any Starter presets already on disk; they are legacy files and convert on load.
- Backlog 2.3 changes from "author real factory presets" to "publish downloadable banks"; the local reference set
  stays a source for building one later.
- Preset browser shows a format marker, scan cache gets a `formatVersion` field.

## 4. User interface
- Timing strip under the step grid. Collapsed: one slim line, a summary chip `7/8 . 128.0 BPM . 1/16 . AUTO 14 steps`,
  bar and step position, and a toggle. Expanded: overlay over the top of channel 1 (window height does not change).
  Expanded state is remembered per user (starts collapsed).
- Grid: one row up to 16 steps with the original cell sizes (steps 40 x 34, ties 40 x 26) and the original window height (620). Above 16 steps
  a second row of 16: then steps (40 x 24) and ties (40 x 18) are 30% shorter, the rows 52 px apart (an 8 px gap between one row's steps and the
    next row's ties, so the rows do not read as one block), and the grid, the page and the window
    are 26 px taller (646), with the same width. The window follows the pattern's length. No empty space is reserved for the second row.
  Group dividers follow the host denominator (beats only). Bar-line marker at the end of the bar.
- Pattern strips (the four mini strips beside the timing strip) with two rows (DONE in 0.33.0): before, a strip of a pattern with more than 16
    steps squeezed all 32 cells into one line of 1.8 px cells, which could not be read and looked as if only the first row were shown. Now a
    strip of a two-row pattern stacks two sub-rows of 16, mirroring the grid (steps 1-16 on top, 17-32 below, the tie line under each), in the
    same 296 x 16 px area, so nothing moves and the window does not grow; a one-row pattern keeps the current strip. Selecting, the live
    highlight and the tooltip do not change. The strips show the cells of every pattern, so all four use the same layout (the selected pattern's length decides).
    The cells past a pattern's own length are not dimmed in the strips (as now).
- Window: 802 wide, 620 high for one row of steps, 646 for two. The only height change is the second grid row (+26 px with the shorter cells), and it happens only when the pattern needs it. No window resizing by the strip.
- ATTENTION system (auto-expands the strip):
  - Triggers: host signature change that changes the length; AUTO cap hit (bar needs more than 32 steps);
    a remainder in the bar (BAR FIT matters); legacy preset converted; host sends no signature (4/4 assumed);
    loop or locate restart of the chain (brief, non-expanding).
  - Look: amber outline and ! badge on the collapsed strip with a one-line reason; expanded view shows a message bar
    with GOT IT, an amber glow on the affected control(s), and "(was N)" hints. Dismiss by GOT IT or collapsing (acknowledged).
  - Accessibility: the message is exposed to screen readers; high-contrast scheme uses thick outline plus the ! badge (not colour alone).
- Settings page: tabs AUDIO, INTERFACE, TRANSPORT, METERS, HELP, ABOUT, with "per session" and "per user" sections labelled.
  TRANSPORT holds the Standalone start tempo and signature, default bar fit, tap-tempo averaging.
- Standalone transport in the footer; read-only host display in a host.

## 5. Phases (each ends with tests, version bump, docs; builds only on "build")
1. 0.30.0 Timing core: extend `BlockTiming` (beatsPerBar, bar-start ppq, signature fallback), Standalone clock and transport,
   LFO bar length, host-simulation tests with FakePlayHead signatures. 4/4 behaviour bit-exact.
2. 0.31.0 Pattern engine (DONE): new parameters, variable length up to 32, step sizes and feels, AUTO/FREE, BAR FIT,
   anchor rules, jump handling, re-sampling, remove 2x SPEED. Tests for every signature and step size. The conversion of the original's
   presets and sessions into the pattern parameters (and preset version 2) was needed here and is done; phase 3 adds the rest. The UI
   is a TIMING menu for now.
3. 0.32.0 Presets and sessions (DONE): a flag for a preset converted from the original, AUTO becoming FREE (16 steps) when such a preset
   or session is loaded in a signature other than 4/4, "Save as new format", export, scan cache,
   replace the Starter bank with the single Init preset (and update the tests that relied on ten Starter presets).
4. 0.33.0 UI (DONE): compact two-row grid, timing strip (in the step card under the grid), attention system, flag and badge for legacy
   presets (the transport footer was done in 0.30.0). The window is 802 x 620 for one row of steps and 802 x 646 for two: +26 for the second grid row, as in section 4.
      The pattern strips also show two lines of 16 for a pattern of more than 16 steps.
5. 0.34.0 Settings tabs and help/tutorial/README rewrite, screenshots (DONE). AUDIO, INTERFACE, TRANSPORT (Standalone start tempo and
   signature, tap averaging 3 to 9; a default BAR FIT was left out: Init keeps "whole steps"), METERS (footer view and a button for the
   METERS panel), HELP and ABOUT (a summary and a button for the full text); the panel is 520 px wide, and opens on the tab it was left on.
6. 0.35.0 OPEN PRESETS FOLDER button, install instructions for banks (README, TUTORIAL, Help), a bank-building script for
   the new format (`tools/make_bank.py`, DONE; `make_starter_bank.py` stays for the old-format test fixture), the design notes' extension
   section 15 (DONE), pluginval re-run and hands-on DAW pass (to be done by hand). The button is "FOLDER" in the browser and
   "Open the presets folder" in the BANKS menu, which also has "Rescan the presets folder".
Version 1.0 stays reserved for after the hands-on DAW pass and the licence decision.

## 6. Risks
- Parameter count (about 270 new) in host parameter lists: needs sensible grouping and names, and hidden-from-automation flags for step cells if hosts struggle.
- Legacy bit-exactness in 4/4 and the 16-bit mask path must stay covered by tests.
- A strip overlay must not block clicks outside it, and must dismiss on Escape.
- Sessions saved after phase 2 and loaded in older builds lose the new data (acceptable; documented).
