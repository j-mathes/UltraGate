// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "HelpPresenter.h"

#include "Settings.h"

namespace ug
{
HelpPresenter::HelpPresenter (juce::Component& ownerComponent)
    : owner (ownerComponent)
{
    helpViewer = std::make_unique<HelpViewer> ([this] { close(); });

    // the buttons ask, and it is done once their own click is finished (the viewer moves while it is being pressed otherwise)
    helpViewer->onPopOut = [safe = juce::WeakReference<HelpPresenter> (this)]
    {
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->popOut(); });
    };
    helpViewer->onDockBack = [safe = juce::WeakReference<HelpPresenter> (this)]
    {
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->dockBack(); });
    };
}

void HelpPresenter::addToOwner()
{
    owner.addChildComponent (*helpViewer);
}

void HelpPresenter::fitToOwner()
{
    if (helpViewer->getParentComponent() == &owner)   // not while it is in its own window
        helpViewer->setBounds (owner.getLocalBounds());
}

void HelpPresenter::takeBack()
{
    if (helpWindow == nullptr)
        return;

    Settings::setHelpWindow (helpWindow->getState());
    helpWindow->clearContentComponent();
    helpWindow.reset();
    owner.addChildComponent (*helpViewer);
    helpViewer->setWindowed (false);
    helpViewer->setBounds (owner.getLocalBounds());
}

void HelpPresenter::close()
{
    takeBack();   // how it was last used (over the plug-in or in its own window) is kept for the next time
    helpViewer->setVisible (false);
    owner.grabKeyboardFocus();
}

void HelpPresenter::popOut()
{
    if (helpWindow != nullptr)
        return;

    helpWindow = std::make_unique<HelpWindow> ([safe = juce::WeakReference<HelpPresenter> (this)]
    {
        // the window is closed from its own button: do it after that has finished
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->close(); });
    });
    helpWindow->setLookAndFeel (&owner.getLookAndFeel());
    helpViewer->setWindowed (true);
    helpWindow->setContentNonOwned (helpViewer.get(), false);   // takes it out of the plug-in
    helpViewer->setVisible (true);
    helpWindow->place (Settings::helpWindow(), owner.getScreenBounds());
    helpWindow->setVisible (true);
    helpWindow->toFront (true);
    Settings::setHelpPopOut (true);
}

void HelpPresenter::dockBack()
{
    if (helpWindow == nullptr)
        return;

    takeBack();
    Settings::setHelpPopOut (false);
    helpViewer->show (helpViewer->getKind(), helpViewer->getPage());
}

bool HelpPresenter::closeIfOpen()
{
    if (! isOverlayVisible())
        return false;

    close();
    return true;
}

void HelpPresenter::show (help::Kind kind, int page, bool bringToFront)
{
    if (helpWindow == nullptr && Settings::helpPopOut())
        popOut();

    if (helpWindow != nullptr)
    {
        helpViewer->setKind (kind, page);
        helpWindow->setVisible (true);

        if (bringToFront)
            helpWindow->toFront (true);
    }
    else
    {
        helpViewer->show (kind, page);
    }
}
} // namespace ug
