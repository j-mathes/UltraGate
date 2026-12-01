// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <juce_core/juce_core.h>

class UltraGateAudioProcessor;

namespace ug::report
{
/** The debug report (SETTINGS > HELP > SAVE DEBUG REPORT): everything about how this instance of UltraGate is set up right now, for bug reports and for
    checking what a session really holds. It is made as a JSON file (for tools and diffs) and a formatted HTML page (for people), from the same data.

    It holds the plug-in and the host, the timing the last block ran on, the loaded preset (with what differs from it, which is what the * means), every
    setting (parameters, patterns, macros, the morph and the animator), the options, the library's banks and the undo history. It holds **no** license
    key, user name, computer name or file path beyond the preset's place in the presets folder, so it can be shared. Message thread only. */
constexpr int kReportVersion = 1;

/** The report as data (see the JSON file for its shape). Reads the processor; changes nothing. */
juce::var build (UltraGateAudioProcessor& processor);

/** The JSON file's text: indented, UTF-8, in the order the sections are built. */
juce::String toJsonText (const juce::var& report);

/** The formatted page: one self-contained HTML file (its own style, no scripts, no links out) that ends with the JSON in a collapsed block. */
juce::String toHtml (const juce::var& report, const juce::String& jsonText);

/** "UltraGate-report-20261129-153012": what the save dialog suggests (no extension). */
juce::String suggestedName();

struct Result
{
    bool ok = false;
    juce::File jsonFile, htmlFile;
    juce::String error;
};

/** Writes `<name>.json` and `<name>.html` next to each other. `baseFile` is the file the user chose: a `.json`, `.html` or `.htm` extension is dropped and the two are
    added, any other text after a dot stays in the name ("Report 11.29" gives "Report 11.29.json"). The folder is made when it is missing. Both files are written
    through a temporary file, so a failure never leaves half a report; if either cannot be written `ok` is false and `error` says which. */
Result write (UltraGateAudioProcessor& processor, const juce::File& baseFile);
} // namespace ug::report
