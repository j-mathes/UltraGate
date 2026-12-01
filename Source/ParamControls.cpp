// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "ParamControls.h"

#include "ParameterSpec.h"
namespace ug
{
void setParameterValue (juce::RangedAudioParameter* parameter, float normalised)
{
    if (parameter == nullptr)
        return;

    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, normalised));
    parameter->endChangeGesture();
}

// ---------------------------------------------------------------------------
// KnobSlider
// ---------------------------------------------------------------------------
void KnobSlider::mouseDown (const juce::MouseEvent& e)
{
    ignoreGesture = false;

    if (! e.mods.isPopupMenu() && interceptMouseDown && interceptMouseDown())
    {
        ignoreGesture = true;   // assigning a macro: the click is not a drag
        return;
    }

    if (e.mods.isPopupMenu())
    {
        ignoreGesture = true;
        if (onContextMenu)
            onContextMenu();
        return;
    }

    if (e.mods.isCommandDown())
    {
        ignoreGesture = true;
        if (onReset)
            onReset();
        return;
    }

    lastPosition = virtualPosition = e.position;
    juce::Slider::mouseDown (e);
}

void KnobSlider::mouseDrag (const juce::MouseEvent& e)
{
    if (ignoreGesture)
        return;

    // The stock drag measures from the mouse-down position, so feed it a position that advances more slowly
    // while Shift is held instead of changing its sensitivity (which would make the value jump).
    const auto delta = e.position - lastPosition;
    lastPosition = e.position;
    virtualPosition += delta * (e.mods.isShiftDown() ? kFineFactor : 1.0f);

    juce::Slider::mouseDrag (e.withNewPosition (virtualPosition));
}

void KnobSlider::mouseUp (const juce::MouseEvent& e)
{
    if (! ignoreGesture)
        juce::Slider::mouseUp (e);

    ignoreGesture = false;
}

void KnobSlider::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! e.mods.isCommandDown() && ! e.mods.isPopupMenu() && onDoubleClick)
        onDoubleClick();
}

juce::String KnobSlider::getTooltip()
{
    return tooltipProvider ? tooltipProvider() : juce::Slider::getTooltip();
}

bool KnobSlider::keyPressed (const juce::KeyPress& key)
{
    const int code = key.getKeyCode();
    const float fine = key.getModifiers().isShiftDown() ? kFineFactor : 1.0f;

    float delta = 0.0f;
    if (code == juce::KeyPress::rightKey || code == juce::KeyPress::upKey)        delta = 0.01f * fine;
    else if (code == juce::KeyPress::leftKey || code == juce::KeyPress::downKey)  delta = -0.01f * fine;
    else if (code == juce::KeyPress::pageUpKey)                                   delta = 0.1f;
    else if (code == juce::KeyPress::pageDownKey)                                 delta = -0.1f;

    if (delta != 0.0f)
    {
        if (onNudge)
            onNudge (delta);
        return true;
    }

    if (code == juce::KeyPress::homeKey)
    {
        if (onReset)
            onReset();
        return true;
    }

    if (code == juce::KeyPress::returnKey)
    {
        if (onDoubleClick)
            onDoubleClick();
        return true;
    }

    return false;   // e.g. Ctrl+Z goes to the editor
}

void KnobSlider::focusGained (juce::Component::FocusChangeType cause)
{
    getProperties().set ("focusRing", cause != juce::Component::focusChangedByMouseClick);
    repaint();
}

void KnobSlider::focusLost (juce::Component::FocusChangeType)
{
    getProperties().set ("focusRing", false);
    repaint();
}

