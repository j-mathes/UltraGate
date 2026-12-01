#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (C) 2026 Jared Mathes
"""Makes an UltraGate bank (new format, 0.31 and later) from a readable description.

    python tools/make_bank.py tools/example_bank.json --out banks            # banks/Example.ugbank (import it in the plug-in)
    python tools/make_bank.py tools/example_bank.json --out banks --folder   # banks/Example/ with one .ugpreset per preset
    python tools/make_bank.py tools/example_bank.json --out Tests/fixtures   # (what the smoke test reads)

A bank is shared as one `.ugbank` file (BANKS > Import presets or a bank... in the plug-in) or as a folder of `.ugpreset` files that is
copied into %APPDATA%\\UltraGate\\Presets (BANKS > Open the presets folder, then Rescan). Either way the plug-in makes its own ids for imported
presets; the ids written here only have to stay the same when you build the same bank again, and are made from the bank and preset names.

The description is a JSON file:

{
  "bank":    { "name": "Example", "author": "You", "description": "What this bank is for", "revision": 1 },
  "presets": [ { ... see below ... } ]
}

A preset (only "name" is needed; everything left out keeps the plug-in's default, except the four patterns, which are always written out
and are empty unless you give them):

  "name": "Waltz Chop",  "category": "Gates",  "tags": ["Waltz", "3/4"],  "description": "...",  "author": "..."
  "gate":    { "attack": 0.0, "decay": 0.3, "shuffle": 0.0, "gain": 0.8,
               "routing": "normal" | "passthru" | "bypass",
               "pattern_mode": "selected" | "1>2" | "3>4" | "1>4",
               "midi_switching": false, "auto_switching": true }
  "timing":  { "step": "1/4" | "1/8" | "1/16" | "1/32" | "1/64",  "feel": "straight" | "triplet" | "dotted",
               "length": "auto" | 1..32,  "bar_fit": "whole" | "shorten" }
  "active_pattern": 1,
  "patterns": { "1": { "steps": "x..x..x. x..x..x.", "ties": "........ ........" }, "2": { ... }, ... }
  "channels": [ { ... channel 1 ... }, { ... channel 2 ... } ]       # either may be left out
  "params": { "p045": 0.8 }                                           # raw parameters by id (0 to 1), applied last

Patterns: "x" is on, "." is off; spaces and "|" are ignored (use them to group beats). A string may be up to 32 characters; what is not
written is off. Steps past the pattern's length are stored but not played. "length": "auto" fits as many steps as the bar allows (16 at 1/16
in 4/4, 12 in 3/4, 14 in 7/8, at most 32); a number is a FREE length. In AUTO the pattern follows the host's bar, in FREE it repeats every that
many steps.

A channel:
  "delay":  { "on": true, "sync": true, "time": "1/4" | "1/2" | "3/4" | "1"   (when sync is true; a number 0..1 when it is false),
              "multiplier": "x1" | "x1.5" | "x2" | "x3",  "feedback": 0..1,  "level": 0..1 }
  "filter": { "on": true, "type": "lp" | "hp" | "bp",  "cutoff": 0..1,  "reso": 0..1,  "lfo": 0..1 }
  "mod":    { "on": true, "type": "chorus" | "flanger" | "phaser",  "rate": 0..1,  "depth": 0..1,  "width": 0..1 }
  "eq":     { "on": true, "bass": 0..1,  "mid": 0..1,  "treble": 0..1,  "drive": 0..1 }       # 0.5 is flat for bass, mid and treble
  "gain": 0..1,  "pan": 0..1,  "lfo_pan": 0..1,
  "lfo":    { "sync": true, "rate": "1 bar" | "2 bars" | "4 bars" | "8 bars"  (when sync is true; a number 0..1 when it is false) }

Numbers are the knob positions from 0 (fully left) to 1 (fully right). A mistake in a name or a value stops the script with a message
instead of writing a preset that means something else.
"""
import argparse
import datetime
import json
import pathlib
import re
import sys
import uuid

NUM_PARAMS = 374                  # p000..p373 (0.31 and later)
MAX_STEPS = 32
FIRST_CELL = 118                  # pattern 1, step 1
PATTERN_BLOCK = 2 * MAX_STEPS     # steps 1..32, then ties 1..32
MAX_NAME = 48
NAMESPACE = uuid.UUID("5b0f6d52-2d6a-4c3f-9a53-7e5f0a1c9d11")
CATEGORIES = ["Gates", "Delay", "Filter", "Modulation", "Chains", "Drums", "Bass", "Synths",
              "Guitars", "Keys", "Vocals", "FX", "Random", "Other"]

