// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "HelpContent.h"

// The TUTORIAL: lessons to follow with the plug-in open (markup: see HelpContent.h). Each one is a few numbered steps and ends in something you can hear.
namespace ug::help::detail
{
std::vector<RawPage> tutorialPages()
{
    return {
        { "lesson-welcome", "BEFORE YOU START", "How the tutorial works", R"HELP(
These lessons take about half an hour in all. Each is a few short steps to do with UltraGate open next to this window, and each ends with something you can hear. Do them in order; every lesson builds on the one before.

## What you need
- A **stereo** track in your host with a steady sound on it: a drum loop, a pad, a synth chord or even noise. Long, sustained sounds show off the gate best.
- Or the **Standalone** app with a sound arriving at its audio input.

> To read about a control in more detail, press **F1** with the mouse over it, or switch to the **GUIDE** tab above.

When a step says to **click**, it means the left mouse button. **Right-click** is the right one. Press **Esc** to close this window and come back with **SETTINGS > HELP > OPEN TUTORIAL**.
)HELP" },

        { "lesson-hear", "LESSON 1 TO 3: THE GATE", "1. Hear it", R"HELP(
Let's start from a clean sound.

1. Click the preset name in the toolbar. In the browser that opens, press **INIT**. This loads the plain default sound.
2. Close the browser (press **Esc**).
3. Start your host's transport. In the Standalone, press **PLAY** in the row above the footer.
4. Listen. Your sound should now pulse in time with the tempo.

## What you are hearing
The grid in the middle decides when the gate is open. The glowing box is the step playing right now. Watch it travel along the row.

![The Standalone's PLAY / STOP button and tempo, in the row above the footer](transport)

> No pulsing? Check that the transport is playing, that some steps are lit, and that **ROUTE** is not on Bypass.
)HELP" },

        { "lesson-rhythm", "LESSON 1 TO 3: THE GATE", "2. Draw a rhythm", R"HELP(
Now make the rhythm your own.

![The step grid you are drawing in (the outline)](steps)

1. Hold **Shift** and click one lit step. All the steps clear.
2. Click boxes **1, 5, 9 and 13**. That is one hit on every beat, four on the floor.
3. Add the off-beats: click **3, 7, 11 and 15**. Now it is steady eighths.
4. Drag across the boxes **2 to 4** to paint three at once. Right-click a box to erase it.
5. Click the thin strip above **step 1** to add a **tie**. Step 1 now holds its level instead of fading.

## Try this
Make a pattern that leaves a gap, such as steps 1, 4, 7, 10 and 14. Odd gaps sound interesting.

> Mistake? Press **Ctrl+Z** to undo. **Shift+click** fills all steps, and a second Shift+click clears them.
)HELP" },

        { "lesson-shape", "LESSON 1 TO 3: THE GATE", "3. Snappy or smooth", R"HELP(
The four knobs beside the grid change how every hit sounds.

![The gate knobs](gate)

1. Drag **ATTACK** all the way down and **DECAY** low. Listen: sharp, choppy hits.
2. Slowly raise **DECAY**. The hits get longer and begin to run into each other.
3. Raise **ATTACK** a little. The start of every hit softens into a pulse.
4. Raise **SHUFFLE**. Every second step slides late and the rhythm swings.

## Seeing the numbers
Knobs show no numbers. Point at the name under a knob and it turns into the value. Hold **Shift** while dragging for fine steps.

> **Ctrl+click** a knob to put it back to its default value.
)HELP" },

        { "lesson-patterns", "LESSON 4 TO 6: SOUNDS", "4. Two patterns that take turns", R"HELP(
UltraGate keeps four rhythms. Let's use two.

![PATTERN 1 to 4, MODE and AUTO, and the four small pictures of the patterns](patterns)

1. Click **PATTERN 2**. The grid is now empty (or shows a different rhythm).
2. Draw a different rhythm here, for example steps 1, 2, 3, 5, 9, 10, 11 and 13.
3. Click **MODE** until it reads **1>2**.
4. Make sure **AUTO** is lit.
5. Listen: pattern 1 for a bar, then pattern 2 for a bar, and so on.

## Watching it work
The four tiny pictures at the bottom right of the grid show every pattern. The **outlined** one is selected and the **bright** one is the one playing right now.

## Try this
Set **MODE** to **1>4** and draw something in patterns 3 and 4. Now the song has four bars before it repeats.

> Prefer to switch yourself? Click **MIDI SW**, then play the notes C, C#, D or D# on a MIDI keyboard.
)HELP" },

        { "lesson-effects", "LESSON 4 TO 6: SOUNDS", "5. Echo and a filter", R"HELP(
Time to colour the sound. Start with **channel 1**, the cyan row.

![Channel 1: Delay, Filter, Mod, EQ and the channel column](channels)

1. Make sure **DELAY** is lit (click its name to switch it on).
2. Make sure **SYNC** is lit and click the button beside it until it reads **1/2**.
3. Raise **LEVEL** until you hear echoes, and **FDBK** (feedback) for more repeats.
4. Click **FILTER** to switch it on and choose **LOW-PASS**.
5. Slowly lower **CUTOFF**. The sound gets darker. Raise **RESO** for a sharper, whistling edge.

## Now the amber channel
1. Switch on **channel 2's Delay** and set it to **3/4**.
2. Turn **PAN** of channel 1 to the left and channel 2 to the right.
3. Listen to the two echoes bounce across the stereo picture.

> Choose **MOD** and try **CHORUS**, **FLANGER** and **PHASER** to make it swirl.
)HELP" },

        { "lesson-save", "LESSON 4 TO 6: SOUNDS", "6. Save your sound", R"HELP(
Sounds you like should be kept.

![The toolbar: SAVE, and the preset name that opens the browser](presets)

1. Press **SAVE** in the toolbar (or **Ctrl+S**).
2. The **SAVE AS** form opens. Type a name, choose a bank (or make a new one) and press **SAVE**.
3. The toolbar now shows your preset. Change any knob. A star (*) appears after the name: it means the sound differs from what is saved.
4. Press **SAVE** again to update the preset, or click **UNDO** to take your change back.

## Loading it again
Click the preset name to open the browser, or step through the bank with **<** and **>**. Click the star beside a preset to mark it as a favourite.

> Your presets live in a folder on your computer. The Guide's page "Getting more banks" shows how to share them.
)HELP" },

        { "lesson-macros", "LESSON 7 TO 9: MOVEMENT", "7. One dial, many changes", R"HELP(
A **macro** is one dial that moves many knobs together. The strip above the transport row has eight.

![The macro strip](macros)

1. Click the name **Macro 1**. It lights up.
2. Click the **CUTOFF** knob of channel 1. A small purple **1** appears on it.
3. Click the **RESO** knob too, then press **Esc** to finish.
4. Turn the **Macro 1** dial. Both knobs move, and so does the sound.
5. Right-click the **CUTOFF** knob and choose **Set the range**. Make it smaller, or negative to move the other way.

## A quick start
Right-click any macro name and choose **Default macros**. You get eight ready-made dials for decay, shuffle, cutoff, resonance, delay and gain.

> Macros can be automated by your host, so one lane of automation can move many things.
)HELP" },

        { "lesson-morph", "LESSON 7 TO 9: MOVEMENT", "8. Morph and animate", R"HELP(
The **morph pad** blends four sets of macro values with one puck.

![The MORPH panel](morph)

1. Press the **MORPH** button at the right of the macro strip.
2. Set the macro dials to a sound you like. Click the **store** button beside the first corner.
3. Change the dials to something different and store the second corner. Repeat for corners 3 and 4. (The **dice** button beside a corner fills it with random values.)
4. Press **MORPH OFF** so it reads **MORPH ON**.
5. Drag the puck around the pad. The sound blends between your four snapshots.

## Let it move by itself
1. Press **ANIMATOR OFF** so it reads **ANIMATOR ON**.
2. Pick one of the twelve paths. The puck now travels along it.
3. Press **SYNC** and choose how many bars a trip takes.
4. Press **EDIT SHAPE** and drag the path on the pad to make it bigger, smaller, turned or moved. Press **LOCK SHAPE** to keep it safe.
)HELP" },

        { "lesson-dice", "LESSON 7 TO 9: MOVEMENT", "9. Roll the dice", R"HELP(
When you want a surprise, let UltraGate make one.

![The RND button and the panel its arrow opens](randomize)

1. Press **RND** in the toolbar. The sound changes in one go.
2. Not keen? Press **UNDO** and try again. Each press is one step.
3. Click the small arrow beside **RND** to open the panel.
4. Raise **AMOUNT** for bigger changes. Click the padlock beside any part you want to keep, such as the pattern.
5. Roll again. Only the unlocked parts change.

## Making a whole bank
1. Press **GENERATE BANK...** in the panel.
2. Choose a name and how many presets, and let it run.
3. Open the browser and listen through the new bank. Star the good ones and delete the rest.

> Every result has a seed number. Type it in **SEED** to get exactly the same result again.
)HELP" },

        { "lesson-done", "WHERE NEXT", "10. Where to go next", R"HELP(
You have now drawn a rhythm, shaped it, chained patterns, added effects, saved a sound and set it moving. That is nearly everything.

## To learn more
- The **GUIDE** tab explains every part of the window, page by page.
- **F1** opens the guide at the page for the control under your mouse.
- Right-click a knob or a button for its menu.

## If something goes wrong
Look at the Guide's last page, **If something is wrong**. To report a problem, use **SETTINGS > HELP > SAVE DEBUG REPORT** and send the two files it makes.

## Have fun
Rhythm gates reward experimenting. Try a very slow gate on a pad, or a fast pattern with long ties. Use **UNDO** freely.
)HELP" },
    };
}
} // namespace ug::help::detail
