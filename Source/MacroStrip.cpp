// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "MacroStrip.h"

#include "ParameterSpec.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
class MacroStrip::Slot : public juce::Component, public juce::SettableTooltipClient
{
public:
    Slot (MacroStrip& ownerStrip, juce::AudioProcessorValueTreeState& state, int macroIndex)
        : owner (ownerStrip),
          index (macroIndex),
          param (*state.getParameter (paramId (idx::macro (macroIndex + 1)))),
          attachment (param, dial, nullptr)
    {
        dial.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        dial.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        dial.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        dial.setColour (juce::Slider::rotarySliderFillColourId, theme::macro);
        dial.setVelocityBasedMode (false);
        dial.setWantsKeyboardFocus (true);
        dial.setDescription ("A macro: drag or use the arrow keys. It moves every control assigned to it.");
        dial.textFromValueFunction = [] (double) { return juce::String(); };   // too small for a readout: the tooltip and the status line have it
        dial.tooltipProvider = [this] { return dialTooltip(); };
        dial.onReset = [this] { setParameterValue (&param, param.getDefaultValue()); };
        dial.onNudge = [this] (float delta) { setParameterValue (&param, param.getValue() + delta); };
        dial.onValueChange = [this]
        {
            if (dial.isMouseButtonDown() && owner.actions.status)
                owner.actions.status ("Macro " + juce::String (index + 1) + " (" + name + ")   " + param.getCurrentValueAsText());
        };
        dial.onDragEnd = [this] { if (owner.actions.status) owner.actions.status ({}); };
        addAndMakeVisible (dial);

        editor.setInputRestrictions (macros::kMaxNameLength);
        editor.setFont (UltraGateLookAndFeel::captionFont());
        editor.setSelectAllWhenFocused (true);
        editor.setVisible (false);
        editor.onReturnKey = [this] { commit (editor.getText()); };
        editor.onEscapeKey = [this] { stopRenaming(); };
        editor.onFocusLost = [this] { stopRenaming(); };
        addChildComponent (editor);

        setWantsKeyboardFocus (true);
        setTitle (macros::defaultName (index));
    }

    void update (const MacroLayer& layer, int armedMacro)
    {
        const auto newName = macros::displayName (layer, index);
        const int newCount = layer.countFor (index);
        const bool newArmed = armedMacro == index;
        const auto newTargets = macros::describeTargets (layer, index);

        if (newName == name && newCount == count && newArmed == armed && newTargets == targets)
            return;

        name = newName;
        count = newCount;
        armed = newArmed;
        targets = newTargets;

        setTitle (name);
        setDescription (countText());
        setTooltip ("Macro " + juce::String (index + 1) + " (" + name + "): drives " + targets + ". Click the name, then the controls, to assign them; double-click the name to rename it; right-click for more.");
        repaint();
    }

    juce::String getName() const { return name; }
    juce::String countText() const
    {
        if (armed)
            return "click controls";

        return count == 0 ? "no controls" : juce::String (count) + (count == 1 ? " control" : " controls");
    }
    bool isArmed() const noexcept { return armed; }
    juce::Slider& getDial() noexcept { return dial; }
    bool isRenaming() const noexcept { return editor.isVisible(); }
    bool showsMorph() const noexcept { return morphed; }

    /** The morph drives this macro: the dial shows the value the puck makes and does not move it (the macro's own value is kept under it). */
    void setMorphed (bool nowMorphed, float value)
    {
        if (nowMorphed != morphed)
        {
            morphed = nowMorphed;
            dial.setEnabled (! morphed);
            dial.setAlpha (morphed ? 0.75f : 1.0f);

            if (! morphed)
                dial.setValue (value, juce::dontSendNotification);
            repaint();
        }

        if (morphed)
            dial.setValue (value, juce::dontSendNotification);
    }

    void beginRename()
    {
        editor.setBounds (nameArea().withHeight (16));
        editor.setText (name, juce::dontSendNotification);
        editor.setVisible (true);
        editor.toFront (true);
        editor.grabKeyboardFocus();
        editor.selectAll();
    }