// ---------------------------------------------------------------------------
// LabeledKnob
// ---------------------------------------------------------------------------
LabeledKnob::LabeledKnob (juce::RangedAudioParameter& parameter, const juce::String& shortLabel,
                          const juce::String& fullLabel, juce::Colour accent)
    : param (parameter),
      shortName (shortLabel),
      fullName (fullLabel),
      attachment (parameter, slider, nullptr)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setVelocityBasedMode (false);
    slider.setWantsKeyboardFocus (true);
    slider.setTitle (fullName);
    slider.setDescription ("Drag or use the arrow keys to change. Right-click for more options.");
    slider.tooltipProvider = [this] { return getTooltipText(); };
    addAndMakeVisible (slider);

    slider.onDoubleClick = [this] { showEditor(); };
    slider.onReset       = [this] { resetToDefault(); };
    slider.onContextMenu = [this] { showContextMenu(); };
    slider.onNudge       = [this] (float delta) { nudge (delta); };
    slider.interceptMouseDown = [this] { return onAssignClick != nullptr && onAssignClick(); };
    slider.onDragStart   = [this] { dragging = true; repaint (getLabelArea()); pushStatus(); };
    slider.onValueChange = [this]
    {
        if (slider.isMouseButtonDown()) pushStatus();
        if (isShowingValue()) repaint (getLabelArea());   // the value under the name follows the dial (and the host's automation)
    };
    slider.onDragEnd     = [this] { dragging = false; repaint (getLabelArea()); if (onStatus) onStatus ({}); };
    slider.addMouseListener (this, false);   // moving from the name onto the dial (or off it) is seen as well

    // No number on the dial (see UltraGateLookAndFeel::drawRotarySlider): the label shows it. The short text is what the dial used to show.
    slider.getProperties().set ("noReadout", true);
    const int index = ug::indexFromId (param.paramID);
    paramIndex = index;
    slider.textFromValueFunction = [index] (double v) { return ug::formatParameterValueShort (index, static_cast<float> (v)); };

    editor.setInputRestrictions (3, "0123456789");
    editor.setJustification (juce::Justification::centred);
    editor.setFont (UltraGateLookAndFeel::labelFont());
    editor.setSelectAllWhenFocused (true);
    editor.setVisible (false);
    editor.onReturnKey = [this] { commitEditor(); };
    editor.onEscapeKey = [this] { editor.setVisible (false); };
    editor.onFocusLost = [this] { editor.setVisible (false); };
    addChildComponent (editor);
}

void LabeledKnob::resized()
{
    auto area = getLocalBounds();
    area.removeFromBottom (13);   // name label
    const int d = juce::jmin (area.getWidth(), area.getHeight());
    slider.setBounds (area.withSizeKeepingCentre (d, d));
    editor.setBounds (slider.getBounds().withSizeKeepingCentre (juce::jmin (d, 34), 18));
}

void LabeledKnob::paint (juce::Graphics& g)
{
    const bool value = isShowingValue();
    g.setColour (value ? ug::theme::textPrimary : ug::theme::textSecondary);
    g.setFont (UltraGateLookAndFeel::captionFont());
    g.drawFittedText (getLabelText(), getLabelArea(), juce::Justification::centred, 1, 0.8f);
}

juce::String LabeledKnob::getLabelText() const
{
    return isShowingValue() ? ug::formatParameterValueShort (paramIndex, param.getValue()) : shortName;
}

void LabeledKnob::updateHover (const juce::MouseEvent& e)
{
    const bool over = getLabelArea().contains (e.getEventRelativeTo (this).getPosition());

    if (over != labelHover)
    {
        labelHover = over;
        repaint (getLabelArea());
    }
}

void LabeledKnob::setMacroInfo (const MacroInfo& info)
{
    if (info == macroInfo)
        return;

    macroInfo = info;
    repaint();
}

