// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ParamControls.h"

namespace ug::form
{
/** A text button of a form: its label, what a click does, and a tip that is also its accessible description. It is shown in `page`. */
inline void setUpButton (juce::Component& page, StateButton& button, const juce::String& text, const juce::String& tip, std::function<void()> click)
{
    button.getText = [text] { return text; };
    button.onClick = std::move (click);
    button.setTooltip (tip);
    button.setDescription (tip);
    button.refresh();
    page.addAndMakeVisible (button);
}
} // namespace ug::form