STEP_SIZES = {"1/4": 0.0, "1/8": 0.25, "1/16": 0.5, "1/32": 0.75, "1/64": 1.0}
FEELS = {"straight": 0.0, "triplet": 0.5, "dotted": 1.0}
ROUTING = {"normal": 0.25, "passthru": 0.5, "bypass": 0.75}
PATTERN_MODES = {"selected": 0.0, "1>2": 0.25, "3>4": 0.5, "1>4": 0.75}
DELAY_TIMES = {"1/4": 0.25, "1/2": 0.5, "3/4": 0.75, "1": 1.0}
DELAY_MULTIPLIERS = {"x1": 0.25, "x1.5": 0.375, "x2": 0.5, "x3": 0.75}
FILTER_TYPES = {"lp": 0.25, "hp": 0.5, "bp": 0.75}
MOD_TYPES = {"chorus": 0.25, "flanger": 0.5, "phaser": 0.75}
LFO_BARS = {"1 bar": 0.25, "2 bars": 0.5, "4 bars": 0.75, "8 bars": 1.0}

# parameter ids of the first channel; the second is 30 higher
CHAIN_BASE = (60, 90)
FX_ON_BASE = (50, 55)             # delay, filter, mod, eq
GATE = {"attack": 42, "decay": 43, "shuffle": 44, "gain": 45}


class SpecError(Exception):
    pass


def number(value, where):
    if isinstance(value, bool) or not isinstance(value, (int, float)) or not 0.0 <= value <= 1.0:
        raise SpecError(f"{where}: expected a number from 0 to 1, got {value!r}")
    return float(value)


def choice(value, table, where):
    if not isinstance(value, str) or value not in table:
        raise SpecError(f"{where}: expected one of {', '.join(table)}, got {value!r}")
    return table[value]


def check_keys(block, allowed, where):
    if not isinstance(block, dict):
        raise SpecError(f"{where}: expected an object")
    for key in block:
        if key not in allowed:
            raise SpecError(f"{where}: unknown key {key!r} (allowed: {', '.join(sorted(allowed))})")


def on_off(value, where):
    if not isinstance(value, bool):
        raise SpecError(f"{where}: expected true or false, got {value!r}")
    return 1.0 if value else 0.0


def pattern_bits(text, where):
    if not isinstance(text, str):
        raise SpecError(f"{where}: expected a string of x and .")
    cells = [c for c in text if c not in " |"]
    if len(cells) > MAX_STEPS:
        raise SpecError(f"{where}: {len(cells)} cells, at most {MAX_STEPS}")
    for c in cells:
        if c not in "x.":
            raise SpecError(f"{where}: {c!r} is not x or .")
    return [c == "x" for c in cells] + [False] * (MAX_STEPS - len(cells))


def param_id(index):
    return f"p{index:03d}"


def channel_params(spec, c, where):
    out = {}
    check_keys(spec, {"delay", "filter", "mod", "eq", "gain", "pan", "lfo_pan", "lfo"}, where)
    base = CHAIN_BASE[c]

    def block(name, allowed):
        b = spec.get(name)
        if b is not None:
            check_keys(b, allowed | {"on"}, f"{where}.{name}")
            if "on" in b:
                out[FX_ON_BASE[c] + ("delay", "filter", "mod", "eq").index(name)] = on_off(b["on"], f"{where}.{name}.on")
        return b or {}

    d = block("delay", {"sync", "time", "multiplier", "feedback", "level"})
    synced = d.get("sync", True)
    if "sync" in d:
        out[base + 1] = 0.0 if on_off(d["sync"], f"{where}.delay.sync") == 1.0 else 1.0       # 0 = tempo-synced, 1 = free
    if "time" in d:
        out[base + 2] = choice(d["time"], DELAY_TIMES, f"{where}.delay.time") if synced else number(d["time"], f"{where}.delay.time")
    if "multiplier" in d:
        out[base + 0] = choice(d["multiplier"], DELAY_MULTIPLIERS, f"{where}.delay.multiplier")
    if "feedback" in d:
        out[base + 3] = number(d["feedback"], f"{where}.delay.feedback")
    if "level" in d:
        out[base + 4] = number(d["level"], f"{where}.delay.level")

    f = block("filter", {"type", "cutoff", "reso", "lfo"})
    for key, offset in (("cutoff", 6), ("reso", 7), ("lfo", 8)):
        if key in f:
            out[base + offset] = number(f[key], f"{where}.filter.{key}")
    if "type" in f:
        out[base + 5] = choice(f["type"], FILTER_TYPES, f"{where}.filter.type")

    m = block("mod", {"type", "rate", "depth", "width"})
    for key, offset in (("rate", 10), ("depth", 11), ("width", 12)):
        if key in m:
            out[base + offset] = number(m[key], f"{where}.mod.{key}")
    if "type" in m:
        out[base + 9] = choice(m["type"], MOD_TYPES, f"{where}.mod.type")

    e = block("eq", {"bass", "mid", "treble", "drive"})
    for key, offset in (("bass", 13), ("mid", 14), ("treble", 15), ("drive", 16)):
        if key in e:
            out[base + offset] = number(e[key], f"{where}.eq.{key}")

    for key, offset in (("gain", 17), ("pan", 18), ("lfo_pan", 19)):
        if key in spec:
            out[base + offset] = number(spec[key], f"{where}.{key}")

    lfo = spec.get("lfo")
    if lfo is not None:
        check_keys(lfo, {"sync", "rate"}, f"{where}.lfo")
        lfo_sync = lfo.get("sync", True)
        if "sync" in lfo:
            out[base + 20] = 0.0 if on_off(lfo["sync"], f"{where}.lfo.sync") == 1.0 else 1.0
        if "rate" in lfo:
            out[base + 21] = choice(lfo["rate"], LFO_BARS, f"{where}.lfo.rate") if lfo_sync else number(lfo["rate"], f"{where}.lfo.rate")

    return out


