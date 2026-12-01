// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <juce_graphics/juce_graphics.h>

namespace ug::layout
{
/** Where everything on the main page goes, in the 802 x 654 design coordinates (the editor scales them to the window). With a second
    row of steps the page is kSecondRowExtra taller (see the gate band below).

    The page is a stack of bands (toolbar, controls, gate, two effect chains, transport, footer). A chain is a row of five cards
    (Delay, Filter, Mod, EQ, Channel) that both chains share; each card has named slots in its own coordinates, relative to
    the card's top-left corner. To add a control to a card, give it a slot here; to add a card or a chain, add a column or a
    band. The widgets, the cards and the captions all take their position from this file, and nothing else on the page has a
    coordinate of its own. A smoke test checks that the slots stay inside their cards and do not overlap. */

using Rect = juce::Rectangle<int>;

/** A horizontal band of the page. */
struct Band
{
    int y, height;
};

/** A column of cards. The columns are the same for both chains. */
struct Column
{
    int x, width;
};

// ---------------------------------------------------------------------------
// Toolbar (its buttons are laid out by a FlexBox in the editor) and footer
// ---------------------------------------------------------------------------
inline constexpr int kToolbarY       = 4;
inline constexpr int kToolbarHeight  = 36;                       // the bar behind the toolbar buttons
inline constexpr int kToolbarWidth   = 598;
inline constexpr int kPresetButtonWidth = 174;                   // "Bank / Preset *"

inline constexpr int kLogoX          = 612;
inline Rect logoWordUltra()      { return { 650, 6, 84, 34 }; }
inline Rect logoWordGate()       { return { 734, 6, 60, 34 }; }

inline constexpr int kMacroBandHeight = 34;                       // the macro strip, between the second chain and the transport row
inline constexpr Band kMacroBand     { 578, 32 };
inline Rect macroStrip()             { return { 10, kMacroBand.y, 782, kMacroBand.height }; }
inline constexpr Band kTransport     { 581 + kMacroBandHeight, 20 };                                        // the Standalone transport, or the host's tempo and signature: level with the meter's top row (LEVEL)
inline Rect transportBar()           { return { 10, kTransport.y, 360, kTransport.height }; }
inline constexpr Band kFooter        { 601 + kMacroBandHeight, 16 };
inline Rect footerVersion()          { return { 10, kFooter.y, 118, kFooter.height }; }
inline Rect footerUnlicensedVersion() { return { 10, kFooter.y, 380, kFooter.height }; }                   // the version and the "UNLICENSED" note
inline Rect footerStatus()           { return { 130, kFooter.y, 302, kFooter.height }; }                   // between the version and the meters
inline juce::Point<int> footerMeters() { return { 436, kFooter.y - 17 }; }                                 // two rows of 16 px, clear of the window's resize corner
inline Rect footerLicenseNotice()    { return { 400, kFooter.y, 392, kFooter.height }; }

// The side panels slide in below the toolbar and above the footer.
inline constexpr int kPanelTop       = kToolbarY + kToolbarHeight + 4;
inline constexpr int kPanelBottom    = 576;
inline constexpr int kPresetsPanelWidth  = 520;
inline constexpr int kSettingsPanelWidth = 620;   // wide enough for the meters on their tab
inline constexpr int kRandomizerPanelWidth = 620;

// ---------------------------------------------------------------------------
// The bands of the main page
// ---------------------------------------------------------------------------
inline constexpr Band kControlsBand  { 56, 26 };                 // pattern, mode, route, speed, auto and MIDI buttons
inline constexpr Band kGateBand      { 84, 102 };                // gate knobs, the step grid (one row), the timing strip and the pattern strips
inline constexpr Band kChainBands[2] { { 188, 190 }, { 386, 190 } };

// ---------------------------------------------------------------------------
// Controls band
// ---------------------------------------------------------------------------
inline Rect patternCaption()     { return { 4, 62, 48, 14 }; }
inline Rect patternButton (int n) { return { 54 + 46 * (n - 1), 61, 40, 20 }; }   // n = 1..4
inline Rect modeCaption()        { return { 272, 62, 42, 14 }; }
inline Rect modeButton()         { return { 318, 59, 84, 22 }; }
inline Rect routeCaption()       { return { 406, 62, 48, 14 }; }
inline Rect routeButton()        { return { 458, 59, 84, 22 }; }
inline Rect autoButton()         { return { 649, 56, 56, 24 }; }
inline Rect midiButton()         { return { 722, 56, 74, 24 }; }

// ---------------------------------------------------------------------------
// Gate band: a card of four knobs and a card with the step grid
//
// Everything on this page is given for a pattern of up to 16 steps (one row of the grid). A pattern of more steps has a second row: the
// gate band grows by `extra` (kSecondRowExtra), everything under it (the chains, the transport row, the footer, the bottom of the side
// panels) moves down by that much and the window is that much taller. The functions below take `extra` (0 or kSecondRowExtra) for the
// parts of the gate band that change with it.
// ---------------------------------------------------------------------------
inline constexpr int kSecondRowExtra = 26;

inline Rect gateKnobCard (int extra = 0)   { return { 6, kGateBand.y, 106, kGateBand.height + extra }; }
inline Rect stepCard (int extra = 0)       { return { 114, kGateBand.y, 682, kGateBand.height + extra }; }
inline Rect gateKnob (int col, int row, int extra = 0)   { return { 8 + 50 * col, 88 + 48 * row + extra / 2, 52, 48 }; }   // col, row = 0..1; centred in a taller card
inline juce::Point<int> stepGridOrigin()       { return { 117, 92 }; }
inline Rect timingStrip (int extra = 0)        { return { 117, 164 + extra, 375, 20 }; }                           // the collapsed timing strip, under the grid
inline juce::Point<int> patternStripsOrigin (int extra = 0)  { return { 496, 166 + extra }; }

// ---------------------------------------------------------------------------
// The timing panel: the strip opened. It floats over the bottom of the gate card and the top of channel 1, so it adds nothing to the window
// ---------------------------------------------------------------------------
inline Rect timingPanel (int extra = 0)        { return { 6, 164 + extra, 790, 148 }; }

// ---------------------------------------------------------------------------
// Effect chains: five columns of cards
// ---------------------------------------------------------------------------
inline constexpr int kFxColumnCount = 5;
inline constexpr Column kFxColumns[kFxColumnCount] = { { 16, 144 }, { 172, 144 }, { 329, 144 }, { 484, 144 }, { 640, 156 } };

enum FxColumn : int { delayColumn = 0, filterColumn, modColumn, eqColumn, channelColumn };

/** The card of a column in a chain (0 or 1). */
inline Rect fxCard (int chain, int column)
{
    const auto& c = kFxColumns[column];
    const auto& b = kChainBands[chain];
    return { c.x, b.y, c.width, b.height };
}

/** Slots inside a card, relative to its top-left corner. Delay, Filter and Mod cards share the header and a row of three
    knobs; Delay adds four buttons, Filter and Mod a column of three type buttons. */
namespace slot
{
    inline Rect header()               { return { 6, 6, 132, 24 }; }
    inline Rect knobOfThree (int i)    { return { 6 + 44 * i, 36, 44, 58 }; }          // i = 0..2

    inline Rect syncButton()           { return { 6, 100, 62, 22 }; }
    inline Rect timeButton()           { return { 74, 100, 64, 22 }; }
    inline Rect doubleButton()         { return { 6, 130, 62, 26 }; }
    inline Rect dotButton()            { return { 74, 130, 64, 26 }; }

    inline Rect typeButton (int k)     { return { 38, 102 + 26 * k, 68, 22 }; }        // k = 0..2

    inline Rect eqKnob (int col, int row)      { return { 10 + 68 * col, 36 + 64 * row, 56, 58 }; }

    inline Rect channelKnob (int col, int row) { return { 14 + 72 * col, 30 + 62 * row, 56, 58 }; }
    inline Rect lfoSyncButton()        { return { 12, 158, 62, 22 }; }
    inline Rect lfoLengthButton()      { return { 82, 158, 62, 22 }; }
}

/** The same slot on the page: `slot` moved to the card's position. */
inline Rect inCard (int chain, int column, const Rect& slotRect)
{
    return slotRect.translated (fxCard (chain, column).getX(), fxCard (chain, column).getY());
}
} // namespace ug::layout
