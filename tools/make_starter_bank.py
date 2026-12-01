#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-or-later
# Copyright (C) 2026 Jared Mathes
"""Generates Tests/fixtures/Starter.ugbank: ten randomised presets in the ORIGINAL preset format (version 1, 113 parameters).

The smoke tests install this bank as their library, and it doubles as the test of reading presets of the original format. The
plug-in itself only ships a single Init preset (resources/banks/Starter.ugbank, written by hand in the new format).

The presets are built from themed templates with random step patterns and effect settings, using a fixed seed, so
running this again produces the same file (preset ids are derived from the names).

    python tools/make_starter_bank.py            # writes Tests/fixtures/Starter.ugbank
"""
import json
import pathlib
import random
import uuid

NUM_PARAMS = 113
CREATED = "2026-11-23T00:00:00Z"
NAMESPACE = uuid.UUID("5b0f6d52-2d6a-4c3f-9a53-7e5f0a1c9d11")

SYNC_FACTORS = [0.25, 0.375, 0.5, 0.75]    # x1, x1.5 (dotted), x2, x3
CYCLE_CODES = [0.25, 0.5, 0.75, 1.0]       # delay time (1/4 .. 1 beat) and LFO rate (1 .. 8 bars)
FILTER_TYPES = [0.25, 0.5, 0.75]           # low-pass, high-pass, band-pass
MOD_TYPES = [0.25, 0.5, 0.75]              # chorus, flanger, phaser


def mask_from(steps):
    return sum(1 << i for i, on in enumerate(steps) if on)


def pattern(rng, density, tie_chance=0.0, downbeat=True):
    steps = [rng.random() < density for _ in range(16)]
    if downbeat:
        steps[0] = True
    ties = [on and rng.random() < tie_chance for on in steps]
    return steps, ties


def chain(rng, c, **o):
    """Parameter block of one effect channel (offsets 0..21), randomised within musical ranges."""
    free = o.get("free_delay", False)
    return {
        0: rng.choice(SYNC_FACTORS),
        1: 1.0 if free else 0.0,
        2: rng.uniform(0.1, 0.5) if free else rng.choice(CYCLE_CODES),
        3: o.get("feedback", rng.uniform(0.1, 0.45)),
        4: o.get("delay_level", rng.uniform(0.1, 0.45)),
        5: o.get("filter_type", rng.choice(FILTER_TYPES)),
        6: o.get("cutoff", rng.uniform(0.1, 0.9)),
        7: o.get("reso", rng.uniform(0.0, 0.4)),
        8: o.get("filter_lfo", rng.uniform(0.0, 0.35)),
        9: o.get("mod_type", rng.choice(MOD_TYPES)),
        10: rng.uniform(0.05, 0.6),
        11: o.get("mod_depth", rng.uniform(0.1, 0.6)),
        12: rng.uniform(0.3, 0.9),
        13: rng.uniform(0.38, 0.62),
        14: rng.uniform(0.38, 0.62),
        15: rng.uniform(0.38, 0.62),
        16: o.get("drive", rng.uniform(0.0, 0.2)),
        17: rng.uniform(0.5, 0.7),
        18: o.get("pan", rng.uniform(0.15, 0.4) if c == 0 else rng.uniform(0.6, 0.85)),
        19: o.get("lfo_pan", rng.uniform(0.0, 0.4)),
        20: 0.0,
        21: rng.choice(CYCLE_CODES),
    }


def build(rng, spec):
    """One preset's 113 values from a template: spec holds the gate settings and per-feature overrides."""
    v = [0.0] * NUM_PARAMS

    patterns = []
    for p in range(4):
        d = spec.get("density", 0.5) + (0.0 if p == 0 else rng.uniform(-0.15, 0.15))
        patterns.append(pattern(rng, min(0.95, max(0.1, d)), spec.get("ties", 0.0)))

    live_steps, live_ties = patterns[0]
    for n in range(16):
        v[1 + n] = 1.0 if live_steps[n] else 0.0
        v[17 + n] = 1.0 if live_ties[n] else 0.0
    for p, (steps, ties) in enumerate(patterns):
        v[33 + p] = mask_from(steps) / 100000.0
        v[37 + p] = mask_from(ties) / 100000.0

    v[41] = 0.1                                            # active pattern 1
    v[42] = spec.get("attack", 0.0)
    v[43] = spec.get("decay", 0.3)
    v[44] = spec.get("shuffle", 0.0)
    v[45] = spec.get("gain", rng.uniform(0.65, 0.85))
    v[46] = 0.0                                            # routing: normal
    v[47] = spec.get("pattern_mode", 0.0)
    v[48] = 0.0                                            # MIDI pattern switching off
    v[49] = 0.0 if spec.get("pattern_mode", 0.0) > 0 else 1.0   # auto switching only for chain modes
    v[54] = 1.0 if spec.get("double_speed", False) else 0.0

    for c, base, on_base in ((0, 60, 50), (1, 90, 55)):
        fx = spec.get("fx", {}).get(c, {})
        for fx_index, key in enumerate(("delay", "filter", "mod", "eq")):
            v[on_base + fx_index] = 1.0 if fx.get(key, rng.random() < 0.5) else 0.0
        for offset, value in chain(rng, c, **spec.get("chain", {}).get(c, {})).items():
            v[base + offset] = value

    return {f"p{i:03d}": round(min(1.0, max(0.0, value)), 6) for i, value in enumerate(v)}