def build_params(preset, where):
    check_keys(preset, {"name", "category", "tags", "description", "author", "gate", "timing", "active_pattern", "patterns", "channels", "params"}, where)
    values = {}

    gate = preset.get("gate", {})
    check_keys(gate, {"attack", "decay", "shuffle", "gain", "routing", "pattern_mode", "midi_switching", "auto_switching"}, f"{where}.gate")
    for key, index in GATE.items():
        if key in gate:
            values[index] = number(gate[key], f"{where}.gate.{key}")
    if "routing" in gate:
        values[46] = choice(gate["routing"], ROUTING, f"{where}.gate.routing")
    if "pattern_mode" in gate:
        values[47] = choice(gate["pattern_mode"], PATTERN_MODES, f"{where}.gate.pattern_mode")
    if "midi_switching" in gate:
        values[48] = on_off(gate["midi_switching"], f"{where}.gate.midi_switching")
    if "auto_switching" in gate:
        values[49] = 0.0 if on_off(gate["auto_switching"], f"{where}.gate.auto_switching") == 1.0 else 1.0   # p049 is "disable auto switching"

    timing = preset.get("timing", {})
    check_keys(timing, {"step", "feel", "length", "bar_fit"}, f"{where}.timing")
    if "step" in timing:
        values[113] = choice(timing["step"], STEP_SIZES, f"{where}.timing.step")
    if "feel" in timing:
        values[114] = choice(timing["feel"], FEELS, f"{where}.timing.feel")
    if "length" in timing:
        length = timing["length"]
        if length == "auto":
            values[115] = 0.0
        elif isinstance(length, int) and not isinstance(length, bool) and 1 <= length <= MAX_STEPS:
            values[115] = 1.0
            values[116] = (length - 1) / (MAX_STEPS - 1)
        else:
            raise SpecError(f"{where}.timing.length: expected \"auto\" or a whole number from 1 to {MAX_STEPS}, got {length!r}")
    if "bar_fit" in timing:
        values[117] = choice(timing["bar_fit"], {"whole": 0.0, "shorten": 1.0}, f"{where}.timing.bar_fit")

    active = preset.get("active_pattern", 1)
    if active not in (1, 2, 3, 4) or isinstance(active, bool):
        raise SpecError(f"{where}.active_pattern: expected 1 to 4, got {active!r}")
    values[41] = active / 10.0

    patterns = preset.get("patterns", {})
    check_keys(patterns, {"1", "2", "3", "4"}, f"{where}.patterns")
    for p in range(1, 5):
        pattern = patterns.get(str(p), {})
        check_keys(pattern, {"steps", "ties"}, f"{where}.patterns.{p}")
        steps = pattern_bits(pattern.get("steps", ""), f"{where}.patterns.{p}.steps")
        ties = pattern_bits(pattern.get("ties", ""), f"{where}.patterns.{p}.ties")
        for n in range(MAX_STEPS):
            values[FIRST_CELL + (p - 1) * PATTERN_BLOCK + n] = 1.0 if steps[n] else 0.0
            values[FIRST_CELL + (p - 1) * PATTERN_BLOCK + MAX_STEPS + n] = 1.0 if ties[n] else 0.0

    channels = preset.get("channels", [])
    if not isinstance(channels, list) or len(channels) > 2:
        raise SpecError(f"{where}.channels: expected a list of at most two channels")
    for c, channel in enumerate(channels):
        values.update(channel_params(channel, c, f"{where}.channels[{c}]"))

    for key, value in preset.get("params", {}).items():
        match = re.fullmatch(r"p(\d{3})", key)
        if not match or int(match.group(1)) >= NUM_PARAMS:
            raise SpecError(f"{where}.params: {key!r} is not a parameter id (p000 to p{NUM_PARAMS - 1:03d})")
        values[int(match.group(1))] = number(value, f"{where}.params.{key}")

    return {param_id(i): round(v, 6) for i, v in sorted(values.items())}


