// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "HelpViewer.h"
#include "HelpImages.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
namespace
{
constexpr float kBodySize = 13.5f;
constexpr int kScrollBar = 9;
constexpr int kContentsWidth = 214;
constexpr int kHeader = 48, kFooter = 46;

/** The text of a block as styled runs: **bold** (control names) in the accent colour, `code` in its pale partner. */
juce::AttributedString styled (const juce::String& markup, float size, juce::Colour base, bool allBold = false)
{
    juce::AttributedString text;
    text.setWordWrap (juce::AttributedString::byWord);
    text.setLineSpacing (2.0f);

    const auto normal = UltraGateLookAndFeel::uiFont (size, allBold);
    const auto bold = UltraGateLookAndFeel::uiFont (size, true);
    const juce::Font code (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size - 0.5f, juce::Font::plain));

    juce::String run;
    bool inBold = false, inCode = false;

    const auto flush = [&]
    {
        if (run.isEmpty())
            return;

        if (inCode)      text.append (run, code, ug::theme::accent);
        else if (inBold) text.append (run, bold, allBold ? base : ug::theme::accent);
        else             text.append (run, normal, base);

        run = {};
    };

    for (int i = 0; i < markup.length(); ++i)
    {
        if (markup[i] == '*' && i + 1 < markup.length() && markup[i + 1] == '*')
        {
            flush();
            inBold = ! inBold;
            ++i;
        }
        else if (markup[i] == '`')
        {
            flush();
            inCode = ! inCode;
        }
        else
        {
            run << markup.substring (i, i + 1);
        }
    }

    flush();
    return text;
}
} // namespace

// =====================================================================================================================================================
void HelpPageBody::setPage (const help::Page* newPage)
{
    page = newPage;
    layoutFor (juce::jmax (100, getWidth()));
}

int HelpPageBody::getNumPictures() const noexcept
{
    int n = 0;

    for (const auto& item : items)
        n += item.picture.isValid() ? 1 : 0;

    return n;
}

int HelpPageBody::layoutFor (int width)
{
    items.clear();
    sectionLayout = {};
    titleLayout = {};

    const float w = static_cast<float> (width);
    float y = 4.0f;

    if (page != nullptr)
    {
        sectionLayout.createLayout (styled (page->section, 10.5f, ug::theme::textDim, true), w);
        sectionBox = { 0.0f, y, w, sectionLayout.getHeight() };
        y = sectionBox.getBottom() + 3.0f;

        titleLayout.createLayout (styled (page->title, 23.0f, ug::theme::textPrimary, true), w);
        titleBox = { 0.0f, y, w, titleLayout.getHeight() };
        y = titleBox.getBottom() + 16.0f;

        for (const auto& block : page->blocks)
        {
            using Type = help::Block::Type;
            Item item;
            item.block = block;

            if (block.type == Type::image)
            {
                // a picture is made at twice the size: it is shown at half that, or smaller when the page is narrow
                item.picture = help::image (block.image);

                if (! item.picture.isValid())
                    continue;

                const float shownWidth = juce::jmin (w, static_cast<float> (item.picture.getWidth()) * 0.5f);
                const float shownHeight = shownWidth * static_cast<float> (item.picture.getHeight()) / static_cast<float> (item.picture.getWidth());
                item.fontHeight = 11.0f;
                item.layout.createLayout (styled (block.text, 11.0f, ug::theme::textDim), w);

                y += items.empty() ? 0.0f : 12.0f;
                item.pictureBox = { 0.0f, y, shownWidth, shownHeight };
                item.box = { 0.0f, y, w, shownHeight + 5.0f + item.layout.getHeight() };
                y = item.box.getBottom() + 4.0f;
                items.push_back (std::move (item));
                continue;
            }

            float indent = 0.0f, size = kBodySize, padding = 0.0f, before = 8.0f, after = 0.0f;
            auto colour = ug::theme::textPrimary;
            bool bold = false;

            switch (block.type)
            {
                case Type::heading:   size = 15.5f; colour = ug::theme::textPrimary; bold = true; before = 12.0f; after = -2.0f; break;   // white, not a colour: the control names in the text are the green ones
                case Type::bullet:    indent = 20.0f; before = 4.0f; break;
                case Type::numbered:  indent = 30.0f; before = 6.0f; break;
                case Type::tip:       size = 13.0f; colour = ug::theme::textSecondary; padding = 10.0f; before = 14.0f; after = 4.0f; break;
                case Type::paragraph:
                case Type::image:     break;
            }

            if (items.empty())
                before = 0.0f;

            item.fontHeight = size;
            item.layout.createLayout (styled (block.text, size, colour, bold), juce::jmax (40.0f, w - indent - padding * 2.0f));

            y += before;
            item.textX = indent + padding;
            item.box = { 0.0f, y, w, item.layout.getHeight() + padding * 2.0f };
            y = item.box.getBottom() + after;
            items.push_back (std::move (item));
        }
    }

    const int height = juce::roundToInt (y + 24.0f);
    setSize (width, height);
    repaint();
    return height;
}

