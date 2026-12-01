// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "HelpContent.h"

// The GUIDE: what everything is for, in the order you meet it (markup: see HelpContent.h). Keep a page short enough to read in a minute.
namespace ug::help::detail
{
std::vector<RawPage> guidePages()
{
    return {
        // ------------------------------------------------------------------------------------------------------------------------------------
        { "welcome", "START HERE", "What is UltraGate?", R"HELP(
UltraGate is a **rhythm gate**. Picture a tap that opens and shuts very fast, over and over, following a pattern you draw. Whatever sound you send in (drums, a pad, a synth, noise) comes out chopped into that rhythm.

After the gate the sound goes through **two effect channels**, each with a delay, a filter, a modulation effect and an EQ. The two channels are mixed together at the end.

## Three ideas are all you need
- **Steps.** A row of little boxes is your rhythm. A lit box lets the sound through; an empty box keeps the gate shut.
- **Patterns.** You have four rhythms and can switch between them, even automatically.
- **Effects.** Each channel colours the chopped sound. Channel 1 is cyan, channel 2 is amber.

## How to read this guide
Use the contents on the left, or **NEXT** and **BACK** at the bottom, to go page by page. Press **Esc** to close. The **TUTORIAL** tab at the top has short lessons to follow with the plug-in open.

> UltraGate works on a **stereo** track. It follows your host's tempo and time signature. In the Standalone app it has a small transport of its own.
)HELP" },

        { "window", "START HERE", "A tour of the window", R"HELP(
Everything is on one screen. The outlines show the parts, from top to bottom:

![The window: the toolbar, the rhythm area, the two effect channels, the macro strip and the transport row with the meters](window)

## The toolbar
The preset name with **<** and **>** to step through presets, **SAVE**, **UNDO** and **REDO**, **RND** (roll the dice on the sound) and **SETTINGS**.

## The rhythm area
The four **PATTERN** buttons, then the **step grid** where you draw the rhythm. Beside it are the gate knobs (**ATTACK, DECAY, SHUFFLE, GAIN**) and the buttons **MODE, ROUTE, AUTO** and **MIDI SW**. A slim **timing strip** under the grid shows the tempo and the step size. Four tiny pictures at the right show all four patterns.

## The two effect channels
**Channel 1** (cyan) is the top row, **channel 2** (amber) the bottom row. Each has Delay, Filter, Mod and EQ, and a column for gain and pan.

## The macro strip
Eight dials, each able to move many knobs at once, and the **MORPH** button.

## The bottom
The transport row (play, tempo, time signature), then the status line and the level meters.

> Point at any control to see a tooltip. You can drag the window's bottom-right corner to make it bigger or smaller (75% to 200%).
)HELP" },

        { "controls", "START HERE", "Knobs and buttons", R"HELP(
## Knobs
![The delay card of channel 1. The outlined knobs are dragged up and down; point at a name to see the value](knobs)
- **Drag** up or down to change a value. Hold **Shift** while dragging for fine steps.
- **Ctrl+click** puts the knob back to its normal value.
- **Double-click** lets you type a value from 0 to 100.
- **Right-click** opens a small menu (reset, type a value, assign to a macro).
- A knob shows no number. **Point at the name under it** and the name turns into the value. The value also shows while you drag.

## Buttons
Click to press. A button that controls one setting (ROUTE, MODE, SYNC, the filter types...) can be reset too: **right-click** it and choose **Reset to default**, or press **Home** while it has the focus.

## When you change your mind
**Ctrl+Z** takes back your last change and **Ctrl+Y** does it again (click the plug-in window first). The UNDO button remembers many steps; see the page on undo.

> Colours mean something. **Cyan** is channel 1 and **amber** is channel 2 (the gate knobs and the meters use them too). **Green** is everything else that lights up: buttons, steps, panels. **Purple** means a macro is involved.
)HELP" },

        // ------------------------------------------------------------------------------------------------------------------------------------
        { "steps", "MAKE A RHYTHM", "The step grid", R"HELP(
The grid is your rhythm. Each box is a **step**, a small slice of time. Played from left to right, once through, over and over.

![The step grid: the boxes are steps, the thin strip above them holds the ties](steps)

## Drawing
- **Click** a box to turn it on (it lights up green) or off.
- **Drag** across boxes to paint several on, or several off.
- **Right-click** (or **Alt+click**) erases. Drag to erase many.
- **Shift+click** fills every step of the pattern. Do it again on a lit step to clear them all.

## Ties
The thin strip above each step is a **tie**. A tied step does not fade away: it holds the sound level for the whole step, so you can make longer notes.

## What the marks mean
- A glowing border is the step playing right now.
- A light line marks the end of each beat, and a brighter line the end of the bar. A tie is drawn in pale green.
- Boxes past the end of the pattern are dimmed. They are remembered and come back if the pattern grows again.

> Try it: turn on steps 1, 5, 9 and 13 for four steps to the bar. Then add ties on step 1 to make a held note.
)HELP" },

        { "gate-shape", "MAKE A RHYTHM", "Shape each hit", R"HELP(
The four knobs beside the grid decide how every step sounds.

![The four gate knobs: ATTACK, DECAY, SHUFFLE and GAIN](gate)

- **ATTACK**: how slowly the sound fades **in** when a step starts. At zero it opens almost instantly.
- **DECAY**: how long the sound takes to fade **out**. Short means sharp and choppy. Long lets the steps run into each other.
- **SHUFFLE**: pushes every second step a little late for a swung, bouncy feel.
- **GAIN**: how loud the gated sound is.

## Quick recipes
- **Tight and choppy:** ATTACK at 0, DECAY short.
- **Smooth pulse:** raise both ATTACK and DECAY.
- **Swing:** raise SHUFFLE a little.

You can turn these while it plays, or automate them. A step that is already sounding simply speeds up or slows down its fade. Nothing clicks.
)HELP" },

        { "timing", "MAKE A RHYTHM", "Timing and bars", R"HELP(
UltraGate follows your host's tempo and time signature, so the rhythm always stays in time.

By default the pattern is **one bar of 16th notes**: 16 steps in 4/4, 12 in 3/4, 14 in 7/8. This is **AUTO** length.

## The timing strip
The slim strip under the grid shows the time signature, tempo, step size and pattern length. Its small **v** button opens the **timing panel** (press **Esc** to close it):

![The timing strip under the grid](timing-strip)

![The timing panel, opened with the v button](timing-panel)
- **AUTO** or **FREE** length. FREE lets you pick 1 to 32 steps; the pattern then repeats every that many steps.
- **Step size:** 1/4, 1/8, 1/16, 1/32 or 1/64.
- **Step feel:** straight, triplet or dotted.
- **Bar fit:** what to do when a bar is not a whole number of steps.

Changing the step size or the length moves your steps so that the rhythm stays the same.

## When the strip turns coral
A **!** badge and a coral outline mean something about the timing needs a look, for example your host changed the time signature. Open the strip to read why, then press **GOT IT**.

> A pattern can have up to 32 steps. Over 16 steps the grid gets a second row.
)HELP" },

        { "patterns", "MAKE A RHYTHM", "Four patterns", R"HELP(
You have **four patterns**, each with its own steps and ties. The grid shows the selected one.

![The pattern buttons, MODE, AUTO and MIDI SW, and the four small pictures of the patterns](patterns)

## Choosing
- **PATTERN 1 to 4** picks a pattern (and puts **MODE** back to Selected).
- The four tiny pictures at the bottom right show all patterns. The **outlined** one is selected, the **bright** one is playing. Click one to select it.

## Letting them take turns
**MODE** cycles through:
- **Selected:** just the pattern you picked.
- **1>2:** patterns 1 and 2 alternate, one bar each.
- **3>4:** patterns 3 and 4 alternate.
- **1>4:** all four in a row.

**AUTO** lit means the chain switches by itself. Unlit, the pattern stays where you put it.

## Playing them from a keyboard
Light **MIDI SW** and the notes **C, C#, D and D#** (any octave) select patterns 1 to 4.

> A new pattern starts at the next bar, so the rhythm never breaks in the middle. In a chain with AUTO lit, the chain decides which pattern plays.
)HELP" },

        { "route", "MAKE A RHYTHM", "Route", R"HELP(
**ROUTE** decides where the gated sound goes. Click it to cycle through three choices.

![The ROUTE button](route)

- **Normal:** the gated sound goes through the effects. This is what you want most of the time.
- **Passthru:** the effects get the gated sound, and the original, un-gated sound is added on top. Good for adding rhythmic echoes to a sound that keeps playing.
- **Bypass:** the gate is switched off, so the sound is not chopped. The effects still run.

> Try Passthru with a long delay: the dry sound plays continuously while the echoes follow your pattern.
)HELP" },

        // ------------------------------------------------------------------------------------------------------------------------------------
        { "channels", "EFFECTS", "Two effect channels", R"HELP(
Both channels receive the same gated sound and their results are added together. Give them different settings to make something wide and interesting.

![Channel 1: Delay, Filter, Mod, EQ and the channel column. Channel 2 below it looks the same in amber](channels)

## Inside a channel
The sound passes through four effects in this order: **Delay**, **Filter**, **Mod**, **EQ and drive**. Click an effect's name to switch it on or off. A dimmed effect is off.

## The channel column
The column at the right of each channel sets that channel's **GAIN** (level) and **PAN** (left to right), and has a small slow wobble called an **LFO** that can move the pan.

> Turn a whole channel down with its GAIN to hear the other one on its own.
)HELP" },

        { "delay", "EFFECTS", "Delay", R"HELP(
A delay repeats the sound after a short wait, like an echo.

![The delay card: the DELAY switch, SYNC, the time button, x2 and DOT](delay)

- **TIME**: how long to wait.
- **FDBK** (feedback): how many repeats you get. More feedback, more echoes.
- **LEVEL**: how loud the echoes are.

## Locked to the tempo, or free
- **SYNC** (lit) locks the delay to the song's tempo. The button next to it picks 1/4, 1/2, 3/4 or 1 beat.
- **FREE** lets you set the time in seconds with the TIME knob.
- **x2** makes the time twice as long and **DOT** makes it one and a half times as long. Both together make it three times as long.

> For a classic rhythmic echo: SYNC on, 1/2 beat, a little feedback.
)HELP" },

        { "filter-mod", "EFFECTS", "Filter and Mod", R"HELP(
## Filter
![The filter types and the mod types](filter-mod)
A filter lets some of the sound through and holds back the rest.
- Choose **LOW-PASS** (keeps the lows, muffles the highs), **HIGH-PASS** (the opposite) or **BAND-PASS** (keeps a band in the middle).
- **CUTOFF** is where the filter starts to cut. **RESO** (resonance) adds a whistle at that point.
- **LFO** sets how much the channel's slow wobble moves the cutoff.

## Mod
Mod effects make the sound swirl.
- Choose **CHORUS** (thicker), **FLANGER** (a jet whoosh) or **PHASER** (a soft sweep).
- **RATE** is how fast it moves, **DEPTH** how much, **WIDTH** how wide in the stereo picture.

> A resonant low-pass with the cutoff turned slowly is the classic filter sweep. A macro can do the turning for you.
)HELP" },

        { "eq-output", "EFFECTS", "EQ, drive and the channel column", R"HELP(
## EQ and drive
![The EQ card and the channel column](eq-output)
- **BASS, MID, TREBLE**: a three-band tone control. Turn up to boost, down to cut.
- **DRIVE** adds warm, crunchy distortion.

If bright sounds turn gritty at high drive, turn on **OVERSAMPLE DRIVE (2x)** in SETTINGS > AUDIO.

## The channel column
- **GAIN**: how loud the channel is.
- **PAN**: where it sits, from `L 100` (all left) through the middle to `R 100` (all right).
- **LFO>PAN**: how far the slow wobble swings the pan back and forth.
- **LFO RATE**: how fast the wobble runs. With **SYNC** lit it takes 1, 2, 4 or 8 bars for a round trip; with **FREE** the knob sets the speed.
)HELP" },

        // ------------------------------------------------------------------------------------------------------------------------------------
        { "presets", "KEEP YOUR SOUNDS", "Presets and banks", R"HELP(
A **preset** is a saved sound: the pattern, the gate and every effect. Presets live in **banks**, which are just groups with a name.

![The toolbar and the preset browser. Click the outlined name to open the browser](presets)

## Choosing a sound
- The toolbar shows the loaded preset. **<** and **>** step through its bank.
- Click the name to open the **browser**: pick a bank on the left, search, filter by category or tag, and click a preset to load it.
- Click the **star** (or press **F**) to mark a favourite.

## What the name shows
- An asterisk (*) after the name means you changed something since it loaded.
- **Init** means no preset is loaded: you are on the plain default sound.

## Saving
- **SAVE** (or **Ctrl+S**) updates the loaded preset. With none loaded it opens **SAVE AS**, where you pick a name, bank, category and notes.
- In the browser, **INFO** edits details, **MOVE** changes the order, **RENAME** and **DELETE** do what they say, and **INIT** loads the default sound.

> A preset marked **LEGACY** came from an earlier version. It plays as it always did. SAVE never overwrites it: it offers a copy in the new format.
)HELP" },

        { "more-banks", "KEEP YOUR SOUNDS", "Getting more banks", R"HELP(
UltraGate has no download feature and makes no network connections. Banks made by other people reach you as files.

## A folder of presets
1. Open the browser and press **FOLDER** (or use **BANKS > Open the presets folder**).
2. Copy the bank's folder into the folder that opens. It is `%APPDATA%\UltraGate\Presets`.
3. Choose **BANKS > Rescan the presets folder**.

## One .ugbank file
Choose **BANKS > Import presets or a bank...** and pick the file. Nothing is overwritten.

## Sharing yours
**BANKS > Export** saves a bank as one `.ugbank` file you can send to a friend.

## Your host's programs
Your host's list of 128 programs follows the bank of the preset you loaded last.
)HELP" },

        { "undo", "KEEP YOUR SOUNDS", "Undo and redo", R"HELP(
Every change you make can be taken back.

![UNDO and REDO in the toolbar](undo)

- **UNDO** and **REDO** in the toolbar, or **Ctrl+Z** and **Ctrl+Y**.
- The small **arrow** on each button opens a list of your recent steps, newest first, with names such as "Gate Gain: 1.6 dB to 4.1 dB". Point at one to preview what it would change, and click it to go back (or forward) to that point.
- **Clear history** at the bottom of the list forgets them all.

## What counts as one step
A knob drag, a button click, one stroke across the grid and loading a preset are each one step. A burst of quick edits to one knob is also just one step.

> Pattern changes made by AUTO or MIDI switching while it plays are not recorded. Your own edits are.
)HELP" },

        // ------------------------------------------------------------------------------------------------------------------------------------
        { "randomize", "MAKE IT MOVE", "Randomize and Mutate", R"HELP(
Stuck for ideas? Let UltraGate roll the dice.

![The RND button and the RANDOMIZE / MUTATE panel it opens](randomize)

## RND
The **RND** button in the toolbar changes the sound in one step, so **UNDO** brings it back. Its small arrow opens the **RANDOMIZE / MUTATE** panel.

## Two modes
- **RANDOMIZE** makes new values for the knobs, in the style you choose.
- **MUTATE** (the button then reads **MUT**) borrows parts from your own presets and mixes them, and changes the pattern a little.

## The panel
- **AMOUNT** (called **DIVERGENCE** in Mutate): how far from the current sound to go.
- **MODULES**: a list of the parts of the sound. Each has a trigger (change just this part) and a **padlock** (keep it safe from the dice).
- **STYLE**: the kind of sound to aim for. **REACH** decides whether to stay near normal settings or explore widely.
- **SEED**: every result has a number. Type it in to get the same result again, or press **USE LAST**.

> Found a good one? Save it right away. If you did not, UNDO goes back.
)HELP" },

        { "generate", "MAKE IT MOVE", "Generate a bank", R"HELP(
**GENERATE BANK...** (in the Randomize / Mutate panel) makes a whole series of variations of the current sound in one go.

1. Pick RANDOMIZE or MUTATE and set up the panel as you like it.
2. Press **GENERATE BANK...**.
3. Choose a prefix and how many presets to make.
4. Choose a new bank, or add to an existing one.

The presets are named with your prefix and a number (`prefix-01`, `prefix-02`, ...). Each description holds its seed, so you can remake any of them. The sound you have loaded is not changed.

> Then browse the new bank, star the keepers and delete the rest.
)HELP" },

        { "macros", "MAKE IT MOVE", "Macros", R"HELP(
A **macro** is one dial that moves many knobs at once. The strip above the transport row has eight.

![The macro strip: eight dials and the MORPH button. A purple ring and number on a knob mean a macro moves it](macros)

## Using them
- Turn a macro dial with the mouse, the arrow keys or your host's automation.
- A macro at 0 changes nothing. Your own knob settings stay as the starting point; the macro adds to them.

## Assigning knobs
1. Click a macro's **name**. It lights up.
2. Click the knobs it should move. Click a knob again to let go of it.
3. Press **Esc** or click the name again to finish.

You can also right-click a knob and choose **Assign to macro**.

A knob that a macro drives shows the macro's number, a purple ring for how far the macro moves it, and a dot for where it is right now. Right-click it and choose **Set the range** to change how far, or which direction (a negative range goes the other way).

## Good to know
- Double-click a name to rename it.
- Right-click a name for **Default macros** (a handy set of eight) and **Clear all macros**.
- Only smooth knobs can be driven. Not switches, types or the pattern.
- Macros are saved in your presets.
)HELP" },

        { "morph", "MAKE IT MOVE", "The morph pad", R"HELP(
The **MORPH** button at the end of the macro strip opens a pad with four corners. Each corner holds a **snapshot** of all eight macro dials.

![The MORPH panel: the pad with its four corners and the round puck](morph)

## Using the pad
- Click or drag on the pad. The round **puck** blends the four snapshots: near a corner you get that corner's sound, in the middle a mix.
- **Arrow keys** nudge the puck (Shift for tiny steps). The keys **1 to 4** jump to a corner.
- Beside each corner is a **dice** (random macro values for that corner) and a **store** button (keep the macros as they are right now).

## Setting it up
1. Set the macro dials how you like them.
2. Press the **store** button on a corner.
3. Repeat for the other corners.
4. Switch the morph on with the **MORPH ON / OFF** button and move the puck.

Each macro has its own **MORPH** switch. When it is off, the puck leaves that macro alone.

> The puck's position is a pair of host parameters (Morph X and Y), so your host can automate it.
)HELP" },

        { "animator", "MAKE IT MOVE", "The animator", R"HELP(
The **animator** moves the puck for you, along a path, in time with the music. Switch it on with the **ANIMATOR ON / OFF** button in the MORPH panel.

![The animator: the path, its shape dials and the ANIMATOR button](animator)

## Choosing a movement
- Pick one of the **twelve paths**.
- **REVERSE** runs it the other way.
- **SYNC** (lit) makes one trip take 1/4 to 32 bars. Unlit, it runs at a speed in Hz.

## Modes
- **FOLLOW:** locked to your host's bar position. A loop or a jump gives the same movement every time.
- **RETRIGGER:** starts the path again when the pattern changes or the transport starts.
- **FREEZE:** holds the puck still.

## Bending the path
The shape strip below the pad has **SIZE, STRETCH, ROTATE, MOVE X, MOVE Y** and **START** dials that reshape the path, and **FLIP** mirrors it. Press **EDIT SHAPE** to drag the path directly on the pad: drag it to move it, the square handle to size or stretch it, the round handle to turn it. The path always stays inside the pad.

**LOCK SHAPE** stops any accidental change.

> While the animator is on, the pad leaves the puck to the animator.
)HELP" },

        // ------------------------------------------------------------------------------------------------------------------------------------
        { "transport", "GOOD TO KNOW", "Playing, tempo and the Standalone", R"HELP(
## In a host (your DAW)
The row above the footer shows the host's **tempo** and **time signature**. If the host sends no time signature, 4/4 is assumed. When the host is stopped, the gate keeps running at the current tempo.

## In the Standalone app
There is no host, so UltraGate has a small transport of its own:

![The Standalone's transport: PLAY / STOP, the tempo, TAP and the time signature](transport)
- **PLAY / STOP**: it always starts stopped. While stopped, the gate stands open and you hear the input.
- **Tempo**: drag it, use the arrow keys (tenths) or the mouse wheel, or double-click to type a number from 20 to 400.
- **TAP**: tap in time to set the tempo. It averages your last few taps (five by default; change this in SETTINGS > TRANSPORT).
- **TIME SIG**: beats per bar and the note value of a beat.

They are remembered for next time.

> The Standalone gates whatever arrives on its audio input.
)HELP" },

        { "meters", "GOOD TO KNOW", "Level meters", R"HELP(
The meter at the bottom right has two rows. **IN** is what comes in and **OUT** is what goes out.

![The level and loudness meters](meters)

## LEVEL (top row)
Each bar is how loud a channel is (left above right). The pale bar behind it is the peak, a thin tick holds the highest recent peak, and a **red marker** says it reached full scale. The output is cut off there, so avoid red.

## LUFS (bottom row)
This is **loudness** as people hear it. The top bar is the last 0.4 seconds, the bottom bar the last 3 seconds, and the number is the average over the whole time.

## More
- **Click** the meter to reset the red markers and the average.
- **Double-click** it (or right-click) to open the big meters in SETTINGS > METERS, with more options.
)HELP" },

        { "settings", "GOOD TO KNOW", "Settings", R"HELP(
**SETTINGS** in the toolbar opens a panel with six tabs. Each option says whether it is **PER SESSION** (saved with your project) or **PER USER** (saved on this computer for every copy of UltraGate).

- **AUDIO:** OVERSAMPLE DRIVE (2x) for a cleaner drive, SOFT CLIP OUTPUT to round off peaks, and what loading a preset does: smooth the changes, restart the pattern chain, keep your patterns.
- **INTERFACE:** the high-contrast theme and the beat dividers.
- **TRANSPORT:** the Standalone's tempo and time signature, and how many taps TAP averages.
- **METERS:** the larger meters and their options.
- **HELP:** this guide, the tutorial and the debug report.
- **ABOUT:** the version, and where your presets and settings are kept.

SETTINGS opens on the tab you left it on.

![The settings panel, opened with the SETTINGS button](settings)
)HELP" },

        { "keyboard", "GOOD TO KNOW", "Keyboard and mouse", R"HELP(
You can use UltraGate without a mouse. Click the plug-in window first so it has the focus.

## Moving around
- **Tab** and **Shift+Tab** move between controls. A white ring shows where you are.
- **Space** or **Enter** presses a button.
- **Arrow keys** change a knob by 1% (**Shift**: 0.1%). **Page Up / Page Down**: 10%. **Home** resets. **Enter** opens the value box.

## In the step grid
- **Arrow keys** move the cursor. **Space** turns a cell on or off. **Delete** erases it.
- Add **Shift** to Space or Delete to fill or clear the whole pattern.

## Everywhere
- **Ctrl+Z** undo, **Ctrl+Y** redo, **Ctrl+S** save the preset.
- **F1** opens this guide at the page for whatever is under the mouse.
- **Esc** closes a panel.
)HELP" },

        { "problems", "GOOD TO KNOW", "If something is wrong", R"HELP(
## Nothing is gating
- Is the transport playing? In the Standalone, press **PLAY**.
- Is at least one step on?
- Is **ROUTE** set to Bypass?

## The sound is silent
Make sure at least one effect channel is not turned all the way down (check each channel's **GAIN**).

## The window is too big or small
Drag the bottom-right corner. UltraGate remembers the size.

## Hard to read
SETTINGS > INTERFACE > **HIGH CONTRAST**.

## Telling someone about a problem
![The HELP tab of the settings panel, with the SAVE DEBUG REPORT button](debug-report)
SETTINGS > HELP > **SAVE DEBUG REPORT** saves two files with the name you choose: a `.html` page you can open in a browser and a `.json` file with the same facts. They describe the plug-in version, your host, the loaded preset and everything that differs from it, every setting, the macros, the options and the undo history.

> The report holds no license key, user name, computer name or file path, so it is safe to attach to a message.
)HELP" },
    };
}
} // namespace ug::help::detail
