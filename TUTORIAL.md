# UltraGate Tutorial

A short guide to the interface. Each section stands on its own.

Contents: [Basics](#1-the-basics) | [Draw a rhythm](#2-draw-a-rhythm) | [Shape the gate](#3-shape-the-gate) |
[Patterns](#4-patterns) | [Routing](#5-routing) | [Effect channels](#6-effect-channels) | [Tips](#7-tips-and-troubleshooting) |
[Keyboard](#8-keyboard-and-screen-readers) | [Presets and banks](#9-presets-and-banks) | [Preset files](#10-preset-files) | [Randomizer and Mutate](#11-randomizer-and-mutate) |
[Macros, morph and animator](#12-macros-morph-and-animator)

Section 1 also covers knobs and buttons, the settings, undo and redo, and the meters.

---

## 1. The basics

UltraGate chops the audio you send it into a rhythm. You draw the rhythm in the step grid, and the effect channels
process the gated sound.

- Insert it on a **stereo** track. Mono or surround layouts are not supported.
- The pattern follows your host's tempo, time signature and position. By default (AUTO length, 1/16 steps) the pattern is **one
  bar of sixteenth notes**: 16 steps in 4/4, 12 in 3/4, 14 in 7/8, 20 in 5/4. You can change the step size and the length (see
  [section 2](#2-draw-a-rhythm)). A host that sends no time signature is taken as 4/4 (the row above the footer says so).
- When the host's transport is stopped the pattern keeps running at the current tempo. The Standalone app has no host, so
  it has its own **transport** in the row above the footer: **PLAY / STOP**, the **tempo** (drag by whole BPM, arrow keys for tenths, mouse wheel;
  double-click to type 20 to 400), **TAP** (tap in time; it averages the last few taps, five by default, which SETTINGS > TRANSPORT changes) and the **time signature** (beats per
  bar, and the note value of a beat). They are remembered between runs, and the Standalone always starts stopped. While it is
  stopped the gate stands open (you hear the input and the effects) and the pattern waits at its start.
- Hover over any control for a tooltip. The colours mean something: **cyan** is Channel 1 and **amber** is Channel 2 (the gate knobs and the meters use them too),
  **green** is everything else that lights up (buttons, steps, panels), **purple** is a macro and **coral** says something needs a look.

### Knobs

Drag to change a value; hold **Shift** while dragging for fine adjustment. **Ctrl+click** resets a knob to its
default. **Right-click** opens a menu (reset to default, type a value), and **double-click** lets you type a value from
0 to 100. A knob shows no number: **point at the name under it** and the name turns into the value (the value that is set; on a knob a macro
drives, the dot on its ring is where the macro has taken it). The value also shows while you drag, pointing at the knob itself shows its name and
value in a tooltip, and the status line at the bottom of the window shows the exact value while you drag.

### Buttons

Click to press. A button that controls one setting (the ROUTE and MODE buttons, AUTO, MIDI SW, the
effect on/off headers, SYNC, the filter and mod types, x2, DOT and the time and LFO length buttons) also resets to its default:
**right-click** it and choose **Reset to default**, or focus it and press **Home**. A right-click never presses a button.

### Presets

The toolbar shows the loaded preset as "Bank / Preset". **<** and **>** step through the presets of its bank, and
clicking the name opens the browser. A **\*** after the name means you have changed something since it was loaded; **Init**
means no preset is loaded (the default settings). Saving, organising and sharing presets are in
[section 9](#9-presets-and-banks).

### Settings

The **SETTINGS** button opens a panel with six tabs: **AUDIO**, **INTERFACE**, **TRANSPORT**, **METERS**, **HELP** and
**ABOUT**. It opens on the tab you left it on. Every group of options is headed **PER SESSION** (saved with the project, or the
Standalone's state, so it belongs to that plug-in instance) or **PER USER** (saved on this computer and shared by every UltraGate
window you open). The **HELP** tab also has **SAVE DEBUG REPORT** (see [section 7](#7-tips-and-troubleshooting)).

![Settings panel](docs/images/settings-panel.png)

**AUDIO tab, PER USER:**
- **SMOOTH PROGRAM CHANGES** (on by default): loading a program or preset glides the effect settings to their new values
  instead of jumping, so the change does not click. Switching an effect on or off, or changing the filter mode or the chorus /
  flanger / phaser type, or the **ROUTE** (Normal, Passthru, Bypass), always fades over about 6 ms, so it does not click either. Apart from this, every knob and automated
  setting is always smoothed over about 15 ms, and the delay time over 40 ms, so moving them never makes zipper noise; a delay
  time change bends the pitch of the echoes like a tape delay.
- **GLIDE TIME** (5 to 500 ms, default 50): how long that glide takes. Double-click the slider to reset it; with the keyboard
  the arrow keys move it by 5 ms (Shift: 1 ms). Greyed out while smoothing is off.
- **RESTART PATTERN ON CHANGE** (off by default): loading a program or preset starts the pattern chain (1>2, 3>4, 1>4) over
  at the next bar instead of carrying on. No effect in Selected mode. The step position always stays locked to your host.
- **KEEP MY PATTERNS** (off by default): loading a preset (or a host program change) leaves your steps, ties, their step size and
  length, and which pattern is active as they are and takes everything else from the preset, so you can audition sounds against a rhythm you made.
  The preset is not shown as changed because of it, and SAVE would store your patterns in it. **INIT** always resets everything.

**AUDIO tab, PER SESSION:**
- **OVERSAMPLE DRIVE (2x)** (off by default): the **DRIVE** of both EQ stages runs at twice the sample rate, so the harsh high
  harmonics it creates are filtered out instead of folding back into the audible range as aliasing (the gritty, inharmonic
  whine on bright material). It adds no delay and a little CPU. At moderate drive it removes the aliasing almost entirely; at
  full drive it removes the loudest part of it. Unlike the other settings it belongs to **this plug-in instance** and is saved
  with your session, not with presets: presets, programs and sessions made without it sound exactly as before.
- **SOFT CLIP OUTPUT** (off by default): the plug-in's output normally stops dead at full scale (0 dB), which sounds harsh when
  the level is pushed (a high GAIN, the effects, the Drive). With this on, the signal is left alone up to about -3 dB and louder
  peaks are bent smoothly towards full scale instead, so they are rounded rather than flattened and nothing reaches 0 dB. It adds
  no delay and no pumping, and it still distorts peaks that reach the knee (it is a soft clipper, not a limiter that turns the
  level down). Like OVERSAMPLE DRIVE it is saved with the session, not with presets. With it on, the red clip markers and the clip
  counts in the meters only fire for extreme overloads, because the output stays below 0 dB.

**INTERFACE tab, PER USER:**
- **HIGH CONTRAST**, the high-contrast theme.
- **BEAT DIVIDERS** (on by default): a line after every beat of the time signature in the step grid (a brighter line ends the bar). Turn it off for a plainer grid.

**TRANSPORT tab, PER USER** (for the Standalone; a host supplies its own tempo and time signature, and the controls are greyed out in one):
- **TEMPO** (20 to 400 BPM) and **TIME SIGNATURE**: the Standalone's tempo and signature, the same ones the footer's transport shows.
  They are what it starts with the next time (it always starts stopped). The tempo can be set in several ways (the tab lists them too):
  **type** it in the box and press Enter (tenths are fine, for example 101.5; Escape puts the old value back); **drag** the slider (one whole
  BPM at a time); the **-** and **+** buttons or the **arrow keys** (0.1 BPM; Shift: 1; Page Up / Page Down: 10); the **mouse wheel** over the
  slider (1 BPM a notch, Shift: 0.1); **double-click** the slider to go back to 120. The footer's tempo box works the same way (double-click it to type).
- **TAPS AVERAGED** (3 to 9, default 5): how many taps the **TAP** button averages. More is steadier, fewer follows you faster.

![The TRANSPORT tab](docs/images/settings-transport.png)

**METERS tab:** the meters of the footer, larger, with all their settings (see below). **ABOUT tab:** the version, what UltraGate is and where
your presets and settings are kept. **HELP tab:** a short summary of the keyboard shortcuts, **OPEN HELP GUIDE**, **OPEN TUTORIAL** and
**SAVE DEBUG REPORT** (see [In-app help](#in-app-help) and [section 7](#7-tips-and-troubleshooting)).

### In-app help

The plug-in has its own help, a window of pages with a contents list on the left, **BACK** and **NEXT** under the page and a **GUIDE** and a
**TUTORIAL** tab at the top:

- The **guide** (about 25 pages) says what everything is for, in the order you meet it: the window, knobs and buttons, the step grid, the gate knobs,
  timing, patterns, effects, presets, undo, the Randomizer, macros, the morph pad, the animator, the transport, the meters, the settings, the keyboard
  and what to do when something is wrong.
- The **tutorial** is ten short lessons to follow with the plug-in open: hear the gate, draw a rhythm, shape it, chain two patterns, add echo and a
  filter, save the sound, then macros, the morph pad and the dice.
- Open either from **SETTINGS > HELP**. **F1** opens the guide at the page for whatever is under the mouse, and right-clicking a knob (**Help on this**) or
  a macro name (**Help on macros**) does the same.
- **Keys:** **Left** and **Right** turn the page, **Up**, **Down**, **Page Up** and **Page Down** scroll a long page, **Home** and **End** go to the first and
  last page, **Esc** closes. A click outside the window also closes it.
- **POP OUT** moves the help out of the plug-in into a window of its own: drag it beside the plug-in (it opens there the first time) or onto another screen, and
  resize it. The plug-in stays fully usable, and **F1** over a control turns the help window to that control's page without taking the keyboard from where you
  are working. **DOCK BACK** puts it over the plug-in again, and closing the window closes the help. The help opens the way you last used it, and the window
  remembers where it was.
- The pages have pictures: crops of the real plug-in with the control the page talks about outlined in white.

This file stays the long reference; the in-app pages are the short, friendly route through the same things.

### Undo and redo

The **UNDO** and **REDO** buttons in the toolbar step back and forward through your edits. The small
**arrow** on each button opens a list of the recorded steps, newest first, with names such as "Gate Gain: 1.6 dB → 4.1 dB",
"Steps 3-7 on" or "Auto pattern switching: On → Off"; pick one to undo (or redo) everything up to and including it, or choose
**Clear history** at the bottom to forget them all. The box at the top of the list **previews** the entry you point at (or
reach with the arrow keys): what picking it would change in total, such as "Gate Gain: 4.1 dB -> 1.6 dB", "Pattern 2:
Steps 3-7 off" or the preset that would be loaded. The keyboard
shortcuts are **Ctrl+Z** to undo and **Ctrl+Y** (or **Ctrl+Shift+Z**) to redo; click the plugin window first so it has
focus, and note that some hosts keep these shortcuts for themselves. A knob drag, a button click, one stroke across the step
grid and loading a program are each one step. Quick edits of **one setting** (holding an arrow key on a knob, a run of
mouse-wheel notches, a few drags within about 0.7 seconds of each other) are **one step**, named after the whole change.
Pattern changes made by AUTO or MIDI switching are not recorded, but undoing a
step edit after such a switch changes the pattern you edited (its stored copy), not the one that is playing now.

### Level and loudness meters

The meter at the bottom right has two rows, **LEVEL** above **LUFS**, each showing the input (**IN**) and
output (**OUT**). In the LEVEL row each bar is the **RMS** level of a channel, left above right, with its **peak** behind it, a thin white
tick that holds the highest recent peak, and a **red marker** once that channel reached 0 dB (the output is hard-clipped there). The number
is the highest peak since the last reset. Bars turn amber above -12 dB and red above -3 dB. In the LUFS row the top bar is the momentary
loudness, the bottom bar the short-term loudness, and the number is the integrated loudness in LUFS. A single click clears the clip
markers, the highest values and the integrated loudness. A double-click (or right-click > Open the meters) opens SETTINGS on its **METERS tab**.

![The METERS tab](docs/images/meters-panel.png)

The **METERS tab** shows one signal at a time (**SOURCE**: input or output):

- **Level.** For each channel, a peak bar and an RMS (VU) bar. The numbers are the highest peak with the number of clips in
  brackets (more than two clips is worth fixing: lower the level) and the highest RMS. Two white lines on the RMS bar
  are the recent lowest and highest RMS, and **RMS range** is the distance between them: a hint of how dynamic the signal is.
- **Loudness** (ITU-R BS.1770-4, as EBU R128): the **momentary** (400 ms), **short-term** (3 s) and **integrated** loudness
  (the whole time since the last reset, with quiet parts left out), with the **target** (the purple line, -23 LUFS by default)
  and its **tolerance** (the shadow) drawn behind the bars. The integrated number is cyan inside the tolerance and red
  outside it. **LRA** is the loudness range, the spread of the short-term loudness (amber below 4 LU, red from 12 LU). The
  **GATE** LED lights while loudness is being left out of the integrated value, **TRUE PEAK** while the true peak reached
  0 dB, and the **loudness curve** shows how often each loudness occurred. Before there is any signal, or after a reset, the
  numbers read `--`.
- **Settings** (saved, and applied to the footer meter as well; right-click a button to reset it): **PEAKS** digital or true
  (the highest value of the signal at 4 times the sample rate, which can exceed the samples); **Release** and **Hold** for
  the peak bars and ticks; **VU** standard or **K-20 / K-14 / K-12** (0 VU placed 20, 14 or 12 dB below full scale, amber
  at 0 VU and red at +4 VU); **Resolution** (RMS averaging time) and **Inertia** (how slowly the range lines move);
  **SCALE** (EBU +18, EBU +9, in LU around -23 LUFS, or Absolute in LUFS); **Target** and **Tolerance**; **MAX** (show the
  highest short-term and momentary values instead of their range), **RANGE** and **CURVE**. **RESET** clears everything that accumulates.

The RMS is a plain RMS, so a full-scale sine reads -3 dB.

---

## 2. Draw a rhythm

![Step and tie grid](docs/images/sequencer.png)

- The cells are the **steps**. A pattern of up to 16 steps is one row; a longer one (up to 32) has a second row, and then the steps and ties
  are a little shorter and the window grows by a few pixels to make room (it shrinks back when the pattern does). A thin line
  separates the two rows, and the pattern strips at the bottom right show the same two lines.

  ![A pattern of 28 steps: two rows](docs/images/two-rows.png)

  Click a step to turn
  it on (green) or off. Steps 1, 5, 9 and 13 (the beats of 4/4) are drawn slightly lighter when off. A light line marks the end of each
  beat of the time signature (every fourth step at 1/16 in 4/4, every second at 1/16 in 7/8; SETTINGS > INTERFACE > **BEAT DIVIDERS** hides it),
    and a brighter **pale-green** line the end of the bar.
- **Drag** across several cells to paint them all on, or all off, depending on the first cell you touched.
- **Right-click** (or **Alt+click**) a cell to erase it; drag to erase several.
- **Shift+click** a cell to fill every step of the pattern, or clear them if that cell was already on. **Shift+right-click** always clears them.
- The thin strip above each step holds its **tie**. A tie holds the gate level steady for the length of that step instead of letting it decay.
- The cell with the glowing border is the step playing right now.
- The four small strips at the bottom right of the sequencer card show every pattern's steps and ties. The **outlined** strip is
  the selected pattern, and the grid always shows it. The strip with **bright** cells is the pattern that is playing: it differs
  from the outlined one for up to a bar after you select a pattern, because the pattern changes at the start of the next bar (or
  not at all while no audio runs, e.g. a Standalone with its audio device off). You can edit the selected pattern in the
  meantime. **Click a strip** to select that pattern, the same as its PATTERN button.

**Try it:**

| Goal | How |
|------|-----|
| Every 16th note | Turn on all 16 steps |
| Four on the floor | Turn on steps 1, 5, 9 and 13 |
| A held note | Turn on step 1 and ties 1 to 3. The level holds through steps 1-3, then decays from step 4 |

The **timing strip** under the grid is one slim line: the time signature, tempo, step size and length (for example
*7/8 · 128.0 BPM · 1/16 · AUTO 14 steps*), and while the transport runs the bar and step. Its **v** button opens the timing panel
over the top of channel 1 (the window does not change size for it; **Escape** or the **^** button closes it, and the panel remembers
whether you left it open):

| Setting | What it does |
|---------|--------------|
| **AUTO** | The pattern has as many steps as fit the bar at the chosen step size, and starts again at every bar line. 1/16 in 4/4: 16 steps; in 3/4: 12; in 7/8: 14 |
| **FREE** and **Length** | You choose the number of steps (1 to 32) with **-** and **+** or by clicking the number. The pattern repeats every that many steps, counted from the start of the project, so a loop or a jump in the host lands on the same step |
| **Step size** | 1/4, 1/8, 1/16, 1/32 or 1/64 |
| **Step feel** | Straight, triplet (two thirds as long) or dotted (one and a half times as long) |
| **Bar fit** | AUTO only, when the bar is not a whole number of steps. Either the rest of the bar is silent (*whole steps*), or the last step is cut at the bar line. A bar that would need more than 32 steps plays the first 32 and is silent for the rest |
| **Time source** | Read-only: the host's time signature and tempo (or the Standalone transport's) |

Changing the step size or the length moves your steps so that the **rhythm stays**: from 1/16 to 1/32 every step stays where it was
in time (and in FREE the length doubles to keep the pattern's duration); a new FREE length spreads the steps over it. **Undo** takes
a change back. Switching from AUTO to FREE keeps the length the pattern had. Cells past the pattern's length are dimmed, and their
steps stay stored: they come back when the length does.
The pattern settings belong to the preset, and all four patterns share them.

**When the strip wants your attention.** It gets a coral outline and a **!** badge with a one-line reason, and the panel opens by
itself with a message, the controls it is about lit coral, and a *(was 16)* hint on the length. **GOT IT** (or closing the panel)
dismisses it. It happens when:

- the host changes the time signature and the length of an AUTO pattern changes with it (the bar of 4/4 became 7/4: 16 steps became 28);
- the bar needs more than 32 steps at the chosen step size (the first 32 play, the rest of the bar is silent);
- the bar is not a whole number of steps (check **Bar fit**);
- you loaded a preset of the original format (it was converted, and also carries a coral **LEGACY** tag on the toolbar's preset button);
- the host sends no time signature (4/4 is assumed).

A loop or a jump of the host position is only a brief note on the strip (the current step plays again, and a pattern chain starts over).
In the high-contrast theme the outline is thicker and the badge is always there, so it does not rely on colour.

---

## 3. Shape the gate

The four knobs at the left of the sequencer card shape every step:

| Knob | Effect |
|------|--------|
| **ATTACK** | How long the level takes to rise when a step starts, up to one step long. At 0 the rise is only a few milliseconds |
| **DECAY** | How long it takes to fall after a step starts, up to two steps long. Short values give a staccato gate; long values let steps run into each other |
| **SHUFFLE** | Delays every second step by up to half a step for a swung feel |
| **GAIN** | Output level of the gate |

For a tight, choppy sound, use Attack at 0 and a short Decay. For a smoother pulse, raise both. You can change Attack,
Decay and Shuffle while the gate is playing, or automate them, without clicks: a step that is already sounding keeps its
level and simply rises or falls at the new speed. Shuffle takes effect at the next step boundary.

---

## 4. Patterns

There are four patterns. The grid shows the selected pattern, and every pattern keeps its own steps and ties.

![Pattern controls](docs/images/sequencer.png)

| Control | What it does |
|---------|--------------|
| **PATTERN 1-4** | Selects that pattern and sets Mode back to *Selected* |
| **MODE** | Click to cycle *Selected*, *1>2*, *3>4*, *1>4* |
| **AUTO** | Lit: chain modes switch patterns automatically. Unlit: the pattern stays on the one you selected |
| **MIDI SW** | Lit: MIDI notes **C, C#, D, D#** (any octave) select patterns 1-4 |

Pattern changes happen at the start of the next pattern cycle (each bar in AUTO). A loop or a jump in the host plays the current step
again and starts a chain (1>2, 3>4, 1>4) over at its first pattern at the next cycle.

**Modes**

- **Selected** plays the pattern you picked.
- **1>2** alternates patterns 1 and 2; **3>4** alternates 3 and 4; **1>4** cycles through all four.

MIDI switching works with Mode set to *Selected*, or with AUTO turned off. In a chain mode with AUTO lit, the chain decides the pattern.

---

## 5. Routing

Click **ROUTE** to cycle through three modes:

| Mode | Result |
|------|--------|
| **Normal** | The gated signal goes through the effect channels |
| **Passthru** | The delay outputs only its echoes (no dry signal inside it) and the ungated input is added to the final mix |
| **Bypass** | The step pattern is ignored, so the signal is not gated. The effects still run |

---

## 6. Effect channels

![Channel 1 effects](docs/images/channel-row.png)

The top row is **Channel 1** (cyan) and the bottom row is **Channel 2** (amber). Both receive the same gated signal
and their outputs are added together.

Inside a channel the signal passes through the effects in this order:
**Delay, Filter, Mod, EQ/Drive**. Click an effect's header to switch it on or off.

### Delay
- **TIME, FDBK, LEVEL**: delay time, feedback and echo level.
- **SYNC / FREE**: SYNC locks the delay to tempo, and the button next to it cycles the time through 1/4, 1/2, 3/4 and 1
  beat. FREE sets the time in seconds with the TIME knob.
- **x2** and **DOT** lengthen the synced time: x2 doubles it, DOT multiplies by 1.5, and both together give x3.

### Filter
- **CUTOFF, RESO**: cutoff frequency and resonance.
- **LFO**: how much the channel LFO moves the cutoff.
- Choose **LOW-PASS**, **HIGH-PASS** or **BAND-PASS**.

### Mod
- Choose **CHORUS**, **FLANGER** or **PHASER**, then set **RATE**, **DEPTH** and **WIDTH**.

### EQ and drive
- **BASS, MID, TREBLE** adjust a three-band EQ. **DRIVE** adds saturation. If bright material sounds gritty or inharmonic at
  high drive, try SETTINGS > AUDIO > **OVERSAMPLE DRIVE (2x)**.

### Channel column
- **GAIN** and **PAN** set the channel level and position. PAN reads `L 100` for fully left, `R 100` for fully right.
- **LFO>PAN** sets how much the channel LFO moves the pan, and **LFO RATE** sets its speed.
- **SYNC / FREE** under the column: SYNC locks the LFO to the bar and the button next to it cycles 1, 2, 4 and 8 bars.
  FREE uses the LFO RATE knob.

---

## 7. Tips and troubleshooting

- **Nothing is gating.** Check that the host transport is playing (in the Standalone, press **PLAY** in the transport row), and that at least one step is on. Also check that **ROUTE** is not set to Bypass.
- **Sound is silent.** Make sure at least one effect channel is not fully turned down (check each channel's GAIN).
- **The editor looks too big or small.** Drag the bottom-right corner to resize it (75% to 200%). UltraGate remembers the size with your project.
- **Hard to read the interface.** Open **SETTINGS** in the toolbar, choose the **INTERFACE** tab and click **HIGH CONTRAST** (shown below). It is a per-user setting, so it also applies to
  other UltraGate windows opened afterwards.

  ![High-contrast theme](docs/images/high-contrast.png)
- **Presets.** Use the preset selector in the toolbar or your host's program menu (see [section 9](#9-presets-and-banks)).
  Loading a preset replaces all settings, including the step patterns.
- **Reporting a problem.** Open **SETTINGS**, choose the **HELP** tab and click **SAVE DEBUG REPORT**. Choose a name and UltraGate saves two files with it:
  a `.html` page (open it in a browser) and a `.json` file with the same data. They describe the plug-in as it is at that moment: its version, the host and
  system, the timing, the loaded preset and every setting that differs from it (what the `*` after the name means), all settings with their readable values,
  the four patterns, the macros with where each one moves its controls, the morph and the animator, the options, the banks in the library and the undo
  history. They hold no license key, user name, computer name or file path (the preset's place is given inside the presets folder), so they can be attached
  to a bug report.

---

## 8. Keyboard and screen readers

Everything can be used without a mouse. Click the plugin window (or tab into it) first.

| Keys | What happens |
|------|--------------|
| **Tab** / **Shift+Tab** | Move between buttons, knobs and the step grid. A white ring marks the focused control |
| **Space** or **Enter** | Press the focused button |
| **Arrow keys** on a knob | Change the value by 1% (hold **Shift** for 0.1%) |
| **Page Up** / **Page Down** on a knob | Change the value by 10% |
| **Home** on a knob or a button | Reset to the default (a button only if it controls a setting). **Enter** opens a knob's value editor |
| **Arrow keys** in the step grid | Move the cursor: Left and Right along a row, Up to the tie strip above a step (and on to the step in the row above), Down to the step (and on to the tie strip of the row below) |
| **Space** or **Enter** in the grid | Toggle the cell under the cursor (with **Shift**: fill or clear every step or tie of the pattern) |
| **Delete** or **Backspace** in the grid | Erase the cell (with **Shift**: every step or tie of the pattern) |
| **Ctrl+Z**, **Ctrl+Y** | Undo and redo |
| **Ctrl+S** | Save the loaded preset (or open SAVE AS when none is loaded) |
| **Down arrow** on UNDO or REDO | Open the list of recorded steps |
| **Up** / **Down arrow** on the preset name | Previous / next preset in the bank |
| **Alt+Up** / **Alt+Down** in the preset or bank list | Move the highlighted preset or the selected bank up or down |
| **Escape** | Close the presets or settings panel, or the timing panel |

Buttons, knobs and every step and tie cell have names for screen readers; toggles report whether they are on. Some hosts
keep certain keys, such as Space or Ctrl+Z, for their own transport and editing, so a key may not reach the plugin.

---

## 9. Presets and banks

A **preset** is a saved set of every setting. Presets are kept in **banks**, which are folders in
`%APPDATA%\UltraGate\Presets`. The first time UltraGate is used it installs a **Starter** bank with one preset, **Init**; if you
delete it, it does not come back.

**Presets from earlier versions** (0.30.0 and before) carry a coral **LEGACY** tag in the browser. They load and play as they
always did (16 steps at 1/16, or 1/32 with the old 2x SPEED), and in a host or Standalone time signature other than 4/4 they play
as 16 steps in FREE length. **SAVE** never overwrites one: it opens SAVE AS with the name "<name> (new format)". In the BANKS
menu, **Save "X" as new format** makes a copy of the selected preset and **Save "Bank" as new format** makes a new bank
of copies; the originals stay as they are.

![Preset browser](docs/images/presets-panel.png)

### Loading

- **<** and **>** in the toolbar step through the presets of the current bank, wrapping around. The mouse wheel, or **Up** and
  **Down**, over the name also steps.
- Click the **name** to open the browser: the banks (with **All presets** and **Favourites**) on the left, the presets of the
  selected bank on the right. Click a preset to load it. The browser stays open so you can audition presets one after another;
  **Escape** or a click outside closes it.
- Type in the search box to filter by name, category or tag. The two boxes next to it filter by category and by tag, and
  offer what your presets actually use.
- Loading replaces every setting, including the step patterns (unless **KEEP MY PATTERNS** is on), and can be undone.
  **INIT** loads the default settings and unloads the preset; it can be undone too.

### Saving

- **SAVE** (toolbar, or **Ctrl+S**) stores the current settings in the loaded preset. It lights up while the settings differ
  from the stored ones. With nothing loaded it opens SAVE AS.
- **SAVE AS** opens a form with the **name**, **bank** (pick one, or type a new name to create it), **category**, **author**,
  **tags** (separated by commas) and **notes**. Saving over a different existing preset asks first.

  ![Save as](docs/images/save-as-panel.png)

  Category, tags and notes start from the loaded preset. The author starts as the name you used last (empty if none), so a
  copy of someone else's preset does not carry their name.
- **Quick save:** type a name in the box under the lists and press **SAVE** (or Enter). The preset goes into the selected
  bank (the loaded preset's bank while **All presets** is selected, otherwise **Uncategorized**) and keeps the information of
  a preset of that name.
- **INFO** edits the category, author, tags and notes of the selected preset without touching its settings.
- **RENAME** (type the new name first) and **DELETE** (asks first; the settings stay as they are) act on the selected preset.

### Organising

- **Favourites:** click the **star** at the right of a preset (or select it and press **F**). **Favourites** in the bank list
  shows the starred presets of every bank. Stars follow a preset through renames and moves, and deleting it in the plugin
  removes its star. Stars of presets that disappeared another way (deleted in Explorer, or a bank moved away) are kept in case
  they return; **Remove favourites of missing presets...** in the BANKS menu clears them.
- **Order:** presets play in the order of their bank, and that is also your host's program order. Use **MOVE**, then **Move up**
  or **Move down**; press **Alt+Up** / **Alt+Down** in the list; or **drag** a row (a green line shows where it will land). The
  row numbers show the places. This works while the list shows a whole bank, not while a search, filter or Favourites narrows it.
- **Move to another bank:** **MOVE**, or drag the preset onto the bank in the left list.
- **Banks:** the **BANKS** button (or a **right-click** on a bank) offers:
  - **New bank...**, **Rename...** and **Delete...**. Delete asks first and sends the bank to the Recycle Bin.
    **Uncategorized** (presets outside any folder) cannot be renamed, deleted or moved, and is always last.
  - **Move bank up** / **Move bank down**, or **Alt+Up** / **Alt+Down** in the bank list, or drag a bank row.
  - **Notes for "bank"...**: an author and notes for the bank, shown as a tooltip on the bank and exported with it.
- Renaming, moving and deleting are not UNDO steps, but undoing or redoing a preset load still finds its preset afterwards.
- Opening the browser also tidies ids: a preset without one (made by hand, or an old XML preset) gets one, and a copy of a
  preset gets a new one. The files concerned are rewritten as JSON.

### Getting more banks

UltraGate ships with one preset, **Init**, and has no download feature: it never connects to the internet. Banks are made and shared
outside the plug-in (see [section 10](#10-preset-files) for making your own) and you put them where the plug-in looks:

1. Open the browser and press **FOLDER** (or **BANKS > Open the presets folder**). Explorer opens `%APPDATA%\UltraGate\Presets`,
   which is created first if it is missing.
2. Copy the bank into it. A bank is **a folder** of `.ugpreset` files (copy the whole folder); a few loose `.ugpreset` files also work,
   and appear in the bank **Uncategorized**.
3. Back in the plug-in choose **BANKS > Rescan the presets folder**. The message line tells you how many presets and banks it found.

A bank that comes as a single **`.ugbank`** file is not copied: use **BANKS > Import presets or a bank...** and pick the file. That
never overwrites anything (a bank whose name is taken arrives as "Name (2)").

Every sub-folder of the presets folder is a bank, and the browser lists all of them together, so you can have as many as you like
and load from any of them. Only your host's 128 programs follow one bank at a time: the bank of the preset you loaded last.

### Sharing and backup

The BANKS menu also holds:
- **Import presets or a bank...** takes one or more `.ugbank` (a whole bank) or `.ugpreset` (single presets) files. A bank
  arrives as a new bank ("Name (2)" if that name is taken); single presets go into the selected bank. Nothing is overwritten,
  and every imported preset gets a new id.
- **Export "bank" as a bank file...** and **Export "preset" as a preset file...** write a file you can send or keep as a backup.
- **Restore missing built-in presets** brings back built-in presets you deleted and leaves ones you changed alone.
  **Reset built-in presets to the originals...** (asks first) resets the ones you changed as well.

### Your host's programs

Your host sees 128 programs. Program *n* is the *n*-th preset of the bank you last loaded from, in the bank's order; unused
slots are named "(empty)". A program change from your host or a MIDI controller loads that preset, and loading a preset from
another bank switches the program list to that bank. A bank can hold more than 128 presets, but only the first 128 are host
programs; the rest load from the browser and with **<** / **>**, and show their number in coral with a tooltip. Saving a new
preset past 128 tells you.

---

## 10. Preset files

Presets are plain JSON files, so they can be shared, backed up, versioned or generated with a script.

```
%APPDATA%\UltraGate\Presets\
    banks.json             <- optional: the order of the banks in the list
    Drums\                 <- a bank is a folder
        bank.json          <- optional: bank notes and the order of its presets
        Tight Chop.ugpreset
    Loose Preset.ugpreset  <- outside any folder: the bank "Uncategorized"
```

The **folder is the bank** and the **file name is the preset name**, so renaming a file or moving it to another folder
renames or moves the preset. A preset file looks like this (a real one lists every parameter, about 330 of them):

```json
{
  "format": "ultragate-preset",
  "version": 2,
  "id": "550e8400-e29b-41d4-a716-446655440000",
  "name": "Tight Chop",
  "metadata": {
    "author": "",
    "category": "Gates",
    "tags": ["Gate", "Tight"],
    "description": "",
    "createdAt": "2026-11-23T18:00:00Z",
    "modifiedAt": "2026-11-23T18:00:00Z"
  },
  "params": { "p118": 1.0, "p119": 0.0, "p045": 0.7, "p113": 0.5 }
}
```

- `format` must be `"ultragate-preset"` and `version` a whole number UltraGate knows (currently 2). A file from a newer
  version is skipped rather than guessed at.
- **Version 1** is the format of 0.30 and before: 113 parameters (`p000` to `p112`) with the 16 steps and ties of the selected
  pattern in `p001` to `p032`, the other patterns as 16-bit masks in `p033` to `p040`, and 2x speed in `p054`. A version 1 file is
  still read, and its patterns are converted when it is read (the original 2x speed becomes 1/32 steps with a FREE length of 16),
  so nothing needs to be done to it. Saving writes version 2.
- **Version 2** keeps every pattern's steps and ties as parameters of their own: `p118` to `p149` are the steps 1 to 32 of
  pattern 1 and `p150` to `p181` its ties, then the same for patterns 2 (`p182` to `p245`), 3 (`p246` to `p309`) and 4 (`p310` to
  `p373`). `p113` is the step size (0, 0.25, 0.5, 0.75, 1 for 1/4 to 1/64), `p114` the feel (0 straight, 0.5 triplet, 1 dotted),
  `p115` the length mode (0 AUTO, 1 FREE), `p116` the FREE length (1 to 32 steps as 0 to 1) and `p117` the bar fit. `p001` to
  `p040` and `p054` are not written any more.
- **Macros, morph and animator** (0.41.0 to 0.44.0) add `p374` to `p381` (the values of the eight macros, 0 to 1), `p382` and `p383` (the morph puck's X and Y) and `p384` (the
  animator on or off); one that is 0 is not written. They also add an optional `"macros"` block:
  - `"names"`: up to eight names, empty for the default.
  - `"assignments"`: a list of `{ "param": "p043", "macro": 1, "amount": 0.45 }` (the control, the macro 1 to 8, and how far the macro at 1 moves it as a share of its travel, -1 to 1).
  - `"morph"`: `"enabled"`, `"mask"` (which macros the puck drives, left out when all eight do) and `"snapshots"` (four lists of eight macro values, one for each corner).
  - `"animator"`: `"path"` (1 to 12), `"reverse"`, `"sync"`, `"bars"`, `"hz"` and `"mode"` (`follow`, `retrigger` or `freeze`), and, only when they are not as the path is drawn, the shape: `"size"`, `"stretch"`,
    `"rotate"`, `"moveX"`, `"moveY"`, `"start"`, `"flip"` and `"locked"`.

  The block is left out when there is nothing to keep, so a preset without any of this is the same file as before, and an older UltraGate reads one that has it and ignores it. A damaged block is
  ignored (what is valid is kept).
- `params` maps parameter ids to values between 0 and 1. A parameter that is missing keeps its default;
  unknown ids and values that are not numbers are ignored; values are limited to 0..1; switches snap to 0 or 1. Saving
  writes every parameter that is in use.
- `id` identifies the preset. It is made when the preset is first saved and kept when you save over it, so a session and your
  favourites can find the preset after it was renamed or moved. A copy of a file gets a new id the next time the browser
  opens. The browser shows the file name; `name`, `metadata` and `bank.json` are for people and tools.
- Files that are not valid presets, or are larger than 2 MB, are skipped. A file name can be any length and is shown as it is
  (names typed in the plugin are limited to 48 characters).
- Presets written by 0.10 to 0.12 are XML (`<UltraGatePreset version="1"><Param id="p045" value="0.8"/>...`). They are still
  read, and become JSON when the browser next opens or when you save them.

`bank.json` has the format `"ultragate-bank-info"`, a `bankMetadata` object (author, description, createdAt) and an `order`
list of preset names; presets not in the list follow by name (numbers sort naturally: Take 2 before Take 10). This order is
also your host's program order. `banks.json` has the format `"ultragate-bank-list"` and an `order` list of bank folder names;
other banks follow by name, and "Uncategorized" is always last. A whole bank can be one `.ugbank` file (format
`"ultragate-bank"`: `bankMetadata` plus a `presets` list); the built-in banks are stored that way.

### Making a bank with a script

Writing about 330 parameters by hand is no fun, so the repository has a small script, `tools/make_bank.py` (Python 3, nothing to
install), that writes a bank from a short description. `tools/example_bank.json` is a worked example with seven presets (4/4 and 3/4,
triplets, 5/4, a two-row pattern, a pattern chain and an echo).

```
python tools/make_bank.py tools/example_bank.json --out banks            # banks/Example.ugbank: import it in the plug-in
python tools/make_bank.py tools/example_bank.json --out banks --folder   # banks/Example/: a folder of .ugpreset files to copy
```

A preset in the description names only what it changes (anything left out keeps the default; the four patterns are always written,
empty unless you give them):

```json
{
  "name": "Waltz Chop", "category": "Gates", "tags": ["Waltz", "3/4"],
  "gate":   { "attack": 0.0, "decay": 0.2, "pattern_mode": "selected" },
  "timing": { "step": "1/16", "feel": "straight", "length": 12, "bar_fit": "whole" },
  "patterns": { "1": { "steps": "x..x .x.x ..xx", "ties": "...x ...x ...." } },
  "channels": [ { "delay": { "on": true, "sync": true, "time": "1/2", "feedback": 0.4 }, "filter": { "type": "bp", "cutoff": 0.4 } } ]
}
```

In a pattern **x** is a step (or tie) and **.** is off; spaces and `|` are ignored. `"length"` is `"auto"` or 1 to 32 steps. The knobs take
values from 0 to 1, the choices take names (`"1/16"`, `"triplet"`, `"lp"`, `"phaser"`, ...), and a mistaken name or value stops the
script with a message. The top of the script lists every key, and `"params": { "p045": 0.8 }` sets any parameter by id. The smoke
test reads the example's output (`Tests/fixtures/Example.ugbank`) to check that the plug-in understands what the script writes.

Banks of the original format (0.30.0 and before) still load, and `tools/make_starter_bank.py` writes the ten old-format presets that
the tests use for that.

---

## 11. Randomizer and Mutate

Two tools find new sounds quickly, and you keep the ones you like with **SAVE AS**. **RANDOMIZE** makes new values for the parts of a
sound you choose. It keeps the *types* (the filter type, the mod type, the delay sync) and changes their *values*, inside musical
ranges, so a result is usable. **MUTATE** changes a sound by borrowing from the presets you already have, so the result stays close to
sounds you made or chose. Both are meant for building your own presets, and both share one panel.

![The RANDOMIZER panel](docs/images/randomizer-panel.png)

**RND** in the toolbar runs the tool you chose with the options you chose (the button reads **MUT** in Mutate mode); its **arrow**
(like the arrows on UNDO and REDO) opens the **RANDOMIZE / MUTATE** panel. Each result is **one undo step** ("Randomize" or
"Mutate"), so **UNDO** takes it back; the effects glide to their new values when SMOOTH PROGRAM CHANGES is on, so it does not click.
The loaded preset stays loaded and shows a **\***, because you changed it. The options are saved per user.

**The panel.** At the top, the **RANDOMIZE | MUTATE** switch, an **AMOUNT** slider (in Mutate mode it is called **DIVERGENCE**), the
**ALL** button, the **SEED** box and the result line. Below are two tabs, **MODULES** and **OPTIONS**. MODULES is a tree with three
columns: the **gate** (envelope, routing, timing, levels), the **pattern** (mode and the four pattern slots) and the two
**channels** (delay, filter, mod, EQ and channel for each).

**What changes.** Each row of the tree is a *module*. It has two buttons:
- the **trigger** (the circle) runs the tool on that module alone, **even when it is locked**;
- the **lock** (the padlock) protects it: a locked module is skipped by **ALL**, by the toolbar button and by GENERATE BANK.
  A group's lock locks everything in it (it shows a mixed state when only some are locked).

**ALL** runs the tool on every unlocked module. A group's trigger runs the group's unlocked modules (all of them when the whole group
is locked). The text beside each module says what it holds now (for instance *sync 1/2* for a synced delay).

| Module | What it changes |
|---|---|
| GATE | attack, decay and shuffle |
| PATTERN | the steps and ties of the pattern slots, only inside their length |
| MODE | the pattern mode (Selected, 1>2, 3>4, 1>4); MIDI switching is never changed |
| ROUTING, TIMING, LEVELS | Normal or Passthru; the step size and feel; the gate gain and the two channel gains (**locked** at first) |
| DELAY, FILTER, MOD, EQ, CHANNEL | the settings of each module, for each channel separately |

**Pattern slots.** With **FOLLOW SELECTED** on (the default) only the pattern the grid shows is changed, and the other slot locks are
dimmed. Turn it off to choose any of the four slots with their locks.

![The panel in MUTATE mode](docs/images/mutate-panel.png)

**Mutate.** Pick where the borrowed sounds come from with **SOURCE** (the whole library or the loaded preset's bank, and any
**STYLE** categories) and how with **METHOD**:
- **SWAP**: each module takes the settings of a different preset;
- **CROSSOVER**: the modules mix the current sound with one partner preset, chosen at random.

**DIVERGENCE** is the chance that a module is replaced; at least one module always changes when a source differs. The pattern
**mutates** instead of being replaced: it flips, rotates, thins or fills steps, or takes another preset's pattern (never silent, and
only inside its length). The loaded preset is never its own source. In Mutate mode the options that only make fresh values (CHANGE
TYPES, REACH, EUCLIDEAN, DENSITY, ACCENT, TIES) are dimmed.

**Quick start.** To keep a rhythm you like and look for new sounds for it, lock PATTERN and MODE and press **ALL**.

![The OPTIONS tab in RANDOMIZE mode](docs/images/randomizer-options.png)
![The OPTIONS tab in MUTATE mode](docs/images/mutate-options.png)

**Options (the OPTIONS tab).**
- **CHANGE TYPES** also changes the filter and mod type, the delay sync mode and multiplier, the LFO sync mode and the effect on / off
  switches (a channel that had an effect on keeps at least one). Off, the types stay.
- **REACH**: TYPICAL stays near the ranges of the reference programs; WIDE explores further. The limits (delay feedback, filter
  resonance, drive) hold in both.
- **AMOUNT**: 100 % makes fresh values; less moves the values only part of the way (0 % changes nothing). Double-click to reset it.
- **STYLE**: choose any number of the preset categories (Gates, Delay, Filter, Modulation, Chains, Drums, Bass, Synths, Guitars,
  Keys, Vocals, FX, Random, Other) as a reference: the result takes the ranges of that kind of sound (for instance Bass: fewer
  steps, no ties). With none chosen the usual ranges are used. With several, **COMBINE** decides: **MIX** takes each setting from
  one of them, **PICK ONE** follows one whole style, **WIDEN** spans all of them.
- **LEARN FROM MY LIBRARY** (Randomize mode; it needs a STYLE): a style uses ranges learned from *your* presets of that category instead of the built-in ones.
  The ranges are the 10th to 90th percentile of what your presets of the category hold (an effect's settings count only where that effect is on), and the chances
  (shuffle, synced delay or LFO, each effect on, the pattern chain) are how often your presets do it, so the results sound like your own Bass, Drums, and so on.
  A category needs **at least 8 presets**; with fewer it keeps the built-in ranges. The note beside the button lists what was learned ("Learned from: Drums 21,
  Bass 10") and which categories have too few. It reads the whole library, so a preset you make or import counts the next time you press the button or open the
  tab. GENERATE BANK learns once at the start, so every preset of a batch follows the same ranges. The safety limits (feedback, resonance, drive) still hold.
- **DENSITY**, **ACCENT**, **TIES** and **EUCLIDEAN** shape the pattern. DENSITY is the chance that a step is on (AUTO: from the style);
  ACCENT makes the steps on a beat of the current time signature likelier; TIES is the chance that a step is tied; EUCLIDEAN spreads the
  steps evenly instead of by chance. A pattern is never left empty, and ties only sit on steps. It works in any time signature and
  length: only the steps inside the pattern's length are changed.

**Seeds.** Every result has a **seed**, shown after SEED (and in the status line: *Randomized, seed 482913*). Type a seed in the box
(or press **USE LAST**) and RANDOMIZE to make the same result again from the same sound and options; empty means a new seed every time.

**Generate a bank.** **GENERATE BANK...** at the bottom of the RANDOMIZE / MUTATE panel opens a form that makes many variations of the current sound in
one go, using the panel's options (the modules and locks, AMOUNT, REACH, STYLE and the pattern options in Randomize mode; DIVERGENCE, SOURCE and METHOD in Mutate mode). Type a **NAME PREFIX** (the presets are called `Prefix-01`,
`Prefix-02`, ..., with three digits from 100), choose **HOW MANY** (1 to 128), and choose **NEW BANK** (named after the prefix unless you type another
name) or **ADD TO A BANK** (the numbers continue after the highest `Prefix-NN` that is already there; no preset is ever overwritten). **START SEED**
is the first preset's seed (empty: a new one); the next presets use the next seeds, and each preset's description says its seed. In Randomize mode each preset's
category follows the STYLE (with PICK ONE, each preset takes one of the chosen styles; with none chosen it keeps the starting sound's category). In Mutate mode every
preset is a different mutation of the current sound, made from the other presets of the SOURCE (the sources are gathered once, so the new presets are never sources
of each other; with CROSSOVER each preset has its own partner, named in its description), the styles only choose the sources, and the category stays the starting
sound's. Tags start with "Generated" (and "Mutated"). The loaded sound is not changed; when the presets are written the browser opens on the bank. Listen to them, keep the good
ones and delete the rest.

---

## 12. Macros, morph and animator

Three layers that build on each other: **macros** are dials that move many controls at once, the **MORPH pad** blends four stored sets of macro
values, and the **animator** moves the pad's puck by itself. Each works on its own.

### Macros

Eight **macros** sit in a strip above the transport row. Each is a dial that moves every control you assign to it, so one move can open a
filter, lengthen the decay and bring up a delay together.

![The macro strip, with the default macros assigned and macro 3 armed](docs/images/macros.png)

**How a macro works.** A macro adds to the control's own value: *what you see on the knob is what you set, and the macro moves the sound
from there.* A macro at 0 changes nothing, so a preset without macros plays exactly as before, and assigning a control does not change
what you hear. For each control the macro has a **range**: how far the macro at 1 takes it, as a share of the control's travel
(+100 % reaches the top, -50 % goes halfway down). When you assign, the range goes from where the knob is to the far end of its travel.
A control has one macro; a macro can drive as many controls as you like. The macro dial is a parameter, so your host can automate it.

**Which controls.** The continuous knobs: the gate's attack, decay, shuffle and gain, and for each channel the delay feedback and level, the
filter cutoff, resonance and LFO depth, the mod rate, depth and width, the four EQ knobs, the channel gain, pan and LFO to pan. Switches,
types, the pattern, and the delay time and LFO rate (which are steps while synced) are not assignable.

**Assigning.**
- Click the macro's **name**: it lights up (*click controls* appears under it). Then click the knobs it should drive. Click a knob that it
  already drives to take it away. Click the name again, or press **Esc**, to stop. Clicking another macro's name switches to it.
- Or right-click a knob > **Assign to macro** and choose one.
- A driven knob shows the macro's **number** in a purple badge, a purple **ring** for how far the macro takes it, and a dot for where it
  is now (it moves with the macro; the knob itself stays where you set it). While you point at a macro (or assign), everything it drives is
  highlighted.
- Right-click a driven knob > **Set the range of ...** for a slider from -100 % to +100 % (the sound follows it, and the whole drag is one
  undo step), or **Remove ... from this control**.

**Names and the menu.** Double-click a macro's name (or press **F2** on it) to rename it, up to 16 characters. Right-click a macro for a
menu: assign, rename, reset the value to 0, remove everything it drives, **Default macros** and **Clear all macros**. The default set
is: 1 Decay, 2 Shuffle, 3 Cutoff and 4 Reso (channel 1 filter), 5 Delay and 6 Feedback (channel 1), 7 Delay 2 (channel 2 delay level) and
8 Gain; it replaces the macros you have. Nothing is assigned until you ask.

**Presets, undo and the generators.** The names, the assignments and the macro values are saved with a preset and with the session; a
preset shows a **\*** when you change any of them, and loading another preset brings its macros (or none). Every change is one undo step.
RANDOMIZE, MUTATE and GENERATE BANK change the values *under* the macros and never the assignments (the presets of a batch keep the macros
of the sound they started from), and MUTATE does not count a preset that differs only in its macro values as another sound.

### The MORPH pad

Click **MORPH** at the right end of the macro strip to open the MORPH panel (click it again to close it).

![The MORPH panel: the pad with its puck, the corner buttons, and the eight macros with their MORPH switches](docs/images/morph.png)

- **Four corners, four snapshots.** Each corner of the pad holds a snapshot: a set of the eight macro values. The **puck** is the blend:
  each macro takes the mix of the four corner values, weighted by how near the puck is to each corner. The bars on the right show the
  four weights. The pattern itself is not morphed.
- **Fill a corner.** The **dice** next to a corner draws random macro values for it. The **store** button next to it keeps the macros as they are right now
  (set the macro dials the way you like, then store). Either one switches the morph on.
- **Move the puck.** Click or drag on the pad. The first drag switches the morph on. The arrow keys move it, **Shift** moves it in finer steps, and the
  keys **1** to **4** jump to a corner. A whole drag is one undo step. **Morph X** and **Morph Y** are host parameters, so you can automate the puck.
- **Switches.** Under each macro's dial a **MORPH** switch says whether the puck drives that macro. Switch it off to keep a macro where you set it.
  **ALL ON** and **ALL OFF** do all eight. A macro that the puck drives shows the blended value on its dial, in the panel and in the strip, and cannot be turned by hand;
  its own value is kept underneath and comes back when you switch it off.
- **Power and clearing.** The big button turns the whole morph on and off (off, the macros are just the dials). **CLEAR SNAPSHOTS** empties the four corners.
- **Saved.** Snapshots, switches, power and the puck position are saved with the preset and the session, and every change is one undo step. A preset without a morph plays as before.

### The animator

The **ANIMATOR** moves the puck along a path by itself, so the macros (and everything they drive) move over time. It is in the right-hand column of the MORPH panel, under the snapshot weights.

- **On and off.** **ANIMATOR ON / OFF** switches it (it is a host parameter, so it can be automated, and it is saved with the preset). Switching it on also switches the morph on. While it is on the
  puck is the animator's: the pad shows the **path** and a fading **trail** behind the puck, and the mouse and the keys leave the puck alone. Switched off, the puck goes back to where the pad
  (or your host's Morph X and Y) had it.
- **Path.** Twelve buttons, each drawn with its path: square, circle, triangle, diagonal, wave, multi-wave, figure eight, two Lissajous curves and three roses (3, 4 and 5 petals). Each path is a closed
  loop, and **REVERSE** runs it the other way round.
- **Speed.** With **SYNC** on, one trip round the path takes a number of bars of the time signature: 1/4, 1/2, 1, 2, 4, 8, 16 or 32 bars. With SYNC off it runs at a rate from 0.02 to 5 trips a second.
  Dragging the slider is heard as you go and is one undo step.
- **FOLLOW** keeps going. While the host plays, the puck's place on the path is worked out from the host's bar position, so a loop, a jump or an offline render always gives the same movement (as the
  step pattern does); while the host is stopped it runs free, so you can hear the movement while you edit. In the Standalone the footer's transport counts as the host. A free (Hz) trip is always free-running.
- **RETRIGGER** starts the path again from its beginning when the **pattern changes** (the pattern that plays, which switches at the start of a cycle) or the **transport starts**.
- **FREEZE** holds the puck where it is until you choose FOLLOW or RETRIGGER (then it goes to where the movement is).
- **Shape.** The strip under the macros reshapes the path on the pad (the twelve buttons still show the paths as they are drawn): **SIZE** (5 to 100 %), **STRETCH** (wider or taller, before it is
  turned), **ROTATE** (-180 to 180 degrees), **MOVE X** and **MOVE Y** and **START** (where on the path a trip begins; handy with RETRIGGER), plus **FLIP** (mirror it left to right) and **RESET**.
  The path always stays inside the pad. SIZE is a share of the largest the path can be at the current stretch and rotation (a turned square shrinks to fit, so 100 % still touches the edges), and
  MOVE is a share of the room that is left on each side (so there is no room to move at 100 %: make it smaller first). Like the knobs, a dial shows its value when you point at its name.
  Double-click a dial to reset it.
- **EDIT SHAPE** shows a dashed frame round the path on the pad, with two handles, and the pad then edits the shape instead of moving the puck (it works with the animator off too, and it stays on when you
  close and open the panel). **Drag the path** to move it, the **square handle** to size and stretch it (hold **Shift** to keep its proportions), the **round handle** to turn it (**Shift** turns in steps of
  15 degrees), use the **wheel** to size it, and **double-click** to put the shape back. A drag is heard as you go and is one undo step.
- **LOCK SHAPE** locks the shape so it cannot change by accident: while it is on the handles, the dials, FLIP and RESET do nothing (the pad then says SHAPE LOCKED). The lock is saved with the preset.
- **Saved.** The path, direction, speed, SYNC, mode and the shape (and its lock) are saved with the preset and the session, and every change is one undo step. A preset without an animator plays as before (it is off).
