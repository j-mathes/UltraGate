// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ug::theme
{
// The palette is a process-wide setting (see applyPalette). Widgets read these at paint time or when they are created.
inline juce::Colour background    { 0xff1a1d24 };
inline juce::Colour card          { 0xff242832 };
inline juce::Colour cardBorder    { 0xff323846 };
inline juce::Colour cyan          { 0xff00d4ff };   // channel 1 (and the gate knobs and the meters)
inline juce::Colour amber         { 0xffffb020 };   // channel 2 (and the meters' warning zone)
inline juce::Colour accent        { 0xff3ddc84 };   // everything global: lit buttons, the toolbar, panels, the step grid, the help
inline juce::Colour accentSoft    { 0xffc9f27a };   // the pale partner of the accent: ties, bar lines, headings, favourites
inline juce::Colour notice        { 0xffff8a5c };   // something needs a look (the timing strip's badge, the LEGACY tag, a preset past the host's list)
inline juce::Colour macro         { 0xffb48cff };   // the macros: their dials, badges and ranges
inline juce::Colour loudnessTarget { 0xffb07cff };   // the loudness target of the meters (the line and the band round it)
inline juce::Colour textPrimary   { 0xffffffff };
inline juce::Colour textSecondary { 0xffc4c9d4 };
inline juce::Colour textDim       { 0xff7d8596 };
inline juce::Colour cellOff       { 0xff2b303c };
inline juce::Colour cellOffBorder { 0xff3b4252 };
inline juce::Colour danger        { 0xffff5a5f };

inline bool highContrastActive = false;
inline bool isHighContrast() noexcept { return highContrastActive; }

/** Switches between the standard dark palette and a high-contrast one (pure black background, brighter borders
    and secondary text). Message thread only. Existing widgets must be rebuilt or repainted to pick it up. */
inline void applyPalette (bool highContrast)
{
    highContrastActive = highContrast;

    if (highContrast)
    {
        background    = juce::Colour (0xff000000);
        card          = juce::Colour (0xff0d1017);
        cardBorder    = juce::Colour (0xff9aa3b5);
        cyan          = juce::Colour (0xff1ee6ff);
        amber         = juce::Colour (0xffffc83d);
        accent        = juce::Colour (0xff5cffa0);
        accentSoft    = juce::Colour (0xffdcff8a);
        notice        = juce::Colour (0xffffa07a);
        macro         = juce::Colour (0xffc9a8ff);
        loudnessTarget = juce::Colour (0xffc9a8ff);
        textPrimary   = juce::Colour (0xffffffff);
        textSecondary = juce::Colour (0xffffffff);
        textDim       = juce::Colour (0xffc2c9d6);
        cellOff       = juce::Colour (0xff161a23);
        cellOffBorder = juce::Colour (0xff8892a6);
        danger        = juce::Colour (0xffff7a7f);
    }
    else
    {
        background    = juce::Colour (0xff1a1d24);
        card          = juce::Colour (0xff242832);
        cardBorder    = juce::Colour (0xff323846);
        cyan          = juce::Colour (0xff00d4ff);
        amber         = juce::Colour (0xffffb020);
        accent        = juce::Colour (0xff3ddc84);
        accentSoft    = juce::Colour (0xffc9f27a);
        notice        = juce::Colour (0xffff8a5c);
        macro         = juce::Colour (0xffb48cff);
        loudnessTarget = juce::Colour (0xffb07cff);
        textPrimary   = juce::Colour (0xffffffff);
        textSecondary = juce::Colour (0xffc4c9d4);
        textDim       = juce::Colour (0xff7d8596);
        cellOff       = juce::Colour (0xff2b303c);
        cellOffBorder = juce::Colour (0xff3b4252);
        danger        = juce::Colour (0xffff5a5f);
    }
}
}

/** Dark studio theme with vector dials, rounded panel cards and pill buttons. */
class UltraGateLookAndFeel : public juce::LookAndFeel_V4
{
public:
    UltraGateLookAndFeel();

    /** Re-reads the current ug::theme palette into the standard JUCE colour ids. */
    void applyColours();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPosProportional,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    /** Tooltips fill their whole window with the background colour. The stock tooltip draws rounded corners on an
        opaque window, which leaves the corner pixels unpainted (they showed up white). */
    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                           juce::Rectangle<int> parentArea) override;

    /** The Standalone window's title bar: the stock minimise and close buttons are dark red and yellow on a dark bar and are hard to see.
        These are light symbols on a raised button, and the bar follows the theme. */
    juce::Button* createDocumentWindowButton (int buttonType) override;
    void drawDocumentWindowTitleBar (juce::DocumentWindow&, juce::Graphics&, int w, int h, int titleSpaceX, int titleSpaceW,
                                     const juce::Image* icon, bool drawTitleTextOnLeft) override;

    // Reusable vector drawing helpers -------------------------------------------------------------
    static juce::Font uiFont (float height, bool bold = false);

    // The text styles that come back everywhere: what a field holds, a hint or message under it, a label, and a small caption.
    static juce::Font bodyFont()    { return uiFont (12.0f); }
    static juce::Font noteFont()    { return uiFont (11.0f); }
    static juce::Font labelFont()   { return uiFont (11.0f, true); }
    static juce::Font captionFont() { return uiFont (10.0f, true); }

    /** Rounded panel card (#242832, border #323846) with an optional title. */
    static void drawCard (juce::Graphics&, juce::Rectangle<float> bounds, const juce::String& title = {},
                          juce::Colour accent = ug::theme::accent);

    /** Rounded pill button; `lit` fills it with the accent colour. */
    static void drawPill (juce::Graphics&, juce::Rectangle<float> bounds, bool lit, bool hover, bool down,
                          bool enabled, juce::Colour accent, const juce::String& text, float fontHeight);
};