void HelpPageBody::paint (juce::Graphics& g)
{
    if (page == nullptr)
        return;

    sectionLayout.draw (g, sectionBox);
    titleLayout.draw (g, titleBox);

    g.setColour (ug::theme::accent.withAlpha (0.8f));
    g.fillRect (juce::Rectangle<float> (0.0f, titleBox.getBottom() + 5.0f, 46.0f, 2.0f));

    for (const auto& item : items)
    {
        using Type = help::Block::Type;
        const auto& box = item.box;

        if (item.block.type == Type::image)
        {
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (item.picture, item.pictureBox);
            g.setColour (ug::theme::cardBorder);
            g.drawRoundedRectangle (item.pictureBox.expanded (0.5f), 3.0f, 1.0f);
            item.layout.draw (g, juce::Rectangle<float> (box.getX(), item.pictureBox.getBottom() + 5.0f, box.getWidth(), item.layout.getHeight()));
            continue;
        }

        if (item.block.type == Type::tip)
        {
            g.setColour (ug::theme::accent.withAlpha (0.12f));
            g.fillRoundedRectangle (box, 7.0f);
            g.setColour (ug::theme::accent);
            g.fillRoundedRectangle (box.withWidth (4.0f), 2.0f);
        }
        else if (item.block.type == Type::bullet)
        {
            g.setColour (ug::theme::accent);
            g.fillEllipse (box.getX() + 6.0f, box.getY() + item.fontHeight * 0.55f, 5.0f, 5.0f);
        }
        else if (item.block.type == Type::numbered)
        {
            g.setColour (ug::theme::accent);
            g.setFont (UltraGateLookAndFeel::uiFont (item.fontHeight, true));
            g.drawText (juce::String (item.block.number) + ".", juce::Rectangle<float> (box.getX(), box.getY(), 24.0f, item.fontHeight + 4.0f), juce::Justification::topRight, false);
        }

        const float pad = item.block.type == Type::tip ? 10.0f : 0.0f;
        item.layout.draw (g, juce::Rectangle<float> (box.getX() + item.textX, box.getY() + pad, box.getWidth() - item.textX - pad, box.getHeight() - pad * 2.0f));
    }
}

// =====================================================================================================================================================
void HelpContents::setDocument (const help::Document* newDocument)
{
    document = newDocument;
    rows.clear();
    current = hovered = -1;

    int y = 4;
    juce::String section;

    if (document != nullptr)
        for (size_t i = 0; i < document->pages.size(); ++i)
        {
            const auto& p = document->pages[i];

            if (p.section != section)
            {
                section = p.section;
                y += rows.empty() ? 0 : 8;
                rows.push_back ({ true, -1, section, { 0, y, getWidth(), 20 } });
                y += 20;
            }

            rows.push_back ({ false, static_cast<int> (i), p.title, { 0, y, getWidth(), 24 } });
            y += 24;
        }

    setSize (getWidth(), y + 8);
    repaint();
}

void HelpContents::setCurrent (int page)
{
    current = page;
    repaint();
}

int HelpContents::getNumPageRows() const noexcept
{
    int n = 0;
    for (const auto& r : rows)
        n += r.heading ? 0 : 1;
    return n;
}

juce::Rectangle<int> HelpContents::rowOfPage (int page) const
{
    for (const auto& r : rows)
        if (! r.heading && r.page == page)
            return r.bounds;

    return {};
}

