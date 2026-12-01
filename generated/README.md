# Generated banks

Three banks of presets made with UltraGate's own Randomizer, kept here for later use (they may ship with the plug-in one day). Each bank has 127
presets, so every preset is one of the 128 programs a host sees, and at least 7 presets in each of the 14 categories (more for Drums, Synths, Bass and
Guitars, which are the busiest).

| Bank | Reach | What it is |
|---|---|---|
| **UltraGate Essentials** | TYPICAL | Realistic, usable starting points: every value stays near the ranges of the style. |
| **UltraGate Explorations** | WIDE | Bolder variations: wider ranges, Euclidean rhythms on some, and some presets blend a style with a related one. |
| **UltraGate Motion** | TYPICAL | Essentials-style sounds that move by themselves: the default macros, four random morph snapshots and the animator on one of the twelve paths. |

Each bank is here twice: as a **folder of `.ugpreset` files** (with its `bank.json`, which keeps the play order) and as **one `.ugbank` file**.

## Using them

- **Import:** in the plug-in, open the preset browser, then BANKS > Import presets or a bank... and choose a `.ugbank` file. Nothing is overwritten.
- **By hand:** copy a bank's folder into `%APPDATA%\UltraGate\Presets` and choose BANKS > Rescan the presets folder.

## How they were made

`UltraGateSmokeTest --make-banks <folder>` (the code is `Tests/MakeBanks.cpp`). For each category and bank it makes candidates with the Randomizer from
the Init sound (CHANGE TYPES on, all four patterns, the style of the category) with fixed seeds, so the same build makes the same banks (only the ids and
times differ). Every candidate is played through the plug-in's own signal path (six bars of a saw wave at -12 dBFS, 120 BPM, 4/4) and is dropped when it

- clips, or is silent or almost silent,
- hardly gates (the output has to go quiet for some of the time, and not all of it), or
- plays a pattern with fewer than three steps (the selected pattern, or the patterns of its chain).

Names are a word that fits the sound (Tight, Dark, Echoing, Wide, ...) and a noun of the category. Each preset's tags and description say what is in it
(the steps and ties of pattern 1, the pattern chain, the effects of each channel) and the **seed** that made it.

**The Motion bank** takes the Essentials recipe (its own seeds) and adds a motion layer to each sound: the default macros (Decay, Shuffle, Cutoff, Reso, Delay,
Feedback, Delay 2, Gain), four random snapshots of the macro values in the corners of the morph pad, the morph on for macros 1 to 7 (Gain is left alone so the
loudness stays put), and the animator on a path chosen from the seed (path, direction, speed, SYNC and mode all vary; the description names them). Its candidates are
played with the animator running, and again with the puck held on each of the four corners: they must be audible and must not clip there either. Because the
sound moves, a good share of candidates is dropped (most for clipping): the survivors are the ones that stay well behaved all over the pad.
`UltraGateSmokeTest --make-banks <folder> --motion-only` makes only this bank (and avoids the names of the others in the folder), so the Essentials and
Explorations files are left exactly as they are.

## Notes

- The sounds were checked by measuring, not by listening. Listen to them, keep the good ones and delete the rest.
- Routing, timing and levels were not randomized: every preset is Normal routing, 4/4-friendly AUTO length at 1/16 steps, and the default levels.
- The Randomizer's ranges are a first pass (see `PLAN_generators.md`), so these banks will be worth making again when they are tuned.