def clean_name(name, where):
    if not isinstance(name, str) or not name.strip():
        raise SpecError(f"{where}: a name is needed")
    cleaned = "".join(c for c in name if c not in '\\/:*?"<>|' and ord(c) >= 32).strip().rstrip(". ")
    if not cleaned or len(cleaned) > MAX_NAME:
        raise SpecError(f"{where}: the name {name!r} must be 1 to {MAX_NAME} characters (without \\ / : * ? \" < > |)")
    if cleaned.split(".")[0].upper() in {"CON", "PRN", "AUX", "NUL"} | {f"COM{i}" for i in range(1, 10)} | {f"LPT{i}" for i in range(1, 10)}:
        raise SpecError(f"{where}: {name!r} is a reserved Windows name")
    return cleaned


def build_preset(bank_name, preset, index, created):
    where = f"presets[{index}]"
    name = clean_name(preset.get("name"), f"{where}.name")
    category = preset.get("category", "Gates")
    if category not in CATEGORIES:
        raise SpecError(f"{where}.category: {category!r} is not one of {', '.join(CATEGORIES)}")
    tags = preset.get("tags", [])
    if not isinstance(tags, list) or not all(isinstance(t, str) for t in tags):
        raise SpecError(f"{where}.tags: expected a list of strings")

    return {
        "id": str(uuid.uuid5(NAMESPACE, f"{bank_name}/{name}")),
        "name": name,
        "metadata": {
            "author": preset.get("author", ""),
            "category": category,
            "tags": tags,
            "description": preset.get("description", ""),
            "createdAt": created,
            "modifiedAt": created,
        },
        "params": build_params(preset, where),
    }


def build_bank(spec, created):
    check_keys(spec, {"bank", "presets"}, "the file")
    info = spec.get("bank", {})
    check_keys(info, {"name", "author", "description", "revision"}, "bank")
    name = clean_name(info.get("name"), "bank.name")
    presets = spec.get("presets")
    if not isinstance(presets, list) or not presets:
        raise SpecError("presets: a list with at least one preset is needed")

    built = [build_preset(name, p, i, created) for i, p in enumerate(presets)]
    names = [p["name"].lower() for p in built]
    for n in set(names):
        if names.count(n) > 1:
            raise SpecError(f"two presets are called {n!r}")

    return name, info, built


def write_json(path, data):
    path.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description="Makes an UltraGate bank from a description (see the top of this file).")
    parser.add_argument("spec", type=pathlib.Path, help="the JSON description")
    parser.add_argument("--out", type=pathlib.Path, default=pathlib.Path("."), help="where to write (default: the current folder)")
    parser.add_argument("--folder", action="store_true", help="write a folder of .ugpreset files (with bank.json) instead of one .ugbank file")
    parser.add_argument("--created", help="the creation time to write, e.g. 2026-11-24T00:00:00Z (default: now; give one to get identical files)")
    args = parser.parse_args()

    created = args.created or datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")

    try:
        spec = json.loads(args.spec.read_text(encoding="utf-8"))
        name, info, presets = build_bank(spec, created)
    except (OSError, json.JSONDecodeError, SpecError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1

    meta = {
        "author": info.get("author", ""),
        "description": info.get("description", ""),
        "createdAt": created,
        "revision": int(info.get("revision", 1)),
    }
    args.out.mkdir(parents=True, exist_ok=True)

    if args.folder:
        folder = args.out / name
        folder.mkdir(parents=True, exist_ok=True)
        for preset in presets:
            write_json(folder / f"{preset['name']}.ugpreset",
                       {"format": "ultragate-preset", "version": 2, "formatVersion": 2, **preset})
        write_json(folder / "bank.json", {"format": "ultragate-bank-info", "version": 1, "bankMetadata": meta,
                                          "order": [p["name"] for p in presets]})
        print(f"wrote {folder} ({len(presets)} presets)")
    else:
        file = args.out / f"{name}.ugbank"
        write_json(file, {"format": "ultragate-bank", "version": 2, "formatVersion": 2,
                          "bankMetadata": {"name": name, **meta}, "presets": presets})
        print(f"wrote {file} ({len(presets)} presets)")

    return 0


if __name__ == "__main__":
    sys.exit(main())
