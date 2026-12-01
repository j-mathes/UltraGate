// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "Macros.h"
#include "ParamControls.h"

namespace ug
{
/** The macro strip (PLAN_generators.md 6.1): eight small dials, one for each macro, in a row on the main page. A dial is the macro's value (a parameter, so a host can automate
    it); beside it are the macro's name and how many controls it drives.

    Click the name to assign: the macro is then "armed" and the next clicks on knobs of the page assign them to it (or take them away, when they already have it); click it again or
    press Escape to stop. Double-click the name (or F2 on it) to rename it. Right-click for a menu: assign, rename, reset the value, remove what the macro drives, and for all of them
    the default set and clearing. The strip keeps no state of its own: the layer and the armed macro are the editor's, and `refresh` brings the strip up to date. */
class MacroStrip : public juce::Component
{
public:
    static constexpr int kWidth = 782, kHeight = 32;

    struct Actions
    {
        std::function<MacroLayer()> getLayer;                        // names and assignments, for the text
        std::function<int()> getAssigning;                           // the macro being assigned (0 to 7), or -1
        std::function<void (int)> toggleAssign;                      // arms the macro, or stops when it is armed
        std::function<void (int, const juce::String&)> rename;       // a new name (the default name or empty: back to the default)
        std::function<void (int)> clearMacro;                        // takes away everything the macro drives
        std::function<void()> defaultMacros, clearAll, showHelp;
        std::function<void (int)> hover;                             // the pointer is over this macro (0 to 7), or left it (-1): the controls it drives are highlighted
        std::function<void (const juce::String&)> status;            // the footer's status line while a dial is dragged (empty when it is let go)
        std::function<float (int)> getMacroValue;                    // what a macro is now (the morph's blend where it drives it), 0 to 1
        std::function<bool (int)> isMorphed;                         // the morph drives this macro: its dial shows the value and does not move it
        std::function<void()> toggleMorphPanel;                      // the MORPH button
        std::function<bool()> isMorphPanelOpen;
    };

    MacroStrip (juce::AudioProcessorValueTreeState& state, Actions actions);

    /** Brings the names, the counts and the armed macro up to date (only repaints what changed). */
    void refresh();

    void resized() override;
    void paint (juce::Graphics&) override;

    // for tests
    juce::Slider& getDial (int macro);
    juce::String getNameText (int macro) const;
    juce::String getCountText (int macro) const;
    bool isArmed (int macro) const;
    void clickName (int macro);
    void beginRename (int macro);
    void commitRename (int macro, const juce::String& text);
    bool isRenaming (int macro) const;
    StateButton& getMorphButton() noexcept { return morphButton; }
    bool isDialShowingMorph (int macro) const;

private:
    class Slot;

    Actions actions;
    juce::OwnedArray<Slot> slots;
    StateButton morphButton;
};
} // namespace ug
