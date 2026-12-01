// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "UltraGateLookAndFeel.h"

namespace ug
{
/** Writes a normalised value to a parameter with a proper begin/end change gesture. */
void setParameterValue (juce::RangedAudioParameter* parameter, float normalised);

/** Slider with the plugin's knob interactions on top of the stock drag behaviour:
    - Shift while dragging gives fine adjustment (no jump when Shift is pressed or released mid-drag)
    - Ctrl (Cmd on macOS) + click resets to the default value
    - right-click opens a context menu
    - double-click opens the inline 0-100 editor
    - keyboard: arrow keys change the value by 1% (Shift: 0.1%), Page Up / Page Down by 10%, Home resets to the
      default, Enter opens the editor; a focus ring is drawn when focus arrived by keyboard
    - the tooltip text is supplied dynamically so it always shows the current value. */
class KnobSlider : public juce::Slider
{
public:
    static constexpr float kFineFactor = 0.1f;

    std::function<void()> onDoubleClick, onReset, onContextMenu;
    std::function<void (float)> onNudge;   // change of the normalised value
    std::function<juce::String()> tooltipProvider;
    std::function<bool()> interceptMouseDown;   // a left click goes here first; true: it was used (assigning a macro) and the knob does not move

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override;
    void focusLost (FocusChangeType) override;
    juce::String getTooltip() override;

private:
    bool ignoreGesture = false;
    juce::Point<float> lastPosition, virtualPosition;
};

/** Vector rotary dial + short name. The dial has no number: pointing at the name under it (or dragging the dial) shows the value in place of the name, as on a
    synthesizer. Dragging reports "<full name> <value>" through onStatus (status line);
    double-click opens an inline integer editor (0-100 = 0..1), Enter commits, Esc cancels. */
class LabeledKnob : public juce::Component
{
public:
    LabeledKnob (juce::RangedAudioParameter& parameter, const juce::String& shortName,
                 const juce::String& fullName, juce::Colour accent);

    std::function<void (const juce::String&)> onStatus;
    std::function<bool()> onAssignClick;                    // a click while a macro is being assigned: true if it was taken (the knob then does not move)
    std::function<void (juce::PopupMenu&)> extendContextMenu;   // adds items to the right-click menu (the macro items)
    std::function<void()> onHelp;                           // "Help on this" at the end of the right-click menu (the help page for the knob)

    /** What drives this knob: the macro (0 to 7, or -1 for none), how far it moves the knob (-1 to 1, as a share of its travel) and where the knob is with it. The knob
        shows the macro's number, a ring for its range and a marker for the live value. */
    struct MacroInfo
    {
        int macro = -1;
        float amount = 0.0f;
        float effective = 0.0f;
        bool highlighted = false;   // the macro is being hovered or assigned: its controls stand out
        bool operator== (const MacroInfo& o) const noexcept { return macro == o.macro && amount == o.amount && effective == o.effective && highlighted == o.highlighted; }
    };
    void setMacroInfo (const MacroInfo& info);
    const MacroInfo& getMacroInfo() const noexcept { return macroInfo; }
    int getParamIndex() const noexcept { return paramIndex; }
    juce::String getFullName() const { return fullName; }

    void resetToDefault();
    /** Changes the normalised value by delta as one undoable edit (used by the keyboard). */
    void nudge (float delta);
    juce::String getTooltipText() const;
    juce::Slider& getSlider() noexcept { return slider; }

    /** What the label under the dial shows: its name, or the value (the one that is set, not where a macro has taken the sound) while the name is pointed at or the dial is dragged. */
    juce::String getLabelText() const;
    bool isShowingValue() const noexcept { return labelHover || dragging; }
    /** The strip under the dial where the label is (the part that shows the value when pointed at). */
    juce::Rectangle<int> getLabelArea() const noexcept { return getLocalBounds().removeFromBottom (13); }

    void resized() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent& e) override { updateHover (e); }
    void mouseMove (const juce::MouseEvent& e) override  { updateHover (e); }
    void mouseDrag (const juce::MouseEvent& e) override  { updateHover (e); }
    void mouseExit (const juce::MouseEvent& e) override  { updateHover (e); }

private:
    void showEditor();
    void commitEditor();
    void showContextMenu();
    void pushStatus();
    /** The label shows the value while the mouse is over the label strip (an event of this component or of the dial; its position decides). */
    void updateHover (const juce::MouseEvent& e);

    juce::RangedAudioParameter& param;
    int paramIndex = -1;
    juce::String shortName, fullName;
    MacroInfo macroInfo;
    bool labelHover = false, dragging = false;
    KnobSlider slider;
    juce::SliderParameterAttachment attachment;
    juce::TextEditor editor;
};

/** Generic pill button whose lit state / text are provided by callbacks and refreshed by a timer.
    Keyboard: Space or Enter presses it; a focus ring is drawn when focus arrived by keyboard.
    Accessibility: exposed as a button (or toggle button) named after its current text.

    With hasDropDown the button becomes a split button: a small arrow zone at the right edge calls onDropDown
    (also on the Down arrow key, and as the screen reader "show menu" action) while the main part works as usual.

    A button that controls a setting can offer onResetToDefault: right-click opens a one-item menu "Reset to default (...)"
    and Home does the same without the mouse (as on a knob). A right-click never presses the button. */
class StateButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int kDropDownWidth = 16;

    std::function<bool()> isLit;
    std::function<juce::String()> getText;
    std::function<void()> onClick;
    std::function<bool()> isButtonEnabled;
    std::function<void()> onDropDown;
    std::function<void()> onResetToDefault;           // sets the button's setting back to its default
    std::function<juce::String()> getDefaultText;     // what the default looks like, shown in the menu, e.g. "Normal"
    std::function<void (int)> onStep;   // mouse wheel and Up / Down keys: -1 (up) or +1 (down), e.g. to step through presets

    juce::Colour accent { ug::theme::accent };
    float fontHeight = 11.0f;
    bool accessibleToggle = false;   // report the lit state as "checked" to screen readers
    bool hasDropDown = false;

    StateButton();

    /** Re-evaluates the callbacks and repaints only when something changed. */
    void refresh();
    /** Runs the click action if the button is enabled (what a mouse click or key press does). */
    void trigger();
    /** Opens the drop-down (split buttons only, and only while enabled). */
    void openDropDown();
    /** Runs onResetToDefault if there is one (what the right-click menu and Home do). Returns true if it ran. */
    bool resetToDefault();
    /** Opens the right-click menu (only for a button with onResetToDefault). */
    void showContextMenu();
    bool isLitNow() const noexcept { return lit; }
    /** Whether the button reacts (its isButtonEnabled said so at the last refresh). */
    bool isEnabledNow() const noexcept { return enabledState; }

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent& e) override { hover = true; updateArrowHover (e); }
    void mouseMove (const juce::MouseEvent& e) override  { updateArrowHover (e); }
    void mouseExit (const juce::MouseEvent&) override    { hover = false; hoverArrow = false; down = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void focusGained (FocusChangeType) override;
    void focusLost (FocusChangeType) override;
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

private:
    bool inDropDown (juce::Point<int> p) const noexcept { return hasDropDown && p.x >= getWidth() - kDropDownWidth; }
    void updateArrowHover (const juce::MouseEvent&);

    bool lit = false, hover = false, down = false, enabledState = true, showFocusRing = false;
    bool hoverArrow = false, downArrow = false;
    juce::String text;
};
} // namespace ug
