// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "SidePanel.h"

#include "Settings.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
// ---------------------------------------------------------------------------
// SlidePanel
// ---------------------------------------------------------------------------
class SlidePanel::Card : public juce::Component
{
public:
    void setPage (juce::Component* newPage, const juce::String& newTitle)
    {
        if (page != nullptr)
            removeChildComponent (page);

        page = newPage;
        title = newTitle;

        if (page != nullptr)
            addAndMakeVisible (*page);

        resized();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        UltraGateLookAndFeel::drawCard (g, getLocalBounds().toFloat(), title, ug::theme::accent);
    }

    void resized() override
    {
        if (page != nullptr)
            page->setBounds (getLocalBounds().reduced (12).withTrimmedTop (22));
    }

private:
    juce::Component* page = nullptr;
    juce::String title;
};

SlidePanel::SlidePanel() : card (std::make_unique<Card>())
{
    setWantsKeyboardFocus (true);
    addChildComponent (*card);   // visible once the panel is shown
    card->setVisible (true);
}

SlidePanel::~SlidePanel()
{
    juce::Desktop::getInstance().getAnimator().cancelAnimation (card.get(), false);
}

juce::Rectangle<int> SlidePanel::openBounds() const   { return { getWidth() - width, 0, width, getHeight() }; }
juce::Rectangle<int> SlidePanel::closedBounds() const { return { getWidth(), 0, width, getHeight() }; }

void SlidePanel::show (std::unique_ptr<juce::Component> pageToShow, const juce::String& panelTitle, int panelWidth)
{
    ++closeToken;   // cancels a pending close
    card->setPage (nullptr, {});
    page = std::move (pageToShow);
    title = panelTitle;
    width = panelWidth;

    const bool wasOpen = open;
    open = true;

    setVisible (true);
    toFront (false);

    card->setPage (page.get(), title);
    if (! wasOpen)
        card->setBounds (closedBounds());

    juce::Desktop::getInstance().getAnimator().animateComponent (card.get(), openBounds(), 1.0f, 160, false, 1.0, 1.0);
    grabKeyboardFocus();
}

void SlidePanel::hide()
{
    if (! open)
        return;

    open = false;
    const int token = ++closeToken;

    juce::Desktop::getInstance().getAnimator().animateComponent (card.get(), closedBounds(), 1.0f, 140, false, 1.0, 1.0);

    juce::Timer::callAfterDelay (170, [safe = juce::Component::SafePointer<SlidePanel> (this), token]
    {
        if (safe != nullptr && safe->closeToken == token && ! safe->open)
        {
            safe->setVisible (false);
            safe->card->setPage (nullptr, {});
            safe->page.reset();
        }
    });
}

void SlidePanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0x99000000));   // dims the main page behind the panel
}

void SlidePanel::resized()
{
    card->setBounds (open ? openBounds() : closedBounds());
}

void SlidePanel::mouseDown (const juce::MouseEvent& e)
{
    if (open && ! card->getBounds().contains (e.getPosition()))
        hide();
}

bool SlidePanel::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        hide();
        return true;
    }

    return false;
}
} // namespace ug
