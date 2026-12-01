// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

namespace ug
{
/** A panel that slides in from the right over the main page, with a dimmed backdrop. Clicking the backdrop, pressing
    Escape or calling hide() slides it away again. It shows one page (presets or settings) at a time. */
class SlidePanel : public juce::Component
{
public:
    SlidePanel();
    ~SlidePanel() override;

    /** Shows the page in a titled card that slides in. Replaces a page that is already showing. */
    void show (std::unique_ptr<juce::Component> pageToShow, const juce::String& panelTitle, int panelWidth);
    void hide();

    bool isOpen() const noexcept                   { return open; }
    const juce::String& getTitle() const noexcept  { return title; }
    juce::Component* getPage() noexcept            { return page.get(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    class Card;

    juce::Rectangle<int> openBounds() const;
    juce::Rectangle<int> closedBounds() const;

    std::unique_ptr<Card> card;
    std::unique_ptr<juce::Component> page;
    juce::String title;
    int width = 300;
    bool open = false;
    int closeToken = 0;
};
} // namespace ug
