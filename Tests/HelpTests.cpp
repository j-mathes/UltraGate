// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
// ---- the debug report (0.45.0) ---------------------------------------------------------------------------------------------------------
void testDebugReport (const TestEnv& env)
{
    const auto& presetFolder = env.presetFolder;

    const auto previousFolder = ug::PresetLibrary::getFolder();
    const auto folder = presetFolder.getSiblingFile (presetFolder.getFileName() + "_report");
    folder.deleteRecursively();
    ug::PresetLibrary::setFolderOverride (folder.getChildFile ("Library"));
    ug::PresetLibrary::ensureFolder();

    const auto occurrences = [] (const juce::String& text, const juce::String& what)
    {
        int count = 0;
        for (int at = text.indexOf (what); at >= 0; at = text.indexOf (at + 1, what))
            ++count;
        return count;
    };
    const auto differenceIds = [] (const juce::var& report)
    {
        juce::StringArray ids;
        for (const auto& d : *report["preset"]["differences"].getArray())
            ids.add (d["id"].toString());
        return ids;
    };

    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);

    // no preset loaded: the shape of the data, every raw value, and a comparison with the defaults
    auto data = ug::report::build (proc);
    CHECK (data["format"].toString() == "ultragate-report" && static_cast<int> (data["reportVersion"]) == ug::report::kReportVersion);
    CHECK (static_cast<int> (data["plugin"]["parameters"]) == ug::kNumParams && data["plugin"]["version"].toString() == juce::String (JucePlugin_VersionString));
    CHECK (data["rawValues"].getDynamicObject() != nullptr && data["rawValues"].getDynamicObject()->getProperties().size() == ug::kNumParams);
    CHECK (! static_cast<bool> (data["preset"]["loaded"]) && data["preset"]["name"].toString() == "Init" && ! static_cast<bool> (data["preset"]["modified"]));
    CHECK (differenceIds (data).isEmpty() && data["patterns"]["patterns"].getArray()->size() == ug::kNumPatterns);
    CHECK (data["parameters"].getArray()->size() > 60 && data["parameters"].getArray()->size() < ug::kNumParams - 256);

    bool rawMatches = true;
    for (int i = 0; i < ug::kNumParams; ++i)
        rawMatches = rawMatches && std::abs (static_cast<double> (data["rawValues"].getProperty (juce::Identifier (ug::paramId (i)), 0.0)) - static_cast<double> (getParam (proc, i))) < 1.0e-3;
    CHECK (rawMatches);

    for (const auto& pattern : *data["patterns"]["patterns"].getArray())
        CHECK (pattern["steps"].toString().length() == ug::kMaxSteps && pattern["ties"].toString().length() == ug::kMaxSteps);

    // a loaded preset with awkward text in its details, then a change
    ug::PresetMeta meta;
    meta.author = "A <b>& \"B\"";
    meta.description = "<script>alert(\"x\")</script> & more";
    meta.tags = juce::StringArray ({ "one", "<two>" });
    CHECK (proc.savePreset ({ "Reports", "Awkward & 1" }, &meta));
    data = ug::report::build (proc);
    CHECK (static_cast<bool> (data["preset"]["loaded"]) && data["preset"]["bank"].toString() == "Reports" && static_cast<bool> (data["preset"]["fileFound"]));
    CHECK (data["preset"]["file"].toString().containsIgnoreCase ("Awkward") && ! data["preset"]["file"].toString().containsAnyOf (":"));
    CHECK (differenceIds (data).isEmpty() && ! static_cast<bool> (data["preset"]["modified"]));

    setParam (proc, ug::idx::gateGain, 0.37f);
    setParam (proc, ug::idx::chain (0, ug::idx::filterCutoff), 0.81f);
    data = ug::report::build (proc);
    const auto ids = differenceIds (data);
    CHECK (static_cast<bool> (data["preset"]["modified"]) == proc.isProgramModified() && proc.isProgramModified());
    CHECK (ids.size() == 2 && ids.contains (ug::paramId (ug::idx::gateGain)) && ids.contains (ug::paramId (ug::idx::chain (0, ug::idx::filterCutoff))));

    // the page: nothing from the preset's text is markup, the tags balance, and no script is in it
    const auto json = ug::report::toJsonText (data);
    const auto html = ug::report::toHtml (data, json);
    CHECK (! html.contains ("<script") && ! html.contains ("<b>&") && html.contains ("&lt;script&gt;") && html.contains ("Awkward &amp; 1"));
    CHECK (html.startsWith ("<!DOCTYPE html>") && html.contains ("</html>"));

    for (const char* tag : { "section", "table", "details", "main", "ol", "tbody", "thead" })
        CHECK (occurrences (html, "<" + juce::String (tag) + ">") + occurrences (html, "<" + juce::String (tag) + " ") == occurrences (html, "</" + juce::String (tag) + ">"));

    // nothing that identifies the person or the computer, or where things are on the disk
    const auto logon = juce::SystemStats::getLogonName(), computer = juce::SystemStats::getComputerName();
    CHECK (! json.contains (folder.getFullPathName()) && ! html.contains (folder.getFullPathName()) && ! json.contains (juce::String (folder.getFullPathName()).replace ("\\", "\\\\")));
    CHECK (logon.length() < 4 || ! json.containsIgnoreCase (logon));
    CHECK (computer.length() < 4 || ! json.replace (data["system"]["cpu"].toString(), "").containsIgnoreCase (computer));   // a CPU can be called "Ryzen"
    CHECK (! json.containsIgnoreCase ("license.key"));

    // write(): both files, the extension rules, a missing folder, and failures
    const auto out = folder.getChildFile ("out").getChildFile ("deeper");
    auto result = ug::report::write (proc, out.getChildFile ("Report 11.29.html"));
    CHECK (result.ok && result.error.isEmpty() && result.jsonFile.getFileName() == "Report 11.29.json" && result.htmlFile.getFileName() == "Report 11.29.html");
    CHECK (result.jsonFile.existsAsFile() && result.htmlFile.existsAsFile());

    const auto written = juce::JSON::parse (result.jsonFile.loadFileAsString());
    CHECK (written["format"].toString() == "ultragate-report" && written["rawValues"].getDynamicObject()->getProperties().size() == ug::kNumParams);
    CHECK (result.htmlFile.loadFileAsString().contains ("Awkward &amp; 1") && result.htmlFile.getSize() > 20000);

    result = ug::report::write (proc, out.getChildFile ("Plain.JSON"));
    CHECK (result.ok && result.jsonFile.getFileName() == "Plain.json" && result.htmlFile.getFileName() == "Plain.html");
    result = ug::report::write (proc, out.getChildFile ("Name.htm"));
    CHECK (result.ok && result.jsonFile.getFileName() == "Name.json" && out.getChildFile ("Name.html").existsAsFile());
    result = ug::report::write (proc, out.getChildFile ("NoExtension"));
    CHECK (result.ok && out.getChildFile ("NoExtension.json").existsAsFile() && out.getChildFile ("NoExtension.html").existsAsFile());
    result = ug::report::write (proc, out.getChildFile (".json"));
    CHECK (! result.ok && result.error.isNotEmpty());

    const auto blocker = folder.getChildFile ("blocker");
    blocker.replaceWithText ("a file where a folder is needed");
    result = ug::report::write (proc, blocker.getChildFile ("sub").getChildFile ("Report.html"));
    CHECK (! result.ok && result.error.isNotEmpty() && ! blocker.getChildFile ("sub").exists());

    ug::PresetLibrary::setFolderOverride (previousFolder);
    folder.deleteRecursively();
}

