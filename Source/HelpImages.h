// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <juce_graphics/juce_graphics.h>

namespace ug::help
{
/** The pictures of the help (resources/help/<name>.png, embedded in the plug-in). They are crops of the real plug-in, taken at twice the size by
    `UltraGateSmokeTest --help-images <folder>` with the control the page talks about outlined, so they always show the current look.
    A name without a picture gives an invalid image; the viewer then draws nothing. */
juce::Image image (const juce::String& name);

/** The names of all embedded pictures (for the tests). */
juce::StringArray imageNames();
} // namespace ug::help