int HelpContents::rowAt (juce::Point<int> p) const
{
    for (size_t i = 0; i < rows.size(); ++i)
        if (! rows[i].heading && rows[i].bounds.contains (p))
            return rows[i].page;

    return -1;
}

void HelpContents::mouseMove (const juce::MouseEvent& e)
{
    const int now = rowAt (e.getPosition());

    if (now != hovered)
    {
        hovered = now;
        repaint();
    }
}

void HelpContents::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

void HelpContents::mouseDown (const juce::MouseEvent& e)
{
    if (const int p = rowAt (e.getPosition()); p >= 0 && onPick)
        onPick (p);
}

void HelpContents::paint (juce::Graphics& g)
{
    for (const auto& r : rows)
    {
        if (r.heading)
        {
            g.setColour (ug::theme::textSecondary);
            g.setFont (UltraGateLookAndFeel::uiFont (10.5f, true));
            g.drawText (r.text, r.bounds.reduced (8, 0).withTrimmedTop (4), juce::Justification::centredLeft, true);
            continue;
        }

        const bool isCurrent = r.page == current;

        if (isCurrent || r.page == hovered)
        {
            g.setColour (ug::theme::accent.withAlpha (isCurrent ? 0.26f : 0.12f));
            g.fillRoundedRectangle (r.bounds.toFloat().reduced (3.0f, 1.0f), 5.0f);
        }

        g.setColour (isCurrent ? ug::theme::textPrimary : ug::theme::textSecondary);
        g.setFont (UltraGateLookAndFeel::uiFont (12.5f, isCurrent));
        g.drawText (r.text, r.bounds.reduced (14, 0), juce::Justification::centredLeft, true);
    }
}

// =====================================================================================================================================================
HelpViewer::HelpViewer (std::function<void()> closeRequested) : onClose (std::move (closeRequested))
{
    setWantsKeyboardFocus (true);
    setTitle ("Help");

    const auto setUp = [this] (StateButton& b, const juce::String& text, const juce::String& tip, std::function<void()> click)
    {
        b.getText = [text] { return text; };
        b.onClick = std::move (click);
        b.setTooltip (tip);
        b.fontHeight = 11.5f;
        addAndMakeVisible (b);
    };

    setUp (guideTab, "GUIDE", "What everything is for, in the order you meet it", [this] { setKind (help::Kind::guide); });
    setUp (tutorialTab, "TUTORIAL", "Short lessons to follow with the plug-in open", [this] { setKind (help::Kind::tutorial); });
    setUp (closeButton, "CLOSE", "Close the help (Esc)", [this] { if (onClose) onClose(); });
    setUp (popButton, "POP OUT", "", [this]
    {
        if (auto& action = windowed ? onDockBack : onPopOut)
            action();
    });
    setUp (backButton, "< BACK", "The page before this one (Left arrow)", [this] { back(); });
    setUp (nextButton, "NEXT >", "The next page (Right arrow)", [this] { next(); });

    guideTab.isLit = [this] { return kind == help::Kind::guide; };
    tutorialTab.isLit = [this] { return kind == help::Kind::tutorial; };
    guideTab.accessibleToggle = tutorialTab.accessibleToggle = true;
    popButton.getText = [this] { return juce::String (windowed ? "DOCK BACK" : "POP OUT"); };
    backButton.isButtonEnabled = [this] { return page > 0; };
    nextButton.isButtonEnabled = [this] { return page + 1 < getNumPages(); };

    contents.onPick = [this] (int p) { goTo (p); };
    contents.setSize (kContentsWidth - kScrollBar, 10);
    contentsView.setViewedComponent (&contents, false);
    contentsView.setScrollBarThickness (kScrollBar);
    contentsView.setScrollBarsShown (true, false);
    contentsView.setTitle ("Contents");
    addAndMakeVisible (contentsView);

    pageView.setViewedComponent (&body, false);
    pageView.setScrollBarThickness (kScrollBar);
    pageView.setScrollBarsShown (true, false);
    pageView.setTitle ("Page");
    addAndMakeVisible (pageView);

    setKind (help::Kind::guide);
}

int HelpViewer::getNumPages() const noexcept
{
    return static_cast<int> (help::document (kind).pages.size());
}

