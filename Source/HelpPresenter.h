// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "HelpViewer.h"

namespace ug
{
/** Where the help is: over the plug-in (a child of `owner`) or in a window of its own (POP OUT). It owns the viewer and the window, and keeps how the help was last used
    (Settings::helpPopOut, helpWindow) for the next time. Message thread only. */
class HelpPresenter
{
public:
    explicit HelpPresenter (juce::Component& owner);

    HelpViewer& viewer() noexcept { return *helpViewer; }
    const HelpViewer& viewer() const noexcept { return *helpViewer; }

    /** Puts the viewer in the owner (hidden, on top of what is there so far). */
    void addToOwner();
    /** Gives the viewer the owner's size, unless it is in its own window. */
    void fitToOwner();

    /** Over the plug-in and showing. */
    bool isOverlayVisible() const noexcept { return helpViewer->isVisible() && ! helpViewer->isWindowed(); }
    bool isWindowOpen() const noexcept { return helpWindow != nullptr; }
    bool isOpen() const noexcept { return helpViewer->isVisible(); }

    /** Opens the help on a page: in its own window when that is how it was last used (or it already is), over the plug-in otherwise. */
    void show (help::Kind kind, int page, bool bringToFront);

    /** Escape: closes the help if it is over the plug-in (one in its own window is closed from there). Returns true if it was. */
    bool closeIfOpen();

    /** POP OUT: the viewer moves into a window of its own, beside the plug-in the first time and where it was left after that. */
    void popOut();
    /** DOCK BACK: over the plug-in again. */
    void dockBack();
    /** Closes the help wherever it is. */
    void close();

private:
    /** Puts the viewer back inside the plug-in (hidden) when it is in its own window, and takes the window away. */
    void takeBack();

    juce::Component& owner;
    std::unique_ptr<HelpViewer> helpViewer;
    std::unique_ptr<HelpWindow> helpWindow;   // after the viewer, so that it goes first: the viewer is only borrowed by it

    JUCE_DECLARE_WEAK_REFERENCEABLE (HelpPresenter)
};
} // namespace ug
