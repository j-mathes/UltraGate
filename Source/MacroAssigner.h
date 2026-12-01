// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ParamControls.h"

class UltraGateAudioProcessor;

namespace ug
{
/** Assigning controls to macros from the main page: arming a macro and clicking knobs, and the macro items of a knob's right-click menu (assign, range, remove).
    It tells the editor what it did through the footer callbacks and when the marks on the knobs need redrawing. Message thread only. */
class MacroAssigner
{
public:
    struct Host
    {
        /** A message for the footer that clears itself after a moment. */
        std::function<void (const juce::String& text)> flash;
        /** A message for the footer that stays until it is replaced (the armed macro's instructions). */
        std::function<void (const juce::String& text)> hold;
        /** Clears the footer message. */
        std::function<void()> clear;
        /** The macro strip and the marks on the knobs are out of date. */
        std::function<void()> refresh;
    };

    /** `owner` is the editor's component: the range call-out only touches the processor while it is alive. */
    MacroAssigner (UltraGateAudioProcessor& processor, juce::Component& owner, Host host);

    /** The macro that is armed, or -1. */
    int armed() const noexcept { return assigning; }

    /** Arms a macro: the next clicks on knobs assign them to it (or take them away). Arming the armed macro, or another click on its name, stops. */
    void toggle (int macro);

    /** Escape: stops assigning. True if it was. */
    bool stop();

    /** A click on a knob while a macro is armed (see LabeledKnob::onAssignClick): assigns it, or takes it away if the armed macro already drives it. */
    bool click (LabeledKnob& knob);

    /** The macro items of a knob's right-click menu: assign to a macro, the range, remove. */
    void addMenuItems (juce::PopupMenu& menu, LabeledKnob& knob);

private:
    /** The range of a control's macro: a slider in a call-out. The sound follows it while it is dragged, and the whole drag is one undo step. */
    void showRangeEditor (int param, LabeledKnob& knob);

    UltraGateAudioProcessor& proc;
    juce::Component& owner;
    Host host;
    int assigning = -1;
};
} // namespace ug