// the markup
void testHelpMarkup ()
{
    namespace H = ug::help;

    const auto blocks = H::parse ("First line\nsecond line.\n\n## Heading\n- A **bold** bullet\n  that goes on\n- Another\n1. One\n2. Two `code`\n> A tip\n> over two lines\n\nLast.");
    CHECK (blocks.size() == 8);
    CHECK (blocks.size() == 8 && blocks[0].type == H::Block::Type::paragraph && blocks[0].text == "First line second line.");
    CHECK (blocks.size() == 8 && blocks[1].type == H::Block::Type::heading && blocks[1].text == "Heading");
    CHECK (blocks.size() == 8 && blocks[2].type == H::Block::Type::bullet && blocks[2].text == "A **bold** bullet that goes on" && H::plain (blocks[2].text) == "A bold bullet that goes on");
    CHECK (blocks.size() == 8 && blocks[3].type == H::Block::Type::bullet && blocks[3].text == "Another");
    CHECK (blocks.size() == 8 && blocks[4].type == H::Block::Type::numbered && blocks[4].number == 1 && blocks[5].number == 2 && H::plain (blocks[5].text) == "Two code");
    CHECK (blocks.size() == 8 && blocks[6].type == H::Block::Type::tip && blocks[6].text == "A tip over two lines");
    CHECK (blocks.size() == 8 && blocks[7].type == H::Block::Type::paragraph && blocks[7].text == "Last.");
    CHECK (H::parse ("1.5 is a paragraph, 2020. so is this").size() == 1 && H::parse ("1.5 is a paragraph")[0].type == H::Block::Type::paragraph);
    CHECK (H::parse ("").empty());
}