void HelpViewer::show (help::Kind newKind, int newPage)
{
    setKind (newKind, newPage);
    setVisible (true);

    if (! windowed)
    {
        toFront (true);
        grabKeyboardFocus();
    }
}

bool HelpViewer::showTopic (const juce::String& id)
{
    const int found = help::findPage (help::Kind::guide, id);
    show (help::Kind::guide, juce::jmax (0, found));
    return found >= 0;
}

void HelpViewer::setKind (help::Kind newKind, int newPage)
{
    kind = newKind;
    contents.setDocument (&help::document (kind));
    goTo (newPage);
}

void HelpViewer::setWindowed (bool inItsOwnWindow)
{
    if (windowed == inItsOwnWindow)
        return;

    windowed = inItsOwnWindow;
    resized();
    refreshButtons();
    repaint();
}

void HelpViewer::goTo (int newPage)
{
    page = juce::jlimit (0, juce::jmax (0, getNumPages() - 1), newPage);
    contents.setCurrent (page);

    // keep the page's row in view in the contents
    const auto row = contents.rowOfPage (page);

    if (! row.isEmpty())
    {
        const int top = contentsView.getViewPositionY(), bottom = top + contentsView.getMaximumVisibleHeight();

        if (row.getY() < top + 24)
            contentsView.setViewPosition (0, juce::jmax (0, row.getY() - 28));
        else if (row.getBottom() > bottom)
            contentsView.setViewPosition (0, row.getBottom() - contentsView.getMaximumVisibleHeight() + 8);
    }

    layoutPage();
    pageView.setViewPosition (0, 0);
    refreshButtons();
    repaint();
}

void HelpViewer::layoutPage()
{
    const auto& pages = help::document (kind).pages;
    body.setPage (page < static_cast<int> (pages.size()) ? &pages[static_cast<size_t> (page)] : nullptr);
    body.layoutFor (juce::jmax (100, pageView.getWidth() - kScrollBar));   // the scrollbar of a long page takes its width, so it is always kept free
}

void HelpViewer::refreshButtons()
{
    for (auto* b : { &guideTab, &tutorialTab, &closeButton, &popButton, &backButton, &nextButton })
        b->refresh();

    popButton.setTooltip (windowed ? "Put the help back over the plug-in"
                                   : "Move the help into a window of its own, to put beside the plug-in or on another screen");
}

void HelpViewer::scrollPageBy (int pixels)
{
    pageView.setViewPosition (0, juce::jlimit (0, juce::jmax (0, body.getHeight() - pageView.getMaximumVisibleHeight()), pageView.getViewPositionY() + pixels));
}

void HelpViewer::resized()
{
    // over the plug-in: a card with a margin round it; in its own window: the whole viewer
    card = windowed ? getLocalBounds() : getLocalBounds().reduced (44, 32);

    auto r = card;
    auto header = r.removeFromTop (kHeader).reduced (14, 10);
    guideTab.setBounds (header.removeFromLeft (110).withHeight (28));
    header.removeFromLeft (8);
    tutorialTab.setBounds (header.removeFromLeft (110).withHeight (28));

    closeButton.setVisible (! windowed);

    if (! windowed)
    {
        closeButton.setBounds (header.removeFromRight (90).withHeight (28));
        header.removeFromRight (8);
    }

    popButton.setBounds (header.removeFromRight (windowed ? 100 : 90).withHeight (28));

    auto footer = r.removeFromBottom (kFooter).reduced (14, 9);
    auto left = r.removeFromLeft (kContentsWidth + 10).withTrimmedLeft (10).withTrimmedBottom (8);
    contentsView.setBounds (left);
    contents.setSize (contentsView.getMaximumVisibleWidth(), contents.getHeight());
    contents.setDocument (&help::document (kind));
    contents.setCurrent (page);

    backButton.setBounds (footer.removeFromLeft (110).translated (kContentsWidth + 6, 0));
    nextButton.setBounds (footer.removeFromRight (110));
    pageView.setBounds (r.reduced (16, 0).withTrimmedBottom (4).withTrimmedTop (2));

    layoutPage();
    refreshButtons();
}

