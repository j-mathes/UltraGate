# Plan: Randomizer, Mutate and Animate

Status: **built through 0.44.0.** The Randomizer, its panel, GENERATE BANK, Mutate and LEARN FROM MY LIBRARY (0.36.0 to 0.40.0) and Animate (macros 0.41.0, the morph pad 0.42.0, the animator
0.43.0 and its shape 0.44.0, designed in section 6) are done, with pluginval passing on every release since 0.25.0. What is left is in "Later" below: 1.0 is still held back (hands-on DAW pass and the JUCE
licence decision). The implementation notes are in ENHANCEMENTS.md, 4.6.

### Progress (☑ done, ☐ still to do)

**0.36.0 Randomizer engine**
- ☑ Engine, modules and locks (16 modules, routing, timing and levels locked by default)
- ☑ AMOUNT, REACH (typical / wide) and the safety caps; "keep one effect on" rule
- ☑ Stateless seeded random numbers, golden test for a fixed seed
- ☑ Profiles from the scan of the original programs (coarse bands only); the 14 styles with COMBINE (MIX / PICK ONE / WIDEN)
- ☑ Pattern generator (density, accent, ties, Euclidean; per-pattern choice P1 to P4; no silent pattern; any time signature)
- ☑ Processor action: one undo step, glide, the loaded preset stays loaded
- ☑ Settings (per user) and tests

**0.37.0 Panel and toolbar**
- ☑ RANDOMIZER panel (modules, quick choices, patterns, CHANGE TYPES, REACH, AMOUNT, styles, COMBINE, DENSITY / ACCENT / TIES, seed, USE LAST)
- ☑ RND split button (button randomizes, arrow opens the panel)
- ☑ Help paragraph, tutorial section 11, README, screenshot flag
- ☑ Per-option explanations as tooltips plus a note (not a line beside each option)

**0.38.0 GENERATE BANK**
- ☑ Name prefix with numbers (`Prefix-01`, three digits from 100, 48-character limit)
- ☑ 1 to 128 presets, seeds `start + i`, start seed box
- ☑ New bank (numbered if taken) or an existing bank (numbering continues, never overwrites)
- ☑ Metadata: category from the STYLE, tags, author, description with the seed
- ☑ Form in the side panel, remembered prefix and count, opens the browser on the bank
- ☑ Help, tutorial, README, tests

**0.39.0 Mutate**
- ☑ Two generated banks of 127 presets in `generated/` (Essentials and Explorations), made with the Randomizer and checked by rendering; useful as Mutate's first library
- ☑ UI (4.1): RANDOMIZE | MUTATE switch, DIVERGENCE, per-module trigger and lock (module tree), SOURCE, METHOD, MUT toolbar label; docs and tests done
- ☑ Mutate engine: MODULE SWAP, CROSSOVER (random partner or a chosen one), PATTERN MUTATION (4); the processor action `mutate` with sources by scope and style, one undo step and the glide
- ☑ Sources limited to the current bank or the library, and to the chosen styles (in the processor action)

**0.40.0 Mutate in GENERATE BANK and LEARN FROM MY LIBRARY**
- ☑ Mutate in GENERATE BANK: the batch makes each preset with `mutate` from sources gathered once (bank or library, styles); the button is enabled in MUTATE mode
- ☑ LEARN FROM MY LIBRARY: per-category profiles from the user's presets (10th to 90th percentile, at least 8 presets), button and note in OPTIONS, used by RND and GENERATE BANK