RANDOM = "random"

TEMPLATES = [
    ("Tight Chop", "Gates", ["Gate", "Tight", "Staccato"], "Short, hard-edged steps.",
     dict(density=0.55, attack=0.0, decay=0.12, fx={0: {"delay": True, "filter": False}, 1: {"delay": False}})),
    ("Smooth Pulse", "Gates", ["Gate", "Smooth"], "Slow attack and long decay: steps run into each other.",
     dict(density=0.6, attack=0.5, decay=0.75, ties=0.15)),
    ("Swing Stutter", "Gates", ["Gate", "Swing", "Double Speed"], "Shuffled steps at double speed.",
     dict(density=0.5, attack=0.05, decay=0.25, shuffle=0.55, double_speed=True)),
    ("Echo Gate", "Delay", ["Delay", "Echo"], "Both channels delay the gated signal.",
     dict(density=0.4, decay=0.3,
          fx={0: {"delay": True}, 1: {"delay": True}},
          chain={0: dict(feedback=0.5, delay_level=0.45), 1: dict(feedback=0.4, delay_level=0.4)})),
    ("Filter Sweep", "Filter", ["Filter", "Movement"], "Band-pass with a moving cutoff.",
     dict(density=0.5, decay=0.35,
          fx={0: {"filter": True}, 1: {"filter": True}},
          chain={0: dict(filter_type=0.75, cutoff=0.3, reso=0.35, filter_lfo=0.3),
                 1: dict(filter_type=0.25, cutoff=0.6, reso=0.25, filter_lfo=0.25)})),
    ("Wide Phaser", "Modulation", ["Phaser", "Wide"], "Phaser on both channels, panned apart.",
     dict(density=0.45, decay=0.5,
          fx={0: {"mod": True}, 1: {"mod": True}},
          chain={0: dict(mod_type=0.75, mod_depth=0.55, pan=0.15, lfo_pan=0.4),
                 1: dict(mod_type=0.75, mod_depth=0.5, pan=0.85, lfo_pan=0.4)})),
    ("Pattern Chain", "Chains", ["Patterns", "Chain"], "Four patterns that follow each other, one per bar.",
     dict(density=0.5, decay=0.3, pattern_mode=0.75)),
    ("Sparse Hits", "Gates", ["Gate", "Sparse"], "A few accents with room for the delay.",
     dict(density=0.22, decay=0.4, fx={0: {"delay": True}, 1: {"delay": True}},
          chain={0: dict(feedback=0.45), 1: dict(feedback=0.35)})),
    ("Random 01", "Random", ["Random"], "Randomised.", RANDOM),
    ("Random 02", "Random", ["Random"], "Randomised.", RANDOM),
]


def main():
    rng = random.Random(20261123)
    presets = []

    for name, category, tags, description, spec in TEMPLATES:
        if spec == RANDOM:
            spec = dict(attack=rng.uniform(0.0, 0.5), decay=rng.uniform(0.1, 0.8),
                        shuffle=rng.choice([0.0, 0.0, rng.uniform(0.2, 0.6)]),
                        double_speed=rng.random() < 0.3, ties=rng.choice([0.0, 0.1]),
                        density=rng.uniform(0.3, 0.65))

        presets.append({
            "id": str(uuid.uuid5(NAMESPACE, name)),
            "name": name,
            "metadata": {
                "author": "UltraGate",
                "category": category,
                "tags": tags,
                "description": description + " Placeholder preset for development.",
                "createdAt": CREATED,
                "modifiedAt": CREATED,
            },
            "params": build(rng, spec),
        })

    bank = {
        "format": "ultragate-bank",
        "version": 1,
        "bankMetadata": {
            "name": "Starter",
            "author": "UltraGate",
            "description": "Randomised placeholder presets to work with during development.",
            "createdAt": CREATED,
            "revision": 1,
        },
        "presets": presets,
    }

    out = pathlib.Path(__file__).resolve().parent.parent / "Tests" / "fixtures" / "Starter.ugbank"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(bank, indent=2) + "\n", encoding="utf-8")
    print(f"wrote {out} ({len(presets)} presets)")


if __name__ == "__main__":
    main()