// the viewer on its own
void testHelpViewer ()
{
    namespace H = ug::help;

    int closed = 0;
    ug::HelpViewer viewer ([&closed] { ++closed; });
    viewer.setBounds (0, 0, 802, 598);
    const auto pages = viewer.getNumPages();

    CHECK (viewer.getKind() == H::Kind::guide && viewer.getPage() == 0 && pages == static_cast<int> (H::document (H::Kind::guide).pages.size()));
    CHECK (! viewer.getBackButton().isEnabledNow() && viewer.getNextButton().isEnabledNow());
    CHECK (viewer.getTabButton (H::Kind::guide).isLitNow() && ! viewer.getTabButton (H::Kind::tutorial).isLitNow());

    // everything is inside the card and nothing overlaps
    {
        const auto card = viewer.getCard();
        std::vector<juce::Rectangle<int>> parts;
        bool inside = true;
        for (auto* child : viewer.getChildren())
            if (child->isVisible())
            {
                inside = inside && card.contains (child->getBounds());
                for (const auto& other : parts)
                    inside = inside && ! other.intersects (child->getBounds());
                parts.push_back (child->getBounds());
            }
        CHECK (inside && ! card.isEmpty());
    }

    // the contents lists every page under its section, and the page fits the width (it scrolls down, never sideways)
    CHECK (viewer.getContents().getNumPageRows() == pages && viewer.getContents().getNumRows() > pages);
    CHECK (viewer.getBody().getWidth() <= viewer.getPageView().getMaximumVisibleWidth() && viewer.getBody().getHeight() > 100);

    viewer.next();
    CHECK (viewer.getPage() == 1 && viewer.getBackButton().isEnabledNow());
    viewer.back();
    viewer.back();
    CHECK (viewer.getPage() == 0);
    viewer.goTo (pages + 10);
    CHECK (viewer.getPage() == pages - 1 && ! viewer.getNextButton().isEnabledNow());
    viewer.goTo (-3);
    CHECK (viewer.getPage() == 0);

    // a click in the contents goes to the page; a new page starts at the top
    {
        const auto row = viewer.getContents().rowOfPage (5);
        CHECK (! row.isEmpty());
        viewer.getPageView().setViewPosition (0, 40);
        viewer.getContents().onPick (5);
        CHECK (viewer.getPage() == 5 && viewer.getPageView().getViewPositionY() == 0);
    }

    // the tabs
    viewer.getTabButton (H::Kind::tutorial).trigger();
    CHECK (viewer.getKind() == H::Kind::tutorial && viewer.getPage() == 0 && viewer.getNumPages() == static_cast<int> (H::document (H::Kind::tutorial).pages.size()));
    CHECK (viewer.getTabButton (H::Kind::tutorial).isLitNow() && ! viewer.getTabButton (H::Kind::guide).isLitNow());
    viewer.getTabButton (H::Kind::guide).trigger();
    CHECK (viewer.getKind() == H::Kind::guide);

    // a topic
    CHECK (viewer.showTopic ("macros") && viewer.getKind() == H::Kind::guide && viewer.getPage() == H::findPage (H::Kind::guide, "macros") && viewer.isVisible());
    CHECK (! viewer.showTopic ("no such topic") && viewer.getPage() == 0);

    // the keys: Left and Right turn pages, Down scrolls, Home and End go to the ends, Escape closes
    viewer.goTo (3);
    CHECK (viewer.keyPressed (juce::KeyPress (juce::KeyPress::rightKey)) && viewer.getPage() == 4);
    CHECK (viewer.keyPressed (juce::KeyPress (juce::KeyPress::leftKey)) && viewer.getPage() == 3);
    CHECK (viewer.keyPressed (juce::KeyPress (juce::KeyPress::endKey)) && viewer.getPage() == pages - 1);
    CHECK (viewer.keyPressed (juce::KeyPress (juce::KeyPress::homeKey)) && viewer.getPage() == 0);
    CHECK (! viewer.keyPressed (juce::KeyPress ('x')));

    // every page can be read to the end: a page longer than the window scrolls
    bool allReachable = true;
    for (int p = 0; p < pages; ++p)
    {
        viewer.goTo (p);
        const int room = viewer.getBody().getHeight() - viewer.getPageView().getMaximumVisibleHeight();
        viewer.keyPressed (juce::KeyPress (juce::KeyPress::endKey));
        viewer.goTo (p);

        for (int i = 0; i < 30; ++i)
            viewer.keyPressed (juce::KeyPress (juce::KeyPress::pageDownKey));

        allReachable = allReachable && viewer.getPageView().getViewPositionY() >= juce::jmax (0, room);
    }
    CHECK (allReachable);

    // closing: Escape, CLOSE and a click outside the card, but not a click inside it
    CHECK (closed == 0);
    viewer.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey));
    CHECK (closed == 1);
    viewer.getCloseButton().trigger();
    CHECK (closed == 2);
    const auto outside = juce::Point<float> (3.0f, 3.0f), inside = viewer.getCard().getCentre().toFloat();
    const auto click = [&viewer] (juce::Point<float> p)
    {
        viewer.mouseDown (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &viewer, &viewer,
                                            juce::Time::getCurrentTime(), p, juce::Time::getCurrentTime(), 1, false));
    };
    click (inside);
    CHECK (closed == 2);
    click (outside);
    CHECK (closed == 3);

    // the pictures: every one the pages name is in the plug-in, every one in the plug-in is named by a page, and a page shows the ones it names
    {
        juce::StringArray named;
        bool allThere = true;

        for (const auto kindOfPage : { H::Kind::guide, H::Kind::tutorial })
            for (const auto& p : H::document (kindOfPage).pages)
                for (const auto& b : p.blocks)
                    if (b.type == H::Block::Type::image)
                    {
                        named.addIfNotAlreadyThere (b.image);
                        allThere = allThere && H::image (b.image).isValid() && b.text.isNotEmpty();
                    }

        CHECK (allThere && named.size() >= 15);
        const auto embedded = H::imageNames();
        bool noneUnused = true;
        for (const auto& n : embedded)
            noneUnused = noneUnused && named.contains (n);
        CHECK (noneUnused && embedded.size() == named.size());

        viewer.goTo (H::findPage (H::Kind::guide, "steps"));
        CHECK (viewer.getBody().getNumPictures() == 1 && viewer.getBody().getWidth() <= viewer.getPageView().getMaximumVisibleWidth());
        viewer.goTo (H::findPage (H::Kind::guide, "welcome"));
        CHECK (viewer.getBody().getNumPictures() == 0);
    }

    // in its own window the viewer is the whole page: no card on a backdrop, no CLOSE (the window has one), DOCK BACK instead of POP OUT; the button asks its owner
    {
        int popped = 0, docked = 0;
        viewer.onPopOut = [&popped] { ++popped; };
        viewer.onDockBack = [&docked] { ++docked; };

        CHECK (! viewer.isWindowed() && viewer.getPopButton().getText() == "POP OUT" && viewer.getCloseButton().isVisible() && viewer.getCard() != viewer.getLocalBounds());
        viewer.getPopButton().trigger();
        CHECK (popped == 1 && docked == 0 && ! viewer.isWindowed());   // the owner moves it, the button only asks

        viewer.setWindowed (true);
        CHECK (viewer.isWindowed() && viewer.getPopButton().getText() == "DOCK BACK" && ! viewer.getCloseButton().isVisible() && viewer.getCard() == viewer.getLocalBounds());

        // everything is inside and nothing overlaps; the page fits
        {
            const auto card = viewer.getCard();
            std::vector<juce::Rectangle<int>> parts;
            bool fits = true;
            for (auto* child : viewer.getChildren())
                if (child->isVisible())
                {
                    fits = fits && card.contains (child->getBounds());
                    for (const auto& other : parts)
                        fits = fits && ! other.intersects (child->getBounds());
                    parts.push_back (child->getBounds());
                }
            CHECK (fits && viewer.getBody().getWidth() <= viewer.getPageView().getMaximumVisibleWidth());
        }

        // a window as small as the least it can be still shows the contents and the page
        viewer.setBounds (0, 0, ug::HelpWindow::kMinWidth, ug::HelpWindow::kMinHeight);
        CHECK (viewer.getPageView().getWidth() > 200 && viewer.getPageView().getHeight() > 120 && viewer.getContentsView().getHeight() > 120);
        viewer.setBounds (0, 0, 802, 598);

        viewer.getPopButton().trigger();
        CHECK (docked == 1 && popped == 1);

        // a click that is not on the card does not close a viewer in its own window (there is no outside)
        const auto before = closed;
        click (juce::Point<float> (3.0f, 3.0f));
        CHECK (closed == before);

        viewer.setWindowed (false);
        CHECK (! viewer.isWindowed() && viewer.getPopButton().getText() == "POP OUT" && viewer.getCloseButton().isVisible());
        viewer.onPopOut = nullptr;
        viewer.onDockBack = nullptr;
    }
}