    void commit (const juce::String& text)
    {
        stopRenaming();

        if (owner.actions.rename)
            owner.actions.rename (index, text);
    }

    void showMenu()
    {
        juce::PopupMenu menu;
        const auto toggle = [safe = juce::Component::SafePointer<Slot> (this)] { if (safe != nullptr && safe->owner.actions.toggleAssign) safe->owner.actions.toggleAssign (safe->index); };

        menu.addItem (armed ? "Stop assigning controls" : "Assign controls to " + name, toggle);
        menu.addItem ("Rename...", [safe = juce::Component::SafePointer<Slot> (this)] { if (safe != nullptr) safe->beginRename(); });
        menu.addItem ("Reset the value to 0", [this] { setParameterValue (&param, 0.0f); });
        menu.addItem ("Remove everything " + name + " drives", count > 0, false, [safe = juce::Component::SafePointer<Slot> (this)]
        {
            if (safe != nullptr && safe->owner.actions.clearMacro)
                safe->owner.actions.clearMacro (safe->index);
        });
        menu.addSeparator();
        menu.addItem ("Default macros (replaces all eight)", [safe = juce::Component::SafePointer<Slot> (this)]
        {
            if (safe != nullptr && safe->owner.actions.defaultMacros)
                safe->owner.actions.defaultMacros();
        });
        menu.addItem ("Clear all macros", [safe = juce::Component::SafePointer<Slot> (this)]
        {
            if (safe != nullptr && safe->owner.actions.clearAll)
                safe->owner.actions.clearAll();
        });
        menu.addSeparator();
        menu.addItem ("Help on macros", owner.actions.showHelp != nullptr, false, [safe = juce::Component::SafePointer<Slot> (this)]
        {
            if (safe != nullptr && safe->owner.actions.showHelp)
                safe->owner.actions.showHelp();
        });

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
    }

    void clickName()
    {
        if (owner.actions.toggleAssign)
            owner.actions.toggleAssign (index);
    }

    void resized() override
    {
        dial.setBounds (0, 2, 28, 28);
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

        if (armed)
        {
            g.setColour (theme::macro.withAlpha (0.16f));
            g.fillRoundedRectangle (bounds, 5.0f);
            g.setColour (theme::macro);
            g.drawRoundedRectangle (bounds, 5.0f, 1.2f);
        }
        else if (hover)
        {
            g.setColour (theme::cellOffBorder.withAlpha (0.5f));
            g.drawRoundedRectangle (bounds, 5.0f, 1.0f);
        }

        if (hasKeyboardFocus (false) && ! editor.isVisible())
        {
            g.setColour (theme::textPrimary);
            g.drawRoundedRectangle (bounds.reduced (1.0f), 4.0f, 1.5f);
        }

        const auto area = nameArea();
        g.setColour (theme::macro);
        g.setFont (UltraGateLookAndFeel::captionFont());
        const auto number = juce::String (index + 1);
        g.drawText (number, area.withWidth (9).withHeight (14), juce::Justification::centredLeft, false);

        g.setColour (armed ? theme::macro : theme::textSecondary);
        g.drawFittedText (name, area.withTrimmedLeft (11).withHeight (14), juce::Justification::centredLeft, 1, 0.8f);

        g.setColour (armed ? theme::macro.withAlpha (0.9f) : theme::textDim);
        g.setFont (UltraGateLookAndFeel::uiFont (9.0f, false));
        g.drawFittedText (countText(), area.withTrimmedLeft (11).withTrimmedTop (14), juce::Justification::centredLeft, 1, 0.8f);
    }

    void mouseEnter (const juce::MouseEvent&) override
    {
        hover = true;
        repaint();

        if (owner.actions.hover)
            owner.actions.hover (index);
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        hover = false;
        repaint();

        if (owner.actions.hover)
            owner.actions.hover (-1);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            showMenu();
            return;
        }

        if (e.getNumberOfClicks() == 1)
        {
            armedBeforeClick = armed;
            clickName();
        }
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;