void LabeledKnob::paintOverChildren (juce::Graphics& g)
{
    if (macroInfo.macro < 0)
        return;

    const auto bounds = slider.getBounds().toFloat();
    const auto centre = bounds.getCentre();
    const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const float radius = diameter * 0.5f - 0.6f;
    const float start = juce::MathConstants<float>::pi * 1.25f, end = juce::MathConstants<float>::pi * 2.75f;
    const auto angleOf = [start, end] (float position) { return start + juce::jlimit (0.0f, 1.0f, position) * (end - start); };
    const auto colour = ug::theme::macro;

    // the range: from where the knob is stored to where the macro at 1 takes it
    const float stored = param.getValue();
    const float reach = juce::jlimit (0.0f, 1.0f, stored + macroInfo.amount);

    if (std::abs (reach - stored) > 0.002f)
    {
        juce::Path range;
        range.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, angleOf (juce::jmin (stored, reach)), angleOf (juce::jmax (stored, reach)), true);
        g.setColour (colour.withAlpha (0.9f));
        g.strokePath (range, juce::PathStrokeType (macroInfo.highlighted ? 3.2f : 2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // where the knob is now, with the macro
    {
        const float a = angleOf (macroInfo.effective);
        const float x = centre.x + radius * std::sin (a), y = centre.y - radius * std::cos (a);
        g.setColour (ug::theme::background);
        g.fillEllipse (x - 3.6f, y - 3.6f, 7.2f, 7.2f);
        g.setColour (colour);
        g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
    }

    // the macro's number, in a badge at the top right of the dial
    {
        const float size = macroInfo.highlighted ? 13.0f : 11.0f;
        const auto badge = juce::Rectangle<float> (bounds.getRight() - size + 1.0f, bounds.getY() - 1.0f, size, size);
        g.setColour (colour);
        g.fillEllipse (badge);

        if (macroInfo.highlighted)
        {
            g.setColour (ug::theme::textPrimary);
            g.drawEllipse (badge, 1.2f);
        }
        g.setColour (juce::Colour (0xff10131a));
        g.setFont (UltraGateLookAndFeel::uiFont (8.5f, true));
        g.drawText (juce::String (macroInfo.macro + 1), badge.toNearestInt(), juce::Justification::centred, false);
    }
}

void LabeledKnob::pushStatus()
{
    if (onStatus)
        onStatus (fullName + "   " + param.getCurrentValueAsText());
}

void LabeledKnob::resetToDefault()
{
    setParameterValue (&param, param.getDefaultValue());
}

void LabeledKnob::nudge (float delta)
{
    setParameterValue (&param, param.getValue() + delta);
}

juce::String LabeledKnob::getTooltipText() const
{
    return fullName + ": " + param.getCurrentValueAsText();
}

void LabeledKnob::showContextMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, "Reset to default (" + param.getText (param.getDefaultValue(), 0) + ")");
    menu.addItem (2, "Type a value...");

    if (extendContextMenu)
        extendContextMenu (menu);   // the macro items: their own actions

    if (onHelp)
    {
        menu.addSeparator();
        menu.addItem ("Help on this", onHelp);
    }

    menu.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<LabeledKnob> (this)] (int result)
    {
        if (safe == nullptr)
            return;

        if (result == 1) safe->resetToDefault();
        else if (result == 2) safe->showEditor();
    });
}

void LabeledKnob::showEditor()
{
    editor.setText (juce::String (juce::roundToInt (param.getValue() * 100.0f)), juce::dontSendNotification);
    editor.setVisible (true);
    editor.toFront (true);
    editor.grabKeyboardFocus();
    editor.selectAll();
}

void LabeledKnob::commitEditor()
{
    const int percent = juce::jlimit (0, 100, editor.getText().getIntValue());
    setParameterValue (&param, param.convertTo0to1 (static_cast<float> (percent) / 100.0f));
    editor.setVisible (false);
}

// ---------------------------------------------------------------------------
// StateButton
// ---------------------------------------------------------------------------
namespace
{
    juce::AccessibilityActions makeButtonActions (StateButton& b)
    {
        juce::AccessibilityActions actions;
        actions.addAction (juce::AccessibilityActionType::press, [&b] { b.trigger(); });

        if (b.hasDropDown)
            actions.addAction (juce::AccessibilityActionType::showMenu, [&b] { b.openDropDown(); });

        return actions;
    }

    class StateButtonHandler : public juce::AccessibilityHandler
    {
    public:
        StateButtonHandler (StateButton& b, bool toggle)
            : juce::AccessibilityHandler (b,
                                          toggle ? juce::AccessibilityRole::toggleButton : juce::AccessibilityRole::button,
                                          makeButtonActions (b)),
              button (b), isToggle (toggle) {}

        juce::AccessibleState getCurrentState() const override
        {
            auto state = juce::AccessibilityHandler::getCurrentState();

            if (isToggle)
            {
                state = state.withCheckable();
                if (button.isLitNow())
                    state = state.withChecked();
            }

            return state;
        }

    private:
        StateButton& button;
        bool isToggle;
    };
}

StateButton::StateButton()
{
    setWantsKeyboardFocus (true);
}

std::unique_ptr<juce::AccessibilityHandler> StateButton::createAccessibilityHandler()
{
    return std::make_unique<StateButtonHandler> (*this, accessibleToggle);
}