// in the real editor: SETTINGS > HELP opens the guide or the tutorial, F1 opens the guide, Escape closes it
void testHelpInEditor ()
{
    namespace H = ug::help;

    const std::function<ug::HelpViewer* (juce::Component&)> findViewer = [&findViewer] (juce::Component& root) -> ug::HelpViewer*
    {
        for (auto* child : root.getChildren())
        {
            if (auto* v = dynamic_cast<ug::HelpViewer*> (child))
                return v;
            if (auto* found = findViewer (*child))
                return found;
        }
        return nullptr;
    };

    UltraGateAudioProcessor host;
    host.prepareToPlay (kSampleRate, kBlock);
    auto editor = openEditor (host);

    auto* viewer = findViewer (*editor);
    CHECK (viewer != nullptr && ! viewer->isVisible());

    if (viewer != nullptr)
    {
        CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::F1Key)) && viewer->isVisible() && viewer->getKind() == H::Kind::guide);
        CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && ! viewer->isVisible());

        findButton (*editor, "SETTINGS")->trigger();
        pump (500);
        findButton (*editor, "HELP")->trigger();
        pump (200);
        findButton (*editor, "OPEN TUTORIAL")->trigger();
        eventually ([&]
        {
            CHECK (viewer->isVisible() && viewer->getKind() == H::Kind::tutorial && viewer->getPage() == 0);
            CHECK (viewer->getWidth() == UltraGateAudioProcessorEditor::kDesignWidth);
        });
        viewer->getCloseButton().trigger();
        CHECK (! viewer->isVisible());

        // POP OUT: the viewer moves into a window of its own (it is the plug-in's, so it is borrowed), the plug-in stays as it is, and the choice is remembered
        ug::Settings::setHelpPopOut (false);
        CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::F1Key)) && viewer->isVisible() && ! viewer->isWindowed() && viewer->getTopLevelComponent() == editor.get());
        viewer->setKind (H::Kind::guide, 3);
        viewer->getPopButton().trigger();
        eventually ([&] { CHECK (dynamic_cast<ug::HelpWindow*> (viewer->getTopLevelComponent()) != nullptr && viewer->isWindowed()); });
        auto* window = dynamic_cast<ug::HelpWindow*> (viewer->getTopLevelComponent());
        CHECK (window != nullptr && viewer->isWindowed() && viewer->isVisible() && ug::Settings::helpPopOut() && viewer->getPage() == 3);
        CHECK (viewer->getParentComponent() != nullptr && viewer->getWidth() > 400 && viewer->getPopButton().getText() == "DOCK BACK");
        CHECK (window != nullptr && window->isResizable() && window->getWidth() >= ug::HelpWindow::kMinWidth);

        // the plug-in still works: F1 with the mouse over nothing leaves it alone, and Escape in the plug-in does not close the window
        CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::F1Key)) && viewer->isWindowed() && viewer->getPage() == 3);
        CHECK (! editor->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && viewer->isVisible() && viewer->isWindowed());

        // DOCK BACK: over the plug-in again
        viewer->getPopButton().trigger();
        eventually ([&]
        {
            CHECK (! viewer->isWindowed() && viewer->isVisible() && viewer->getTopLevelComponent() == editor.get() && ! ug::Settings::helpPopOut()
                   && viewer->getWidth() == UltraGateAudioProcessorEditor::kDesignWidth && viewer->getPage() == 3);
        });

        // pop out again and close the window: the help is hidden, back in the plug-in, and it opens in a window next time
        viewer->getPopButton().trigger();
        eventually ([&] { CHECK (dynamic_cast<ug::HelpWindow*> (viewer->getTopLevelComponent()) != nullptr); });
        window = dynamic_cast<ug::HelpWindow*> (viewer->getTopLevelComponent());
        CHECK (window != nullptr);

        if (window != nullptr)
            window->closeButtonPressed();

        eventually ([&]
        {
            CHECK (! viewer->isVisible() && viewer->getTopLevelComponent() == editor.get() && ! viewer->isWindowed() && ug::Settings::helpPopOut());
            CHECK (ug::Settings::helpWindow().isNotEmpty());
        });
        CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::F1Key)));
        eventually ([&]
        {
            CHECK (viewer->isVisible() && viewer->isWindowed() && dynamic_cast<ug::HelpWindow*> (viewer->getTopLevelComponent()) != nullptr);
        });

        // the plug-in's editor closing with the window open must not leave it behind or crash
        editor.reset();
        pump (300);
        ug::Settings::setHelpPopOut (false);
    }
}