void HelpViewer::paint (juce::Graphics& g)
{
    if (windowed)
    {
        g.fillAll (ug::theme::card);
    }
    else
    {
        g.fillAll (juce::Colour (0xe6101318));
        UltraGateLookAndFeel::drawCard (g, card.toFloat(), {}, ug::theme::accent);
    }

    // the line under the header and the one over the buttons, and the one between the contents and the page
    g.setColour (ug::theme::cardBorder);
    g.drawHorizontalLine (card.getY() + kHeader, static_cast<float> (card.getX() + 10), static_cast<float> (card.getRight() - 10));
    g.drawHorizontalLine (card.getBottom() - kFooter, static_cast<float> (card.getX() + 10), static_cast<float> (card.getRight() - 10));
    g.drawVerticalLine (contentsView.getRight() + 6, static_cast<float> (card.getY() + 56), static_cast<float> (card.getBottom() - 54));

    // "page 3 of 24" between the buttons
    g.setColour (ug::theme::textDim);
    g.setFont (UltraGateLookAndFeel::uiFont (11.5f));
    g.drawText ("Page " + juce::String (page + 1) + " of " + juce::String (getNumPages()),
                juce::Rectangle<int> (backButton.getRight(), backButton.getY(), nextButton.getX() - backButton.getRight(), backButton.getHeight()), juce::Justification::centred, false);
}

void HelpViewer::mouseDown (const juce::MouseEvent& e)
{
    if (! windowed && ! card.contains (e.getPosition()) && onClose)
        onClose();
}

bool HelpViewer::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (onClose)
            onClose();
        return true;
    }

    if (key == juce::KeyPress::rightKey)    { next(); return true; }
    if (key == juce::KeyPress::leftKey)     { back(); return true; }
    if (key == juce::KeyPress::downKey)     { scrollPageBy (44); return true; }
    if (key == juce::KeyPress::upKey)       { scrollPageBy (-44); return true; }
    if (key == juce::KeyPress::pageDownKey) { scrollPageBy (pageView.getMaximumVisibleHeight() * 9 / 10); return true; }
    if (key == juce::KeyPress::pageUpKey)   { scrollPageBy (-pageView.getMaximumVisibleHeight() * 9 / 10); return true; }
    if (key == juce::KeyPress::homeKey)     { goTo (0); return true; }
    if (key == juce::KeyPress::endKey)      { goTo (getNumPages() - 1); return true; }

    return false;
}

// =====================================================================================================================================================
HelpWindow::HelpWindow (std::function<void()> closeRequested)
    : juce::DocumentWindow ("UltraGate help", ug::theme::card, juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton),
      onClose (std::move (closeRequested))
{
    setUsingNativeTitleBar (true);
    setResizable (true, true);
    setResizeLimits (kMinWidth, kMinHeight, 1600, 1600);
}

HelpWindow::~HelpWindow()
{
    clearContentComponent();   // the viewer is the plug-in's, not the window's
    setLookAndFeel (nullptr);
}

void HelpWindow::closeButtonPressed()
{
    if (onClose)
        onClose();
}

juce::String HelpWindow::getState()
{
    return getWindowStateAsString();
}

void HelpWindow::place (const juce::String& state, juce::Rectangle<int> pluginBounds)
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();

    if (state.isNotEmpty())
    {
        restoreWindowStateFromString (state);

        // only where it can be seen: a screen that is not there any more (or a window that is mostly off it) starts over beside the plug-in
        const auto where = getBounds();
        const auto* display = displays.getDisplayForRect (where);

        if (display != nullptr && display->userArea.getIntersection (where).getWidth() > 200 && display->userArea.getIntersection (where).getHeight() > 120)
            return;
    }

    const auto area = displays.getDisplayForRect (pluginBounds, true)->userArea;
    const int w = juce::jmin (kDefaultWidth, area.getWidth()), h = juce::jlimit (kMinHeight + 140, area.getHeight(), juce::jmax (pluginBounds.getHeight(), 560));
    int x = pluginBounds.getRight() + 8;

    if (x + w > area.getRight())
        x = pluginBounds.getX() - w - 8;

    if (x < area.getX())
        x = area.getRight() - w;   // no room at either side: over the edge of the plug-in

    setBounds (x, juce::jlimit (area.getY(), juce::jmax (area.getY(), area.getBottom() - h), pluginBounds.getY()), w, h);
}
} // namespace ug