**Animate (design agreed, section 6)**
- ☑ Design decided: macros, then the morph pad, then the animator
- ☑ 0.41.0 Macros: eight, assignments with signed amounts, the macro strip, DEFAULT MACROS (in the strip's right-click menu), host parameters, saved in presets and sessions, undo (built; pluginval 47 passed, 0 failed)
- ☑ 0.42.0 MORPH panel (XY pad, four snapshots, dice and store buttons, morph switches, puck parameters p382/p383, saved in presets; built, pluginval 47/0)
- ☑ 0.43.0 Animator (12 paths, SYNC, Follow / Retrigger / Freeze, locked to the bar; animator on / off is p384; settings saved in presets; built, pluginval 47/0)
- ☑ 0.43.1 The knobs show no number (hover the name for the value); a third generated bank, UltraGate Motion
- ☑ 0.44.0 Animator shape: size, stretch, rotate, move, start point and flip of the path (always inside the pad), EDIT SHAPE handles on the pad, LOCK SHAPE; saved in presets; built, pluginval 47/0

**Later**
- ☐ Tune the Randomizer ranges by listening
- ☐ Hands-on DAW pass
- ☐ JUCE licence decision
- ☐ 1.0

Reference: Native Instruments Massive XL (the Mutator, the Randomizer, the Morpher and the Animator). It makes synthesizer sounds, so only
the principles carry over.

## 1. Goals and rules

- Make **original presets** quickly: explore variations of a sound, keep the good ones, and fill a bank (the user's own banks, shared as
  files; see PLAN_timing.md section 3). Nothing is taken from the original plug-in's factory programs.
- Randomizer: keep the module *types*, change their *values*. Mutate: swap whole modules (and patterns) with ones from other presets in the
  library. Animate: movement over time, through macros, a morph pad and an animator (section 6).
- Every action is **one undo step**, never clicks (it uses the existing glide when SMOOTH PROGRAM CHANGES is on), shows the preset as
  modified (*), and never touches the host's transport, the Standalone clock, the settings or which preset is loaded.
- Results must be **usable**: no silent result, no runaway feedback, no jump in level. Values come from musical ranges, not from 0..1.
- **Reproducible**: every result has a seed; the same seed, locks and amount on the same starting sound give the same result, on every machine.
- No network, no download. All locks and options are per-user settings (`settings.xml`), like the rest of the panel settings.
- Builds only on "build"; the usual tests, docs, CHANGELOG and version bump come with each phase.

## 2. Modules and locks

A **module** is a group of parameters (ids from `ParameterSpec.h`). A module that is *locked* is left exactly as it is.

| Module | Parameters | Randomized by default |
|---|---|---|
| GATE | attack, decay, shuffle (p042, p043, p044) | yes |
| PATTERN | the steps and ties of the patterns, inside the pattern's current length. Each of the four patterns has its own lock (1 to 4), so any combination can be randomized; by default only the selected pattern | yes (the selected pattern) |
| PATTERN MODE | p047 (Selected, 1>2, 3>4, 1>4) and p049 to match; MIDI switching (p048) is never changed | yes |
| ROUTING | p046 | **locked** |
| TIMING | the step size and feel (p113, p114); the length mode, length and bar fit stay | **locked** (it is the structure; the pattern is then randomized inside the new layout) |
| LEVELS | gate gain (p045), channel gains (p077, p107) | **locked** |
| per channel: DELAY | time, feedback, level (and, with types, sync, multiplier, on/off) | yes |
| per channel: FILTER | cutoff, resonance, LFO depth (and, with types, type, on/off) | yes |
| per channel: MOD | rate, depth, width (and, with types, type, on/off) | yes |
| per channel: EQ | bass, mid, treble, drive (and, with types, on/off) | yes |
| per channel: CHANNEL | pan, LFO to pan, LFO rate and mode | yes |

**Types** (the filter and mod type, delay sync and its multiplier, the effect on/off switches, the LFO sync mode) are one global switch,
**CHANGE TYPES** (off by default, as in Massive: the types stay). With it off, only values change.

Quick scopes: ALL, PATTERN ONLY, EFFECTS ONLY, SOUND ONLY (everything except the pattern). Each is just a preset of the locks.

## 3. Randomizer (0.36.0 and 0.37.0)

### 3.1 Engine (`Randomizer.h/.cpp`, no UI, fully testable)

- Input: the 374 values (`PresetValues`), the pattern layout (`PatternLayout`: how many steps, the beats of the signature), the options
  (module mask, CHANGE TYPES, AMOUNT, pattern options, seed). Output: new values; only parameters of included modules differ.
- **RNG**: a small portable generator (xoshiro/splitmix over 64 bits) and our own mapping to [0, 1); no `std::uniform_*_distribution`
  (its results differ between standard libraries), so a seed means the same on every machine and build.
- **AMOUNT** (0 to 100 %): continuous values move from the current value towards a fresh one by that amount (100 % = fresh, 0 % = unchanged); a
  choice (type, sync, multiplier) changes with that probability. Default 100 %.
- **Ranges**: a profile (3.1a) gives each parameter a band and a shape. The default **TYPICAL** reach uses the bands of the reference scan
  below; **WIDE** reach widens every band by 80 % of its width on each side (and moves the chances 30 % towards 50 %), up to the safety caps
  (feedback 0.7, resonance 0.8, drive 0.2, decay 0.9). The first-draft wide bands (decay up to 0.9, delay time free 0.05 to 0.6, mod rate
  0.05 to 0.8, ...) are what this comes to for the Classic profile, roughly.
- **Safety rules**: at least one step on in a randomized pattern; the pattern is only written inside its length (steps past it are left);
  with CHANGE TYPES on, at least one effect stays on in each channel that had one; feedback and resonance are capped; levels are locked
  unless the user unlocks them (and then stay within 0.4 to 0.8).
- **Pattern generator**: options DENSITY (0 to 100 %, or AUTO = random 25 to 65 %), ACCENT (steps on the beats of the *current time
  signature* are likelier: the beat is `denominator`-based, the same grouping the grid's beat lines use), TIES (chance that a step is tied,
  0 to 40 %), and EUCLIDEAN (k pulses spread over the pattern's n steps with a random rotation, instead of chance). Which patterns are randomized is
set by the four pattern locks (P1 to P4 in the panel, next to the PATTERN toggle); each randomized pattern gets its own random draw.

### 3.1a Styles (categories) and profiles

The preset metadata has 14 categories (Gates, Delay, Filter, Modulation, Chains, Drums, Bass, Synths, Guitars, Keys, Vocals, FX, Random, Other).
**STYLE** lets you choose none, one or several of them, for the Randomizer, Mutate and GENERATE BANK:

- **Randomizer and generate**: the result is shaped by the profile(s) of the chosen categories. With one category its profile applies. With
  **several**, they are combined as references according to **COMBINE**:
  - **MIX** (the default): for every parameter (and for the pattern's density and tie chance, the effect on-chances and the chain chance) one of the
    chosen profiles is drawn, so a result takes traits from each, for example the pattern of Drums with the filter of Bass. The draw comes from the
    result's seed.
  - **PICK ONE**: each result uses one whole profile, chosen by its seed; a batch then shows the variety of all of them.
  - **WIDEN**: the band of each parameter spans all the chosen profiles (from the lowest to the highest bound).
  A generated preset has a single category in its metadata (the format has one field): the first one you chose, or in PICK ONE the one used; the tags
  carry all the chosen categories. With no style chosen the **Classic** profile applies and the category is kept (or "Random" for a generated preset).
- **Mutate** (section 4): presets that carry **any** of the chosen categories are used as sources (the union). This is metadata only and needs no profile.
- A **profile** is a small table: for each parameter a band and a shape, plus the pattern's density and tie chance, how often each effect is on,
  and how often the pattern chain is used (all as chances for the Randomizer; ignored by Mutate). It lives in one place in the code.
- **Where they come from**: written by hand, from what each category is for (Gates: short decay, denser patterns, little effect; Delay: more
  feedback and level; Filter: wider cutoff and resonance; Modulation: more depth and rate; Chains: the pattern modes; Drums, Bass, Synths, Guitars:
  the reference bands below, with the differences described there; Keys, Vocals, FX, Random, Other: Classic, widened for Random and FX).
- **LEARN FROM MY LIBRARY** (optional, per category): builds the profile from the user's own presets that carry the category, from the library's cached
  values (no new files). It needs at least 8 presets in the category and falls back to the built-in one when it has fewer.
- **Reference scan of 128 sample programs** (done once, locally, on a set that is not part of the repository; nothing from it is shipped or
  stored per preset, and no program is reproduced). Only coarse aggregate bands are kept (10th to 90th percentile, rounded to 0.05), as a starting
  point for the hand-written table. The 128 programs are named after instruments (Drums 53, Synth 52, Guitar 11, Bass 6, Organ 3, Cello, Rhodes
  and Vocals 1 each), not after what an effect does, so only Drums, Synths, Guitars and Bass have enough of them, and they differ from each
  other only a little. Together (the 10th to 90th percentile):

| Parameter | Band | | Parameter | Band |
|---|---|---|---|---|
| attack | 0 to 0.1 | | filter cutoff | 0.15 to 0.7 |
| decay | 0.2 to 0.45 | | filter resonance | 0 to 0.75 |
| shuffle | 0 to 0.2 (about 75 % use some) | | filter LFO depth | 0 to 0.3 |
| steps on in 16 | 5 to 11 (about half) | | mod depth | 0.15 to 0.7 |
| ties in 16 | 0 to 2 | | EQ bass / mid / treble | 0 to 0.5 / 0.3 to 0.5 / 0.5 to 0.6 |
| delay feedback | 0.2 to 0.6 | | drive | 0 to 0.1 |
| delay level | 0.15 to 0.5 | | pattern chain in use | about 70 % |

  Effect on-chances: delay about 100 %, filter about 80 %, mod about 85 %, EQ about 55 %. By family, in words: Drums have fewer steps (4 to 10),
  Synths a few more steps and ties, Guitars more mod depth and bass, Bass fewer effects (mod and EQ mostly off), almost no shuffle or ties, and the
  pan near the middle. The wide ranges of my first draft (decay up to 0.9, drive up to 0.35) are therefore WIDE reach only.

### 3.2 Processor action

- `UltraGateAudioProcessor::randomize (options)` captures the values, runs the engine, applies the result through the same path as a preset
  load (`applyParameterValues` without changing the active preset, then `smoothingRequested`) and records **one** `UndoHistory` step named
  "Randomize" (or "Randomize pattern", "Randomize effects" for a quick scope). A preset that is loaded stays loaded (it just shows `*`).
- Works while playing (the glide), in the Standalone and in a host, and with the audio stopped.
- The seed used is returned and shown in the status line ("Randomized, seed 482913").

### 3.3 Settings (per user)

`Settings::Randomizer`: the locked modules (a bitmask, with one bit for each of the four patterns), CHANGE TYPES, AMOUNT, REACH (typical or wide), the chosen
STYLE categories and COMBINE, LEARN FROM MY LIBRARY, pattern options (density, accent, ties, euclidean), and the last prefix and count of GENERATE BANK.
Written to `settings.xml` only when not the default.

### 3.4 UI (0.37.0)

- A **RANDOMIZER** side panel like SETTINGS (520 px): the modules as toggle buttons laid out like the page (GATE, PATTERN with P1 to P4, PATTERN MODE, then
  CHANNEL 1 and CHANNEL 2 with DELAY, FILTER, MOD, EQ, CHANNEL; lit = included, dim = locked), the quick scopes, CHANGE TYPES, AMOUNT, REACH
  (TYPICAL / WIDE), STYLE (the 14 categories as small toggles, any number lit; none lit = Classic) with COMBINE (MIX / PICK ONE / WIDEN, shown when more
  than one is lit), the
  pattern options, a seed box (empty = a new seed every time, a number = repeat), and a big **RANDOMIZE** button. A short one-line
  explanation beside each option, as in SETTINGS.
- A small **RND** split button in the toolbar (like UNDO and REDO): the button runs RANDOMIZE with the saved options, its arrow opens the panel. The toolbar has a fixed
  width (598 px, a FlexBox): check that it fits, otherwise the buttons give up a few pixels.
- Keyboard and screen reader: every control reachable and named; the result is announced through the status line; Escape closes the panel.
- The pattern strips, the grid and the knobs just follow the parameters (no extra work).

### 3.5 Batch generation (0.38.0)

**GENERATE BANK...** in the panel (an in-panel form, not modal): a **name prefix**, how many (1 to 128, the host sees 128 programs), the target bank
(a new bank, or an existing one), the same options, locks and STYLE, and a starting seed. It makes N variations of the *current* sound (each with its own
seed: seed + i) and writes them as presets through the library:

- **Names**: prefix, a dash and a number: `Rubber-01`, `Rubber-02`, ... The number has two digits, or three when 100 or more are made, so the
  list sorts in order. The prefix is cleaned like any preset name and shortened so that the whole name stays within 48 characters. The default
  prefix is the bank name. Into an existing bank the numbering **continues** after the highest `Prefix-NN` already there; a name that is taken
  is never overwritten (the next free number is used).
- **Metadata**: the category of the chosen STYLE (the starting sound's category if none), tags "Generated" plus the style and the starting sound's,
  the author from SETTINGS, and a description "Generated by the Randomizer, seed N, amount A %" so that any preset can be made again.
- A new bank uses a numbered name if its name is taken; the form ends by opening the browser on the bank. The loaded sound is not changed.

### 3.6 Tests

Fixed seeds give fixed results (golden values, so a change of the engine is noticed); locked modules are bit-identical; only included modules
differ; AMOUNT 0 changes nothing and 100 % changes everything included; ranges and safety rules hold over thousands of seeds; the pattern stays
inside its length for 3/4, 7/8, 5/4, triplets and FREE lengths; one undo step restores exactly; the action does not change the active
preset, the settings, the clock or the time signature; a legacy preset is converted first (it plays as it did) and then randomized; batch
makes N distinct valid presets that load, and never overwrites; the names are `Prefix-01` to `Prefix-NN` (three digits from 100), fit 48
characters, and continue after the highest number in an existing bank; the STYLE sets the metadata category; each style's profile keeps
its values inside its bands (TYPICAL) over thousands of seeds; with several styles MIX takes every value from one of the chosen profiles, PICK ONE
keeps a result inside one whole profile and WIDEN spans them; Mutate with a STYLE only uses presets of those categories (any of them).

## 4. Mutate (0.39.0)

Needs at least two presets in the library (it says so otherwise). The same modules, locks, undo, glide, seed and batch as the Randomizer; the
engine takes the library's cached values (`PresetLibrary::scan`, already converted to the new format, so legacy presets work).

- **MODULE SWAP**: each included module is, with probability STRENGTH, replaced by the same module of a random *other* preset (type switches
  come with it, so a filter type can change here, as in Massive's Mutator). With the module locked it stays.
- **CROSSOVER**: choose a partner preset (or a random one); every included module comes from this sound or the partner.
- **PATTERN MUTATION**: flip a few steps, rotate, shift, double or halve the density, or take another preset's pattern; STRENGTH sets how much.
- Sources can be limited to the current bank, or the whole library, and to the chosen STYLE categories (only presets that carry one of them are
  used, 3.1a); with fewer than two such presets it says so. Legacy presets are allowed (converted).
- The more presets in the library, the more varied the results (the same note as Massive's Mutator).

### 4.1 UI (decided, after reading NI's Massive XL "Side pane" guide)

Massive XL's Mutate view: a Mutate / Randomize switch, one DIVERGENCE slider, a big "All" button, and for every module a trigger button (changes only that
module) with a lock (excluded from "All"); every change is an undo step; Mutate All is also in the header. What we take from it:

- **One panel, a RANDOMIZE | MUTATE switch at the top** (the RANDOMIZER panel is renamed; the mode is saved per user). Both modes share the module grid,
  STYLE with COMBINE, SEED, USE LAST and GENERATE BANK. AMOUNT is called **DIVERGENCE** in MUTATE mode. MUTATE adds SOURCE (THIS BANK or WHOLE LIBRARY),
  LEARN FROM MY LIBRARY sits beside STYLE, and PATTERN MUTATION replaces the pattern generator's chance sliders.
- **Every module has a trigger and a lock** (like Massive). The trigger changes just that module at once (one undo step, in the current mode); the lock
  keeps it out of the big button, RND, GENERATE BANK and the quick choices. This replaces "lit = included": the saved module bitmask keeps its meaning
  (a bit set = not locked), so existing settings carry over. Routing, timing and levels start locked, as now.
- **Toolbar:** RND follows the mode and reads **MUT** in MUTATE mode (no extra width in the 598 px toolbar). Its arrow still opens the panel.
- **GENERATE BANK** uses the current mode (a batch of mutations when MUTATE is on).
- **Too few presets:** with fewer than two usable sources, MUTATE says so and does nothing (the status line and the panel explain what to add).
- Screenshots of Massive XL's Mutate and Randomize panes (they are the same layout) were reviewed; the panel below follows them.

**Final panel design (agreed):**
- **Top:** a RANDOMIZE | MUTATE switch; one slider (AMOUNT in RANDOMIZE, DIVERGENCE in MUTATE; continuous); the big **ALL** button (RANDOMIZE ALL / MUTATE ALL), which keeps locked modules; the SEED box with USE LAST.
- **Two tabs, MODULES and OPTIONS.** MODULES is three columns: GATE (Envelope, Mode, Routing, Timing, Levels) over PATTERN (1 to 4); CHANNEL 1 (Delay, Filter, Mod, EQ, LFO); CHANNEL 2 (the same).
  Each group has a lock (all / none / mixed) above a square icon that triggers the whole group, then a tree of slots. Each slot has a numbered circle that triggers that one
  module, its **current state** as text (for example "1/2", "Band-pass", "Phaser", "9 steps", "off") and a small lock.
- **Triggers always run, even on a locked module** (a click is explicit); locks only guard ALL, the toolbar's RND / MUT and GENERATE BANK. Routing, Timing and Levels start locked.
- **Patterns:** each of the four has a trigger and a lock; **FOLLOW SELECTED** (on by default, in OPTIONS) limits ALL to the selected pattern.
- **OPTIONS:** STYLE with COMBINE, REACH, CHANGE TYPES, DENSITY, ACCENT, TIES, EUCLIDEAN, LEARN FROM MY LIBRARY and, in MUTATE, SOURCE (THIS BANK / WHOLE LIBRARY) and METHOD (SWAP / CROSSOVER).
- **Under the tree:** a result line ("Mutated Ch1 Filter, Ch2 Delay from 3 presets, seed 482913"). GENERATE BANK... is at the bottom of both tabs.
- **Toolbar:** RND follows the mode and reads MUT in MUTATE mode.

## 5. Order and versions

| Version | Content |
|---|---|
| 0.36.0 | Randomizer engine, processor action with undo and glide, settings, tests (DONE) |
| 0.37.0 | RANDOMIZER panel, toolbar RND button, docs and screenshots (DONE) |
| 0.38.0 | GENERATE BANK (DONE) |
| 0.39.0 | Mutate (engine, the RANDOMIZE / MUTATE panel) (DONE) |
| 0.40.0 | Mutate in GENERATE BANK, and LEARN FROM MY LIBRARY (DONE) |
| 0.41.0 | Macros: eight macros with assignments, the macro strip, DEFAULT MACROS, saved in presets (section 6.1) (DONE) |
| 0.42.0 | The MORPH panel: the XY pad, four snapshots, dice, morph switches (section 6.2) (DONE) |
| 0.43.0 | The animator: 12 paths, speed and sync, Follow / Retrigger / Freeze, locked to the bar (section 6.3) (DONE) |
| 0.44.0 | The animator's shape: size, stretch, rotate, move, start, flip, EDIT SHAPE and LOCK SHAPE (DONE) |

## 6. Animate: macros, the morph pad and the animator (design agreed)

Massive XL's Morpher blends four stored macro snapshots with an XY puck, and its Animator moves the puck along a path. In Massive the morph does not
touch the sound directly: it moves **macros**, and the macros drive the controls. UltraGate follows that, in three layers that each work on their own. This
design comes from the user's screenshots of Massive XL and a questionnaire; it is a design for a gate effect, not a copy of a synthesizer.

### 6.1 Macros (0.41.0)

- **Eight macros**, each a knob with a name (double-click to rename; the defaults are the names of the default set) and a value 0 to 1. Eight is enough for a gate;
  all eight can be morphed and animated.
- **One macro drives many controls, one control has one macro.** Every assignment has its own **signed amount** (the direction is the sign) and is a
  *modulation on top of the stored value*: `effective = clamp (stored + amount * macro)`. A macro at 0 leaves the sound exactly as stored, so a preset
  without macros, and a macro that was just assigned, change nothing you hear. When you assign, the default amount sweeps from the stored value to the far end
  of the control's travel. Controls with a type or a switch (filter type, effect on / off, delay sync) are not assignable; the pattern is not assignable.
- **Assigning:** click the macro and then the control, or right-click a control and choose *Assign to macro N* (and *Remove*, and *Set range*). Drag and drop
  can follow. An assigned control shows the macro's **number** as a badge and a **ring** for its range, and its live value as a marker next to the stored
  one. Hovering a macro highlights everything it drives.
- **Where it works:** the knobs keep their stored values (so presets, undo and host automation of the controls stay as they are); the macro is applied on the audio side
  to the value the DSP reads, with the existing glide. The stored value, not the effective one, is what is saved in the preset's parameters.
- **Where they live:** a slim **macro strip on the main window** (eight small dials with their names, 32 px). The transport row already used the space under the chains, so the page is **34 px taller** (the transport
  row now sits level with the meters' top row); the strip is under the chains, so it moves with the second row of steps. The MORPH panel (0.42.0) will hold the same macros beside the pad. The strip is for turning and assigning.
- **Host parameters:** macros 1 to 8 are host-automatable parameters (`p374` to `p381`; this adds 8 to the 374, so `kNumParams` is 382).
- **Saved with the preset:** the names, the assignments (control, amount) and the macro values. **Built as:** an optional `"macros"` block in the preset file (the macro values are parameters in `params`, a macro at 0 is not written), and the
  preset format version stays 2: an older preset plays as before, and an older UltraGate ignores the block. A session keeps the layer as a property.
- **DEFAULT MACROS** (in the right-click menu of a macro, with Clear all macros, not a button of its own): assigns a sensible set of eight (Decay, Shuffle, Ch1 Cutoff, Ch1 Resonance, Ch1 Delay level, Ch1 Delay feedback, Ch2 Delay level and Gain) to the current sound, replacing the layer.
  Nothing is assigned automatically.
- **Mutate, Randomize and GENERATE BANK change the values under the macros, never the routing:** a macro's assignments, names and snapshots belong to the preset's macro layer, not
  to a module. Mutate never takes a donor's macros, only its parameter values.
- Not in this first version: pitch bend, mod wheel and aftertouch as sources (later, if wanted); several macros on one control.

### 6.2 The morph pad (0.42.0)

- A square **XY pad** with four **corners**, each holding a **snapshot** of the eight macro values. The **puck** blends them: a macro's value is the mix of the four corner
  values weighted by the puck's closeness to each corner (the bilinear weights `(1-x)(1-y)`, `x(1-y)`, `(1-x)y` and `xy`). A click or a drag places the puck.
- Each corner has a **dice** (draws eight random macro values and stores them as that snapshot; it never changes the controls' stored values) and a **store** button
  (stores the current macro values in that corner).
- Each macro has a **morph switch** (the target icon): off, the puck no longer moves that macro, so it stays where you set it.
- The pattern is not morphed. Puck X and Y are host-automatable parameters. Snapshots, the puck position and the morph switches are saved with the preset.
- It lives in a **MORPH panel** (opened from a MORPH button at the right end of the macro strip, because the toolbar is full; 620 px wide) with the pad (about 280 px square), the macro dials with their morph switches under it, and the
  animator beside it once that exists.
- **Built:** the pad also has keys (arrows, Shift for fine, 1 to 4), a power button (the whole morph on / off; the first dice, store or drag switches it on), ALL ON / ALL OFF and CLEAR SNAPSHOTS. A macro the puck drives shows the blend on its dial
  (disabled) in the panel and the strip. Puck X / Y are `p382` / `p383`. Snapshot values are quantised to four decimals so a saved preset is not seen as modified.

### 6.3 The animator (0.43.0)

- **ANIMATOR** moves the puck by itself: on / off, **12 paths** (square, circle, triangle, line, wave, multi-wave, figure-eight, Lissajous curves, roses) drawn over the pad with
  a trail, a **direction** (reverse) switch, a **speed** slider with **SYNC** (the length of a trip is a number of bars of the current time signature, or free in Hz) and
  three playback modes.
- **Playback modes:** **FOLLOW** runs continuously; **RETRIGGER** restarts the path when the **pattern changes or the transport starts**; **FREEZE** holds the puck where it is until you unfreeze it.
- **Built:** the paths are, in order, Square, Circle, Triangle, Diagonal, Wave, Multi-wave, Figure eight, Lissajous 3:2, Lissajous 3:4 and Roses of 3, 4 and 5 petals (`animator::pointAt`, all closed and inside the pad). Trip lengths with SYNC are 1/4, 1/2, 1, 2, 4, 8, 16 and 32 bars; free is 0.02 to 5 Hz.
  **FOLLOW** is `bars / trip` while the host plays (a pure function of the position) and a clock that carries on from there while it is stopped; **RETRIGGER** measures from the bar position where the pattern (the sequencer's live pattern) changed or the transport started; **FREEZE** holds the phase and FOLLOW goes straight to where the movement is.
  A free (Hz) trip counts seconds and is never locked. While the animator is on the pad and the keys are inert, and switching it on switches the morph on first (its own undo step). Animator on / off is `p384`; the rest is `AnimatorSettings` in the macro layer.
- **Locked to the bar:** when the host plays, the puck's place on the path is calculated from the host's bar position (so a loop, a jump or an offline render always gives the same result, the way
  the step sequence already follows the host); when the host is stopped it runs free so the movement can be heard while editing. In the Standalone the plug-in's own transport counts as the host.
- While the animator is on it overrides the automated or dragged puck position. Animator on / off, puck X and puck Y are host parameters. The animator settings (path, speed, sync, mode, direction)
  are saved with each preset (and, since 0.44.0, the shape of the path and its lock).

### 6.4 Still open for later

- Pitch bend, mod wheel and aftertouch as macro sources; several macros on one control; drag and drop assignment.
- Whether a macro can ever drive the pattern select (decided: no for now).
- Reusing a movement across presets (decided: saved with each preset; a named, reusable movement can be added).
- Drawing your own path, and automating the shape (size, rotation, place) from the host: the shape is saved with the preset but is not a host parameter (decided, 0.44.0: settings only).
- Varying the shapes of the paths in the generated Motion bank.

The reference screenshots and the questionnaire answers were in the conversation of 2026-11-25; the decisions are written here.

## 7. Risks and notes

- Writing about 40 parameters at once goes through `setValueNotifyingHost` like a preset load (no gesture per parameter), which is what hosts
  already see on a program change; it must stay inside one undo step and one glide.
- Randomizing a pattern in AUTO changes nothing in the length (the layout comes from the signature); in FREE it stays inside the chosen length.
- A very different sound with the glide off (SMOOTH PROGRAM CHANGES off) can click; the panel says so, and the toolbar dice follows the setting.
- Ranges are taste: they will need listening and one or two adjustments, so they are in one table and not scattered.
- Legacy presets: randomizing one converts it in memory and then SAVE rules apply (it never overwrites a legacy file; SAVE AS "(new format)").