// ---- the help: the guide and the tutorial, the viewer, F1 (0.46.0) ----------------------------------------------------------------------
void testHelpGuideAndViewer (const TestEnv&)
{
    namespace H = ug::help;

    testHelpMarkup ();

    // the text itself: every page has a unique id, a title, a section and something to read that is short enough for one screen or two
    for (const auto kind : { H::Kind::guide, H::Kind::tutorial })
    {
        const auto& doc = H::document (kind);
        CHECK (doc.pages.size() >= 10);
        std::set<juce::String> ids;
        bool sectionsTogether = true, nothingEmpty = true, shortEnough = true, noStrayMarkup = true;
        juce::StringArray sectionsSeen;

        for (const auto& p : doc.pages)
        {
            ids.insert (p.id);
            nothingEmpty = nothingEmpty && p.id.isNotEmpty() && p.title.isNotEmpty() && p.section.isNotEmpty() && p.blocks.size() >= 2;
            shortEnough = shortEnough && H::plain (p).trim().length() < 2600;

            if (sectionsSeen.isEmpty() || sectionsSeen[sectionsSeen.size() - 1] != p.section)
            {
                sectionsTogether = sectionsTogether && ! sectionsSeen.contains (p.section);   // a section is not split up
                sectionsSeen.add (p.section);
            }

            for (const auto& b : p.blocks)
                noStrayMarkup = noStrayMarkup && ! H::plain (b.text).contains ("**") && ! H::plain (b.text).contains ("`") && ((b.text.length() - b.text.replace ("**", "").length()) / 2) % 2 == 0
                                && (b.text.length() - b.text.replace ("`", "").length()) % 2 == 0 && b.text.isNotEmpty();
        }

        CHECK (ids.size() == doc.pages.size() && nothingEmpty && sectionsTogether && shortEnough && noStrayMarkup);
    }

    // the pages the editor sends you to (F1, "Help on this", the macro menu) exist
    for (const char* topic : { "welcome", "controls", "steps", "gate-shape", "timing", "patterns", "route", "delay", "filter-mod", "eq-output", "presets", "undo",
                               "randomize", "macros", "morph", "animator", "transport", "meters", "settings", "keyboard", "problems" })
        CHECK (H::findPage (H::Kind::guide, topic) >= 0);

    CHECK (H::findPage (H::Kind::guide, "nope") == -1 && H::findPage (H::Kind::tutorial, "macros") == -1 && H::findPage (H::Kind::tutorial, "lesson-macros") >= 0);

    testHelpViewer ();

    testHelpInEditor ();
}

} // namespace

void runHelpTests (const TestEnv& env)
{
    testDebugReport (env);
    testHelpGuideAndViewer (env);
}
} // namespace ugtest
