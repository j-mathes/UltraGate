// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>
#include "HelpContent.h"
#include "ParamControls.h"

namespace ug
{
/** One page of help, laid out for a width: its section, title and blocks (HelpContent.h) as text that wraps, and its pictures scaled to fit. */
class HelpPageBody : public juce::Component
{
public:
    /** Sets the page (nullptr for none) and lays it out for the current width. */
    void setPage (const help::Page* newPage);

    /** Lays the page out for a width and sets the component's size to it; returns the height. */
    int layoutFor (int width);

    /** How many pictures the page shows (those that exist). */
    int getNumPictures() const noexcept;

    void paint (juce::Graphics&) override;

private:
    struct Item
    {
        help::Block block;
        juce::TextLayout layout;
        juce::Rectangle<float> box;   // the item's whole area, including the indent
        float textX = 0.0f;           // where the text starts, inside box
        float fontHeight = 13.0f;
        juce::Image picture;          // a picture: the image, drawn in `pictureBox`, with the caption (layout) under it
        juce::Rectangle<float> pictureBox;
    };

    const help::Page* page = nullptr;
    std::vector<Item> items;
    juce::TextLayout sectionLayout, titleLayout;
    juce::Rectangle<float> sectionBox, titleBox;
};

/** The contents: the pages of the document under their section headings; the current page is lit and a click goes to a page. */
class HelpContents : public juce::Component
{
public:
    std::function<void (int)> onPick;

    void setDocument (const help::Document* newDocument);
    void setCurrent (int page);

    /** Where a page's row is (for scrolling it into view). */
    juce::Rectangle<int> rowOfPage (int page) const;
    int getNumRows() const noexcept { return static_cast<int> (rows.size()); }
    int getNumPageRows() const noexcept;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    struct Row
    {
        bool heading = false;
        int page = -1;
        juce::String text;
        juce::Rectangle<int> bounds;
    };

    int rowAt (juce::Point<int>) const;

    const help::Document* document = nullptr;
    std::vector<Row> rows;
    int current = -1, hovered = -1;
};

/** The help: a contents list on the left, one page on the right (it scrolls when it is long) and BACK / NEXT under it. It shows the GUIDE or the TUTORIAL
    (HelpContent.h); the tabs at the top switch between them. Keys: Left / Right turn the page, Up / Down and PageUp / PageDown scroll it, Home and End go to
    the first and last page, Escape closes.

    It has two places. Over the plug-in (the default) it is a card on a dimmed backdrop; Escape, CLOSE or a click outside the card close it. **POP OUT** moves it
    into a window of its own (HelpWindow) that can be put beside the plug-in or on another screen, so the help and the plug-in can both be used; there the
    whole viewer is the page, and **DOCK BACK** puts it back over the plug-in. The owner moves it (`onPopOut`, `onDockBack`); `setWindowed` only says how it looks. */
class HelpViewer : public juce::Component
{
public:
    explicit HelpViewer (std::function<void()> closeRequested);

    std::function<void()> onPopOut, onDockBack;

    /** Opens the viewer on a page of a document and gives it the keyboard (not when it is in its own window: that is not where the user is working). */
    void show (help::Kind kind, int page = 0);
    /** Opens the GUIDE at the page with this id; false (and the first page) if there is none. */
    bool showTopic (const juce::String& id);

    help::Kind getKind() const noexcept { return kind; }
    int getPage() const noexcept { return page; }
    int getNumPages() const noexcept;

    void setKind (help::Kind newKind, int newPage = 0);
    void goTo (int newPage);
    void next() { goTo (page + 1); }
    void back() { goTo (page - 1); }

    bool isWindowed() const noexcept { return windowed; }
    void setWindowed (bool inItsOwnWindow);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

    // for the tests
    StateButton& getBackButton() noexcept { return backButton; }
    StateButton& getNextButton() noexcept { return nextButton; }
    StateButton& getCloseButton() noexcept { return closeButton; }
    StateButton& getPopButton() noexcept { return popButton; }
    StateButton& getTabButton (help::Kind k) noexcept { return k == help::Kind::guide ? guideTab : tutorialTab; }
    HelpContents& getContents() noexcept { return contents; }
    HelpPageBody& getBody() noexcept { return body; }
    juce::Viewport& getPageView() noexcept { return pageView; }
    juce::Viewport& getContentsView() noexcept { return contentsView; }
    juce::Rectangle<int> getCard() const noexcept { return card; }

private:
    void refreshButtons();
    void layoutPage();
    void scrollPageBy (int pixels);

    std::function<void()> onClose;
    help::Kind kind = help::Kind::guide;
    int page = 0;
    bool windowed = false;
    juce::Rectangle<int> card;

    StateButton guideTab, tutorialTab, closeButton, popButton, backButton, nextButton;
    HelpContents contents;
    HelpPageBody body;
    juce::Viewport contentsView, pageView;
};

/** The window the help pops out into: a normal, resizable window with the viewer as its content (the viewer belongs to the plug-in, which puts it in and takes it
    out again). It remembers where it was (getState / Settings::helpWindow) and, the first time, opens beside the plug-in. Closing it calls `closeRequested`. */
class HelpWindow : public juce::DocumentWindow
{
public:
    explicit HelpWindow (std::function<void()> closeRequested);
    ~HelpWindow() override;

    void closeButtonPressed() override;

    /** The position and size as text, to keep. */
    juce::String getState();

    /** Puts the window where `state` says it was (when that is on a screen), or else beside `pluginBounds` (screen coordinates), on the side that has room. */
    void place (const juce::String& state, juce::Rectangle<int> pluginBounds);

    static constexpr int kDefaultWidth = 620, kMinWidth = 520, kMinHeight = 380;

private:
    std::function<void()> onClose;
    juce::TooltipWindow tooltips { this, 700 };   // this window is not inside the plug-in's, so its buttons need their own
};
} // namespace ug
