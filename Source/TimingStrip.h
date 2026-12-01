// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ParamControls.h"
#include "PluginProcessor.h"
#include "TimingAttention.h"

namespace ug
{
/** The timing strip under the step grid, and the panel it opens.

    Collapsed it is one slim line: a summary chip ("7/8 . 128.0 BPM . 1/16 . AUTO 14 steps"), where the transport is (bar and step) and a
    toggle. Expanded it is a panel that floats over the top of channel 1 and does not change the size of the window: the length (AUTO or
    FREE), the step size and feel, what to do with the end of a bar that is not a whole number of steps, and where the timing comes from.
    Whether it is open is remembered per user (it starts collapsed); an attention (see TimingAttention) also opens it, but only for as long
    as it is needed.

    Attention: when something about the timing needs the user's eye (a host signature change that changes the length, a bar that needs
    more steps than the pattern can have or is not a whole number of steps, a converted preset, a host that sends no signature) the
    strip gets an amber outline and a "!" badge with a one-line reason, and opens. The open panel has a message bar with GOT IT, an
    amber glow on the controls it is about and a "(was N)" hint on the length. GOT IT, or collapsing the panel, acknowledges it. A loop
    or a jump of the host position is only a brief note on the strip. The outline is thick and the badge always there, so the high-contrast
    theme does not rely on the colour. Escape closes the panel; it covers nothing but its own area.

    Every change goes through UltraGateAudioProcessor::changePatternTiming, so it is one undo step and the steps keep their rhythm. */
class TimingStrip : public juce::Component
{
public:
    static constexpr int kHeaderHeight = 20;

    /** `canAutoExpand` says whether the panel may open by itself now (not while a side panel or an overlay is open). */
    TimingStrip (UltraGateAudioProcessor& processor, std::function<bool()> canAutoExpand = {});

    /** Called from the editor's 100 ms timer: reads the timing, updates the attention, and brings the widgets up to date. */
    void refresh();

    bool isExpanded() const noexcept        { return userExpanded || attentionExpanded; }

    /** How much taller the page is than its design for one row of steps (0, or layout::kSecondRowExtra): the strip moves with the grid. */
    void setExtra (int extraHeight);
    /** Opens or closes the panel as the user's choice (remembered). Closing it acknowledges any attention. */
    void setExpanded (bool open);
    /** Escape, outside click handling: closes the panel if it is open. Returns true if it was. */
    bool closeIfOpen();

    /** The summary chip, e.g. "7/8 . 128.0 BPM . 1/16 . AUTO 14 steps". */
    juce::String summaryText() const;
    /** What the strip says about the current attention (a loop or a jump included), empty if nothing. */
    juce::String noteText() const;

    const TimingAttention& getAttention() const noexcept { return attention; }
    bool isShowingAttention() const noexcept   { return attention.hasAttention() || attention.jumpNoted(); }

    /** The widgets, for tests. */
    StateButton& getToggleButton() noexcept          { return toggleButton; }
    StateButton& getGotItButton() noexcept           { return gotItButton; }
    StateButton& getAutoButton() noexcept            { return autoButton; }
    StateButton& getFreeButton() noexcept            { return freeButton; }
    StateButton& getSizeButton (int index) noexcept  { return sizeButtons[static_cast<size_t> (index)]; }
    StateButton& getFeelButton (int index) noexcept  { return feelButtons[static_cast<size_t> (index)]; }
    StateButton& getFitButton (int index) noexcept   { return fitButtons[static_cast<size_t> (index)]; }
    StateButton& getLengthMinusButton() noexcept     { return lengthMinus; }
    StateButton& getLengthPlusButton() noexcept      { return lengthPlus; }
    const juce::Label& getMessageLabel() const noexcept { return messageLabel; }

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    bool hitTest (int x, int y) override;

private:
    TimingSnapshot snapshot() const;
    void applyExpanded();
    void change (const UltraGateAudioProcessor::TimingChange&);
    void showLengthMenu();
    void setUpButtons();
    juce::Rectangle<int> stripArea() const;   // the slim line, in the component's coordinates
    juce::Rectangle<int> bodyArea() const;    // the open panel under it (empty when collapsed)
    juce::String detailText() const;
    juce::String sourceText() const;
    juce::Rectangle<int> groupBounds (std::initializer_list<const juce::Component*>) const;
    void drawGlow (juce::Graphics&, juce::Rectangle<int>) const;

    UltraGateAudioProcessor& proc;
    std::function<bool()> canAutoExpand;
    TimingAttention attention;

    bool userExpanded = false, attentionExpanded = false, expandPending = false;
    int extra = 0;
    juce::String announced;
    juce::String lastSummary, lastNote, lastPosition;

    StateButton toggleButton, gotItButton, autoButton, freeButton, lengthMinus, lengthButton, lengthPlus;
    std::array<StateButton, 5> sizeButtons;
    std::array<StateButton, 3> feelButtons;
    std::array<StateButton, 2> fitButtons;
    juce::Label messageLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TimingStrip)
};
} // namespace ug