void StateButton::refresh()
{
    const bool newLit = isLit ? isLit() : false;
    const bool newEnabled = isButtonEnabled ? isButtonEnabled() : true;
    const juce::String newText = getText ? getText() : juce::String();

    if (newLit != lit || newEnabled != enabledState || newText != text)
    {
        const bool textChanged = newText != text;

        lit = newLit;
        enabledState = newEnabled;
        text = newText;

        if (textChanged)
            setTitle (text);   // the accessible name follows the button text

        repaint();
    }
}

void StateButton::trigger()
{
    if (enabledState && onClick)
    {
        onClick();
        refresh();
    }
}

void StateButton::openDropDown()
{
    if (hasDropDown && enabledState && onDropDown)
        onDropDown();
}

bool StateButton::resetToDefault()
{
    if (! enabledState || ! onResetToDefault)
        return false;

    onResetToDefault();
    refresh();
    return true;
}

void StateButton::showContextMenu()
{
    if (! enabledState || ! onResetToDefault)
        return;

    juce::PopupMenu menu;
    const auto defaultText = getDefaultText ? getDefaultText() : juce::String();
    menu.addItem (1, defaultText.isNotEmpty() ? "Reset to default (" + defaultText + ")" : juce::String ("Reset to default"));

    menu.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<StateButton> (this)] (int result)
    {
        if (safe != nullptr && result == 1)
            safe->resetToDefault();
    });
}

void StateButton::updateArrowHover (const juce::MouseEvent& e)
{
    hoverArrow = inDropDown (e.getPosition());
    repaint();
}

void StateButton::paint (juce::Graphics& g)
{
    auto body = getLocalBounds().toFloat();

    if (hasDropDown)
    {
        // split button: the label part and a separate arrow part, with a small gap as the divider
        auto arrow = body.removeFromRight (static_cast<float> (kDropDownWidth));
        body.removeFromRight (2.0f);

        UltraGateLookAndFeel::drawPill (g, arrow, false, hoverArrow, downArrow, enabledState, accent, {}, fontHeight);

        juce::Path triangle;
        const auto centre = arrow.getCentre();
        triangle.addTriangle (centre.x - 3.5f, centre.y - 1.5f, centre.x + 3.5f, centre.y - 1.5f, centre.x, centre.y + 2.5f);
        g.setColour (enabledState ? ug::theme::textSecondary : ug::theme::textDim.withAlpha (0.6f));
        g.fillPath (triangle);
    }

    UltraGateLookAndFeel::drawPill (g, body, lit, hover && ! hoverArrow, down, enabledState, accent, text, fontHeight);

    if (showFocusRing && hasKeyboardFocus (false))
    {
        g.setColour (ug::theme::textPrimary);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), juce::jmin (7.0f, getHeight() * 0.5f), 1.5f);
    }
}

void StateButton::mouseDown (const juce::MouseEvent& e)
{
    if (! enabledState)
        return;

    if (e.mods.isPopupMenu())
    {
        showContextMenu();   // a right-click is never a press
        return;
    }

    if (inDropDown (e.getPosition()))
    {
        downArrow = true;
        repaint();
        openDropDown();
        return;
    }

    down = true;
    repaint();
}

void StateButton::mouseUp (const juce::MouseEvent& e)
{
    const bool fire = down && enabledState && getLocalBounds().contains (e.getPosition()) && ! inDropDown (e.getPosition());
    down = false;
    downArrow = false;
    repaint();

    if (fire)
        trigger();
}

bool StateButton::keyPressed (const juce::KeyPress& key)
{
    if (onStep && (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey))
    {
        onStep (key == juce::KeyPress::upKey ? -1 : 1);
        return true;
    }

    if (hasDropDown && key == juce::KeyPress::downKey)
    {
        openDropDown();
        return true;
    }

    if (key == juce::KeyPress::homeKey && onResetToDefault)
        return resetToDefault();

    if (key == juce::KeyPress::spaceKey || key == juce::KeyPress::returnKey)
    {
        trigger();
        return true;
    }

    return false;
}

void StateButton::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (onStep && enabledState && wheel.deltaY != 0.0f)
        onStep (wheel.deltaY > 0.0f ? -1 : 1);   // wheel up = previous
    else
        Component::mouseWheelMove (e, wheel);
}

void StateButton::focusGained (juce::Component::FocusChangeType cause)
{
    showFocusRing = cause != juce::Component::focusChangedByMouseClick;
    repaint();
}

void StateButton::focusLost (juce::Component::FocusChangeType)
{
    showFocusRing = false;
    repaint();
}
} // namespace ug
