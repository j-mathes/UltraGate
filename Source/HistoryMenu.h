// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "UltraGateLookAndFeel.h"

namespace ug
{
/** One entry of the UNDO / REDO list. It is drawn by hand so that the menu can tell which entry is highlighted. */
class HistoryEntry : public juce::PopupMenu::CustomComponent
{
public:
    explicit HistoryEntry (juce::String entryText) : text (std::move (entryText)) {}

    void getIdealSize (int& width, int& height) override
    {
        width = juce::jmax (220, juce::GlyphArrangement::getStringWidthInt (UltraGateLookAndFeel::bodyFont(), text) + 28);
        height = 24;
    }

    void paint (juce::Graphics& g) override
    {
        if (isItemHighlighted())
        {
            g.setColour (ug::theme::accent.withAlpha (0.25f));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f, 1.0f), 4.0f);
        }

        g.setColour (ug::theme::textPrimary);
        g.setFont (UltraGateLookAndFeel::bodyFont());
        g.drawText (text, getLocalBounds().reduced (12, 0), juce::Justification::centredLeft, true);
    }

    bool highlighted() const noexcept { return isItemHighlighted(); }

private:
    juce::String text;
};

/** The box at the top of the UNDO / REDO list that says what picking the highlighted entry would change. */
class HistoryPreview : public juce::PopupMenu::CustomComponent
{
public:
    static constexpr int kLines = 7;

    HistoryPreview() : juce::PopupMenu::CustomComponent (false)
    {
        setLines ({ "Move over an entry, or use the arrow keys, to see what picking it changes." });
    }

    void setLines (juce::StringArray newLines)
    {
        lines = std::move (newLines);
        repaint();
    }

    void getIdealSize (int& width, int& height) override
    {
        width = 320;
        height = 12 + kLines * 16;
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (4.0f, 3.0f);
        g.setColour (ug::theme::cellOff);
        g.fillRoundedRectangle (area, 5.0f);

        for (int i = 0; i < lines.size() && i < kLines; ++i)
        {
            g.setColour (i == 0 && lines.size() > 1 ? ug::theme::accent : ug::theme::textPrimary);
            g.setFont (UltraGateLookAndFeel::uiFont (11.0f, i == 0 && lines.size() > 1));
            g.drawText (lines[i], juce::Rectangle<int> (12, 8 + i * 16, getWidth() - 24, 16), juce::Justification::centredLeft, true);
        }
    }

private:
    juce::StringArray lines;
};

/** Watches which entry of an open list is highlighted (the menu has no callback for it) and reports changes. */
class HistoryWatcher : private juce::Timer
{
public:
    HistoryWatcher (std::vector<juce::ReferenceCountedObjectPtr<HistoryEntry>> entriesToWatch, std::function<void (int)> onChange)
        : entries (std::move (entriesToWatch)), changed (std::move (onChange)) {}

    ~HistoryWatcher() override { stopTimer(); }

    void start() { startTimerHz (15); }
    void stop()  { stopTimer(); }

private:
    void timerCallback() override
    {
        int highlighted = -1;
        for (size_t i = 0; i < entries.size(); ++i)
            if (entries[i]->highlighted())
            {
                highlighted = static_cast<int> (i);
                break;
            }

        if (highlighted != last)
        {
            last = highlighted;
            changed (highlighted);
        }
    }

    std::vector<juce::ReferenceCountedObjectPtr<HistoryEntry>> entries;
    std::function<void (int)> changed;
    int last = -2;
};
} // namespace ug
