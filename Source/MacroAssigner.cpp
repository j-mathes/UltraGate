// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "MacroAssigner.h"

#include "MacroRangeEditor.h"
#include "Macros.h"
#include "ParameterSpec.h"
#include "PluginProcessor.h"

namespace ug
{
MacroAssigner::MacroAssigner (UltraGateAudioProcessor& processor, juce::Component& ownerComponent, Host editorHost)
    : proc (processor), owner (ownerComponent), host (std::move (editorHost))
{
}

void MacroAssigner::toggle (int macro)
{
    assigning = assigning == macro ? -1 : macro;

    if (assigning >= 0)
        host.hold ("Assigning to " + macros::displayName (proc.getMacroLayer(), macro) + " (macro " + juce::String (macro + 1) + "): click controls. Esc stops.");
    else
        host.clear();

    host.refresh();
}

bool MacroAssigner::stop()
{
    if (assigning < 0)
        return false;

    toggle (assigning);
    return true;
}

bool MacroAssigner::click (LabeledKnob& knob)
{
    if (assigning < 0)
        return false;

    const int param = knob.getParamIndex();
    const auto layer = proc.getMacroLayer();
    const auto macroName = macros::displayName (layer, assigning);

    if (! macros::isTarget (param))
    {
        host.flash (knob.getFullName() + " cannot be driven by a macro (only the continuous knobs can)");
        return true;
    }

    const auto* current = layer.find (param);

    if (current != nullptr && current->macro == assigning)
    {
        proc.unassignMacro (param);
        host.hold (knob.getFullName() + " is no longer driven by " + macroName);
    }
    else
    {
        proc.assignMacro (param, assigning);
        host.hold (knob.getFullName() + " is driven by " + macroName + ". Click more, or Esc.");
    }

    host.refresh();
    return true;
}

void MacroAssigner::addMenuItems (juce::PopupMenu& menu, LabeledKnob& knob)
{
    const int param = knob.getParamIndex();

    if (! macros::isTarget (param))
        return;

    const auto layer = proc.getMacroLayer();
    const auto* current = layer.find (param);
    const auto safeKnob = juce::Component::SafePointer<LabeledKnob> (&knob);

    menu.addSeparator();

    juce::PopupMenu assign;
    for (int m = 0; m < kNumMacros; ++m)
        assign.addItem (juce::String (m + 1) + "   " + macros::displayName (layer, m), true, current != nullptr && current->macro == m, [this, param, m]
        {
            if (proc.assignMacro (param, m))
                host.flash (parameterName (param) + " is driven by " + macros::displayName (proc.getMacroLayer(), m));
        });

    menu.addSubMenu ("Assign to macro", assign);

    if (current != nullptr)
    {
        const auto macroName = macros::displayName (layer, current->macro);
        menu.addItem ("Set the range of " + macroName + "...", [this, param, safeKnob] { if (safeKnob != nullptr) showRangeEditor (param, *safeKnob); });
        menu.addItem ("Remove " + macroName + " from this control", [this, param] { proc.unassignMacro (param); });
    }
}

void MacroAssigner::showRangeEditor (int param, LabeledKnob& knob)
{
    const auto layer = proc.getMacroLayer();

    if (layer.find (param) == nullptr)
        return;

    juce::CallOutBox::launchAsynchronously (std::make_unique<MacroRangeEditor> (proc, &owner, param), knob.getScreenBounds(), nullptr);
}
} // namespace ug