        if (armed != armedBeforeClick)
            clickName();   // the first click of the double-click armed (or disarmed) it: put it back

        beginRename();
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        if (key == juce::KeyPress::spaceKey || key == juce::KeyPress::returnKey)
        {
            clickName();
            return true;
        }

        if (key == juce::KeyPress::F2Key)
        {
            beginRename();
            return true;
        }

        return false;
    }

    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override   { repaint(); }

private:
    juce::Rectangle<int> nameArea() const { return { 32, 2, getWidth() - 34, 28 }; }

    void stopRenaming()
    {
        if (editor.isVisible())
        {
            editor.setVisible (false);
            repaint();
        }
    }

    juce::String dialTooltip() const
    {
        return "Macro " + juce::String (index + 1) + " (" + name + "): " + (morphed ? juce::String ("driven by the morph, ") : juce::String()) + param.getCurrentValueAsText() + ". Drives " + targets;
    }

    MacroStrip& owner;
    const int index;
    juce::RangedAudioParameter& param;
    KnobSlider dial;
    juce::SliderParameterAttachment attachment;
    juce::TextEditor editor;

    juce::String name, targets;
    int count = -1;
    bool armed = false, hover = false, armedBeforeClick = false, morphed = false;
};

MacroStrip::MacroStrip (juce::AudioProcessorValueTreeState& state, Actions a)
    : actions (std::move (a))
{
    for (int m = 0; m < kNumMacros; ++m)
    {
        auto* slot = slots.add (new Slot (*this, state, m));
        addAndMakeVisible (slot);
    }

    setSize (kWidth, kHeight);
    setFocusContainerType (FocusContainerType::focusContainer);

    morphButton.accent = theme::macro;
    morphButton.fontHeight = 10.5f;
    morphButton.getText = [] { return juce::String ("MORPH"); };
    morphButton.isLit = [this] { return actions.isMorphPanelOpen && actions.isMorphPanelOpen(); };
    morphButton.onClick = [this] { if (actions.toggleMorphPanel) actions.toggleMorphPanel(); };
    morphButton.setTooltip ("The MORPH panel: four snapshots of the macro values on a pad, blended by a puck");
    addAndMakeVisible (morphButton);

    refresh();
}

void MacroStrip::refresh()
{
    const auto layer = actions.getLayer ? actions.getLayer() : MacroLayer();
    const int armed = actions.getAssigning ? actions.getAssigning() : -1;

    for (int m = 0; m < slots.size(); ++m)
    {
        slots[m]->update (layer, armed);
        slots[m]->setMorphed (actions.isMorphed && actions.isMorphed (m), actions.getMacroValue ? actions.getMacroValue (m) : 0.0f);
    }

    morphButton.refresh();
}

void MacroStrip::resized()
{
    const int buttonWidth = 74;
    const int width = (getWidth() - buttonWidth - 4) / kNumMacros;

    for (int m = 0; m < kNumMacros; ++m)
        slots[m]->setBounds (m * width, 0, width - 4, getHeight());

    morphButton.setBounds (getWidth() - buttonWidth, 5, buttonWidth, 22);
}

void MacroStrip::paint (juce::Graphics&)
{
}

juce::Slider& MacroStrip::getDial (int macro)                        { return slots[macro]->getDial(); }
juce::String MacroStrip::getNameText (int macro) const              { return slots[macro]->getName(); }
juce::String MacroStrip::getCountText (int macro) const             { return slots[macro]->countText(); }
bool MacroStrip::isArmed (int macro) const                          { return slots[macro]->isArmed(); }
void MacroStrip::clickName (int macro)                              { slots[macro]->clickName(); }
void MacroStrip::beginRename (int macro)                            { slots[macro]->beginRename(); }
void MacroStrip::commitRename (int macro, const juce::String& text) { slots[macro]->commit (text); }
bool MacroStrip::isRenaming (int macro) const                       { return slots[macro]->isRenaming(); }
bool MacroStrip::isDialShowingMorph (int macro) const               { return slots[macro]->showsMorph(); }
} // namespace ug
