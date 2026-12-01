// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
// The commands of UltraGateSmokeTest that make pictures and reports: --snapshot, --check-presets, --make-banks, --embedded-banks, --help-images, --help-window, --debug-report.
#include "TestSupport.h"

namespace ugtest
{
namespace
{
bool snapshotStandalone = false;   // --standalone: the snapshot shows the Standalone's own transport, running, instead of a host's timing
int snapshotHelpPage = 0;          // --help-page n: the page of the guide or the tutorial a --help-panel / --tutorial-panel snapshot shows (0 is the first)

int writeEditorSnapshot (const juce::String& path, bool highContrast, const juce::String& openPanel)
{
    // Use a throw-away settings file so the picture never depends on (or changes) the user's settings.
    const auto settingsFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                  .getChildFile ("ultragate_snapshot_" + uniqueSuffix() + ".xml");
    ug::Settings::setFileOverride (settingsFile);
    ug::Settings::setHighContrast (highContrast);
    ug::Settings::setHelpPopOut (false);

    // A throw-away preset folder: the plugin installs its built-in Starter bank there, and a second bank is added so the
    // browser shows more than one.
    const auto presetFolder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                  .getChildFile ("ultragate_snapshot_presets_" + uniqueSuffix());
    ug::PresetLibrary::setFolderOverride (presetFolder);
    installFixtureStarter();   // the old Starter bank, so the picture has presets to show

    if (openPanel.startsWith ("PRESETS"))
    {
        ug::PresetValues values {};
        for (int i = 0; i < ug::kNumParams; ++i)
            values[static_cast<size_t> (i)] = ug::defaultValue (i);

        ug::PresetLibrary::save ({ "My Presets", "Wide Gate" }, values);
        ug::PresetLibrary::save ({ "My Presets", "Tight Bass Chop" }, values);
    }

    int result = 1;
    {
        UltraGateAudioProcessor proc;
        proc.prepareToPlay (kSampleRate, kBlock);
        FakePlayHead playHead;
        proc.setPlayHead (&playHead);
        proc.loadPreset ({ "Starter", "Tight Chop" });   // so the toolbar shows a preset name
        if (snapshotStandalone)
        {
            proc.setUsesInternalClock (true);
            proc.getTransportClock().setPlaying (true);
        }
        if (openPanel.startsWith ("PRESETS"))
            for (const char* name : { "Tight Chop", "Echo Gate" })   // a couple of favourites, so the stars show
                if (ug::PresetInfo info; ug::PresetLibrary::load ({ "Starter", name }, info))
                    ug::Settings::setFavourite (info.meta.id, true);
        run (proc, playHead, 0.0, 1.3);   // advance the sequencer so a step is highlighted

        const bool timingPicture = openPanel == "TWO_ROWS" || openPanel.startsWith ("TIMING");
        if (timingPicture)
        {
            playHead.numerator = 4;
            run (proc, playHead, 0.0, 0.5);
        }

        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
        editor->setSize (UltraGateAudioProcessorEditor::kDesignWidth, UltraGateAudioProcessorEditor::kDesignHeight);

        if (timingPicture)
        {
            pump (250);

            if (openPanel != "TIMING_PANEL")   // a 28-step pattern, which has two rows
            {
                UltraGateAudioProcessor::TimingChange longer;
                longer.length = 28;
                proc.changePatternTiming (longer);
                pump (250);
            }

            if (openPanel == "TIMING_ATTENTION")   // the host changes its signature: the strip opens by itself
            {
                UltraGateAudioProcessor::TimingChange automatic;
                automatic.freeLength = false;
                proc.changePatternTiming (automatic);
                pump (250);
                playHead.numerator = 7;
                run (proc, playHead, 0.0, 0.5);
                pump (300);
            }
            else if (openPanel == "TIMING_PANEL")
            {
                if (auto* button = findButton (*editor, "v"))
                    button->trigger();
                pump (250);
            }
        }
        else if (openPanel == "MACROS")
        {
            // the default macros, turned a little, with the third one armed for assigning: badges, ranges and the strip
            proc.applyDefaultMacros();
            const float levels[ug::kNumMacros] = { 0.0f, 0.35f, 0.6f, 0.2f, 0.5f, 0.0f, 0.8f, 0.0f };
            for (int m = 0; m < ug::kNumMacros; ++m)
                setParam (proc, ug::idx::macro (m + 1), levels[m]);
            pump (300);

            const std::function<ug::MacroStrip* (juce::Component&)> findStrip = [&findStrip] (juce::Component& root) -> ug::MacroStrip*
            {
                for (auto* child : root.getChildren())
                {
                    if (auto* s = dynamic_cast<ug::MacroStrip*> (child))
                        return s;
                    if (auto* found = findStrip (*child))
                        return found;
                }
                return nullptr;
            };

            if (auto* strip = findStrip (*editor))
                strip->clickName (2);
            pump (300);
        }
        else if (openPanel == "MORPH")
        {
            // the default macros, a snapshot in every corner (random, with fixed seeds) and the puck between them, with the panel open
            proc.applyDefaultMacros();
            for (int corner = 0; corner < ug::kNumCorners; ++corner)
                proc.randomizeSnapshot (corner, 100u + static_cast<uint64_t> (corner));
            proc.setMorphSwitch (7, false);
            setParam (proc, ug::idx::puckX, 0.62f);
            setParam (proc, ug::idx::puckY, 0.35f);

            // the animator on a rose, a short way into its trip, so that the path and the trail show; the shape turned, made smaller and moved, with its handles
            ug::AnimatorSettings animatorSettings;
            animatorSettings.path = 10;
            animatorSettings.bars = 1;
            animatorSettings.size = 0.8f;
            animatorSettings.rotate = 20.0f;
            animatorSettings.moveX = 0.4f;
            animatorSettings.moveY = -0.3f;
            proc.setAnimatorSettings (animatorSettings, "Animator path");
            proc.setAnimatorEnabled (true);
            run (proc, playHead, 0.0, 1.1);
            pump (300);

            const std::function<ug::MacroStrip* (juce::Component&)> findStrip = [&findStrip] (juce::Component& root) -> ug::MacroStrip*
            {
                for (auto* child : root.getChildren())
                {
                    if (auto* s = dynamic_cast<ug::MacroStrip*> (child))
                        return s;
                    if (auto* found = findStrip (*child))
                        return found;
                }
                return nullptr;
            };
            const std::function<ug::MorphPage* (juce::Component&)> findMorphPage = [&findMorphPage] (juce::Component& root) -> ug::MorphPage*
            {
                for (auto* child : root.getChildren())
                {
                    if (auto* p = dynamic_cast<ug::MorphPage*> (child))
                        return p;
                    if (auto* found = findMorphPage (*child))
                        return found;
                }
                return nullptr;
            };

            if (auto* strip = findStrip (*editor))
                strip->getMorphButton().trigger();
            pump (400);

            if (auto* page = findMorphPage (*editor))
                page->getEditButton().trigger();
            pump (300);
        }
        else if (openPanel.isNotEmpty())
        {
            // PRESETS and SETTINGS are the side panels; the full HELP is opened from the settings panel.
            // the toolbar's preset button reads "Bank / Preset"
            const auto presetButton = proc.getActivePreset().bank + " / " + proc.getActivePresetName();
            const auto toolbarButton = openPanel.startsWith ("PRESETS") ? presetButton : (openPanel.startsWith ("RANDOMIZER") ? juce::String ("RND") : juce::String ("SETTINGS"));

            if (auto* button = findButton (*editor, toolbarButton))
            {
                if (openPanel.startsWith ("RANDOMIZER"))   // RND is a split button: its arrow opens the panel (the button randomizes)
                    button->openDropDown();
                else
                    button->trigger();
            }

            pump (500);   // let the panel slide in

            if (openPanel.startsWith ("RANDOMIZER"))   // RANDOMIZER, RANDOMIZER:MUTATE, RANDOMIZER:OPTIONS, RANDOMIZER:MUTATE_OPTIONS: make a result, then show the tab
            {
                const bool mutate = openPanel.contains ("MUTATE"), options = openPanel.contains ("OPTIONS");
                if (mutate)
                    if (auto* mode = findButton (*editor, "MUTATE"))
                        mode->trigger();

                pump (150);
                if (auto* all = findButton (*editor, mutate ? "MUTATE ALL" : "RANDOMIZE ALL"))
                    all->trigger();

                pump (250);
                if (options)
                    if (auto* tabButton = findButton (*editor, "OPTIONS"))
                        tabButton->trigger();

                pump (250);
            }

            if (openPanel == "PRESETS_SAVEAS")
            {
                if (auto* button = findButton (*editor, "SAVE AS"))
                    button->trigger();

                pump (800);   // the form replaces the browser
            }
            if (openPanel.startsWith ("SETTINGS:"))   // another tab of the settings panel
            {
                if (auto* button = findButton (*editor, openPanel.fromFirstOccurrenceOf (":", false, false)))
                    button->trigger();

                pump (300);

                if (openPanel == "SETTINGS:METERS")   // play on, so the meters have something to show
                {
                    double ppq = 1.3;
                    for (int i = 0; i < 40; ++i)
                    {
                        run (proc, playHead, ppq, 0.5);
                        ppq += 0.5;
                        pump (100);
                    }
                }
            }
            if (openPanel == "HELP" || openPanel == "TUTORIAL")
            {
                // the HELP tab, then its button for the guide or the tutorial, on the page asked for (--help-page n)
                if (auto* tab = findButton (*editor, "HELP"))
                    tab->trigger();

                pump (200);

                if (auto* button = findButton (*editor, openPanel == "HELP" ? "OPEN HELP GUIDE" : "OPEN TUTORIAL"))
                    button->trigger();

                pump (300);

                const std::function<ug::HelpViewer* (juce::Component&)> findViewer = [&findViewer] (juce::Component& root) -> ug::HelpViewer*
                {
                    for (auto* child : root.getChildren())
                    {
                        if (auto* viewer = dynamic_cast<ug::HelpViewer*> (child))
                            return viewer;
                        if (auto* found = findViewer (*child))
                            return found;
                    }
                    return nullptr;
                };

                if (auto* viewer = findViewer (*editor))
                    viewer->goTo (snapshotHelpPage);

                pump (500);
            }
        }

        pump (250);

        const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
        juce::File file (path);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat png;
        result = (stream.openedOk() && png.writeImageToStream (image, stream)) ? 0 : 1;
    }

    settingsFile.deleteFile();
    presetFolder.deleteRecursively();
    return result;
}
/** The pictures of the help (Source/HelpImages.h): crops of the real editor at twice the size with the control the page talks about outlined.
    UltraGateSmokeTest --help-images <folder> writes <name>.png for every picture; the app embeds the files of resources/help. Every picture is made from a
    fresh editor in a state set up here, so they do not depend on each other, and in the standard palette whatever the user's settings are. */
int writeHelpImages (const juce::File& folder)
{
    namespace L = ug::layout;
    using Rects = std::vector<juce::Rectangle<int>>;

    const auto settingsFile = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ultragate_helpimg_" + uniqueSuffix() + ".xml");
    ug::Settings::setFileOverride (settingsFile);
    ug::Settings::setHighContrast (false);
    ug::Settings::setHelpPopOut (false);
    const auto presetFolder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ultragate_helpimg_presets_" + uniqueSuffix());
    ug::PresetLibrary::setFolderOverride (presetFolder);
    installFixtureStarter();

    if (! folder.createDirectory())
        return 1;

    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    proc.setPlayHead (&playHead);
    proc.loadPreset ({ "Starter", "Tight Chop" });
    proc.setUsesInternalClock (true);
    proc.getTransportClock().setPlaying (true);
    run (proc, playHead, 0.0, 1.3);

    // the macros as in the macros picture: the defaults, turned a little
    proc.applyDefaultMacros();
    const float levels[ug::kNumMacros] = { 0.0f, 0.35f, 0.6f, 0.2f, 0.5f, 0.0f, 0.8f, 0.0f };
    for (int m = 0; m < ug::kNumMacros; ++m)
        setParam (proc, ug::idx::macro (m + 1), levels[m]);

    int problems = 0;

    const auto openEditor = [&proc]
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
        editor->setSize (UltraGateAudioProcessorEditor::kDesignWidth, UltraGateAudioProcessorEditor::kDesignHeight);
        pump (300);
        return editor;
    };

    const auto boundsOf = [] (juce::Component& editor, juce::Component* c)
    {
        return c != nullptr ? editor.getLocalArea (c, c->getLocalBounds()) : juce::Rectangle<int>();
    };

    // writes the crop (design pixels) at twice the size, with a white outline and a dark halo round each rectangle
    const auto shot = [&] (juce::Component& editor, const juce::String& name, juce::Rectangle<int> crop, const Rects& outlines)
    {
        crop = crop.getIntersection (editor.getLocalBounds());
        auto image = editor.createComponentSnapshot (crop, true, 2.0f);

        {
            juce::Graphics g (image);

            for (const auto& o : outlines)
            {
                if (o.isEmpty())
                    continue;

                const auto r = o.translated (-crop.getX(), -crop.getY()).toFloat().expanded (3.0f) * 2.0f;
                g.setColour (juce::Colours::black.withAlpha (0.6f));
                g.drawRoundedRectangle (r.expanded (2.0f), 9.0f, 3.0f);
                g.setColour (juce::Colours::white);
                g.drawRoundedRectangle (r, 8.0f, 2.5f);
            }
        }

        const auto file = folder.getChildFile (name + ".png");
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat png;

        if (! (stream.openedOk() && png.writeImageToStream (image, stream)))
        {
            std::cout << "could not write " << file.getFullPathName() << "\n";
            ++problems;
        }
    };

    const auto unite = [] (const Rects& rects)
    {
        juce::Rectangle<int> all;
        for (const auto& r : rects)
            all = all.isEmpty() ? r : all.getUnion (r);
        return all;
    };

    // ---- the main window and what is on it ----
    {
        auto editor = openEditor();
        auto& e = *editor;
        const auto full = e.getLocalBounds();
        const auto macroRect = L::macroStrip(), transportRect = L::transportBar();

        shot (e, "window", full, { { 4, 4, 594, 36 }, { 4, 54, 790, 30 }, { 6, 84, 790, 102 }, { 6, 188, 790, 388 }, macroRect, juce::Rectangle<int> (0, transportRect.getY() - 2, 802, 44) });
        shot (e, "knobs", L::fxCard (0, 0).expanded (6), { L::inCard (0, 0, L::slot::knobOfThree (0)), L::inCard (0, 0, L::slot::knobOfThree (2)) });
        shot (e, "steps", juce::Rectangle<int> (108, 80, 694, 110), { juce::Rectangle<int> (L::stepGridOrigin().x, L::stepGridOrigin().y, ug::StepGridComponent::kWidth, ug::StepGridComponent::kHeight) });
        shot (e, "gate", { 0, 78, 250, 116 }, { L::gateKnobCard() });
        shot (e, "timing-strip", { 108, 156, 394, 36 }, { L::timingStrip() });

        Rects patternButtons;
        for (int n = 1; n <= ug::kNumPatterns; ++n)
            patternButtons.push_back (L::patternButton (n));
        shot (e, "patterns", { 0, 52, 802, 142 }, { unite (patternButtons), L::modeButton(), L::autoButton(), L::midiButton(),
                                                    juce::Rectangle<int> (L::patternStripsOrigin().x, L::patternStripsOrigin().y, ug::PatternPreviewComponent::kWidth, ug::PatternPreviewComponent::kHeight) });
        shot (e, "route", { 262, 52, 300, 36 }, { L::routeButton() });

        Rects chainCards;
        for (int c = 0; c < L::kFxColumnCount; ++c)
            chainCards.push_back (L::fxCard (0, c));
        shot (e, "channels", { 0, 184, 802, 198 }, chainCards);
        shot (e, "delay", L::fxCard (0, 0).expanded (6), { L::inCard (0, 0, L::slot::header()), L::inCard (0, 0, L::slot::syncButton()), L::inCard (0, 0, L::slot::timeButton()),
                                                           L::inCard (0, 0, L::slot::doubleButton()), L::inCard (0, 0, L::slot::dotButton()) });
        shot (e, "filter-mod", L::fxCard (0, 1).getUnion (L::fxCard (0, 2)).expanded (6), { unite ({ L::inCard (0, 1, L::slot::typeButton (0)), L::inCard (0, 1, L::slot::typeButton (2)) }),
                                                                                            unite ({ L::inCard (0, 2, L::slot::typeButton (0)), L::inCard (0, 2, L::slot::typeButton (2)) }) });
        shot (e, "eq-output", L::fxCard (0, 3).getUnion (L::fxCard (0, 4)).expanded (6), { L::fxCard (0, 3), L::fxCard (0, 4) });
        shot (e, "macros", macroRect.expanded (4, 4), { macroRect });
        shot (e, "transport", { 0, transportRect.getY() - 6, 440, 44 }, { transportRect });
        shot (e, "undo", { 250, 0, 352, 44 }, { unite ({ boundsOf (e, findButton (e, "UNDO")), boundsOf (e, findButton (e, "REDO")) }) });
    }

    // the level meters
    {
        auto editor = openEditor();
        const auto r = juce::Rectangle<int> (L::footerMeters().x, L::footerMeters().y, ug::LevelMeterComponent::kWidth, ug::LevelMeterComponent::kHeight);
        shot (*editor, "meters", r.expanded (14, 8), { r });
    }

    // the timing panel, open
    {
        auto editor = openEditor();
        if (auto* button = findButton (*editor, "v"))
            button->trigger();
        pump (400);
        shot (*editor, "timing-panel", { 0, 156, 802, 168 }, {});
    }

    // the side panels: presets, randomizer, settings and its HELP tab
    {
        auto editor = openEditor();
        const auto presetButton = proc.getActivePreset().bank + " / " + proc.getActivePresetName();
        auto* name = findButton (*editor, presetButton);
        const auto nameRect = boundsOf (*editor, name);

        if (name != nullptr)
            name->trigger();
        pump (600);
        shot (*editor, "presets", { 0, 0, 802, 336 }, { nameRect });
    }
    {
        auto editor = openEditor();
        auto* rnd = findButton (*editor, "RND");
        const auto rndRect = boundsOf (*editor, rnd);

        if (rnd != nullptr)
            rnd->openDropDown();
        pump (500);

        if (auto* all = findButton (*editor, "RANDOMIZE ALL"))
            all->trigger();
        pump (300);
        shot (*editor, "randomize", { 0, 0, 802, 430 }, { rndRect });
    }
    {
        auto editor = openEditor();
        auto* settings = findButton (*editor, "SETTINGS");
        const auto settingsRect = boundsOf (*editor, settings);

        if (settings != nullptr)
            settings->trigger();
        pump (500);
        shot (*editor, "settings", { 180, 0, 622, 400 }, { settingsRect });

        if (auto* tab = findButton (*editor, "HELP"))
            tab->trigger();
        pump (300);
        shot (*editor, "debug-report", { 180, 0, 622, 560 }, { boundsOf (*editor, findButton (*editor, "SAVE DEBUG REPORT")) });
    }

    // the MORPH panel with the animator on a path, and its animator column
    {
        UltraGateAudioProcessor morphProc;
        morphProc.prepareToPlay (kSampleRate, kBlock);
        FakePlayHead morphPlayHead;
        morphProc.setPlayHead (&morphPlayHead);
        morphProc.loadPreset ({ "Starter", "Tight Chop" });
        morphProc.setUsesInternalClock (true);
        morphProc.getTransportClock().setPlaying (true);
        morphProc.applyDefaultMacros();

        for (int corner = 0; corner < ug::kNumCorners; ++corner)
            morphProc.randomizeSnapshot (corner, 100u + static_cast<uint64_t> (corner));

        setParam (morphProc, ug::idx::puckX, 0.62f);
        setParam (morphProc, ug::idx::puckY, 0.35f);
        ug::AnimatorSettings animatorSettings;
        animatorSettings.path = 10;
        animatorSettings.bars = 1;
        morphProc.setAnimatorSettings (animatorSettings, "Animator path");
        morphProc.setAnimatorEnabled (true);
        run (morphProc, morphPlayHead, 0.0, 1.1);
        pump (300);

        std::unique_ptr<juce::AudioProcessorEditor> editor (morphProc.createEditor());
        editor->setSize (UltraGateAudioProcessorEditor::kDesignWidth, UltraGateAudioProcessorEditor::kDesignHeight);
        pump (300);

        if (auto* strip = findComponent<ug::MacroStrip> (*editor))
            strip->getMorphButton().trigger();
        pump (500);

        auto* page = findComponent<ug::MorphPage> (*editor);
        const auto panel = juce::Rectangle<int> (0, 40, 802, 540);
        shot (*editor, "morph", panel, { boundsOf (*editor, page != nullptr ? &page->getPad() : nullptr) });
        shot (*editor, "animator", panel, { boundsOf (*editor, findButton (*editor, "ANIMATOR ON")) });
    }

    settingsFile.deleteFile();
    presetFolder.deleteRecursively();
    std::cout << (problems == 0 ? "help pictures written to " + folder.getFullPathName() : juce::String ("FAILED")) << "\n";
    return problems == 0 ? 0 : 1;
}
} // namespace

std::optional<int> runGeneratorCommand (int argc, char** argv)
{
    if (argc > 2 && juce::String (argv[1]) == "--snapshot")
    {
        bool highContrast = false;
        juce::String panel;   // PRESETS, SETTINGS, HELP or ABOUT: open that panel before taking the picture

        for (int i = 3; i < argc; ++i)
        {
            const juce::String arg (argv[i]);
            if (arg == "--high-contrast") highContrast = true;
            else if (arg == "--presets-panel") panel = "PRESETS";
            else if (arg == "--save-as-panel") panel = "PRESETS_SAVEAS";
            else if (arg == "--settings-panel") panel = "SETTINGS";
            else if (arg == "--randomizer-panel") panel = "RANDOMIZER";
            else if (arg == "--randomizer-options") panel = "RANDOMIZER:OPTIONS";
            else if (arg == "--mutate-panel") panel = "RANDOMIZER:MUTATE";
            else if (arg == "--mutate-options") panel = "RANDOMIZER:MUTATE_OPTIONS";
            else if (arg == "--settings-interface") panel = "SETTINGS:INTERFACE";
            else if (arg == "--settings-transport") panel = "SETTINGS:TRANSPORT";
            else if (arg == "--settings-meters") panel = "SETTINGS:METERS";
            else if (arg == "--settings-help") panel = "SETTINGS:HELP";
            else if (arg == "--settings-about") panel = "SETTINGS:ABOUT";
            else if (arg == "--help-panel") panel = "HELP";
            else if (arg == "--tutorial-panel") panel = "TUTORIAL";
            else if (arg == "--help-page" && i + 1 < argc) snapshotHelpPage = juce::String (argv[++i]).getIntValue();
            else if (arg == "--about-panel") panel = "SETTINGS:ABOUT";
            else if (arg == "--meters-panel") panel = "SETTINGS:METERS";
            else if (arg == "--two-rows") panel = "TWO_ROWS";
            else if (arg == "--macros") panel = "MACROS";
            else if (arg == "--morph") panel = "MORPH";
            else if (arg == "--timing-panel") panel = "TIMING_PANEL";
            else if (arg == "--timing-attention") panel = "TIMING_ATTENTION";
            else if (arg == "--standalone") snapshotStandalone = true;
        }

        return writeEditorSnapshot (argv[2], highContrast, panel);
    }

    // Lists the banks found in a folder and checks that every preset loads (for checking a bank that was converted or
    // copied by hand): UltraGateSmokeTest --check-presets <folder>
    if (argc > 2 && juce::String (argv[1]) == "--check-presets")
    {
        ug::PresetLibrary::setFolderOverride (juce::File (argv[2]));
        int problems = 0;

        for (const auto& bank : ug::PresetLibrary::scan())
        {
            int unreadable = 0;
            for (const auto& preset : bank.presets)
            {
                ug::PresetInfo loaded;
                if (! ug::PresetLibrary::load (preset.ref, loaded) || loaded.meta.id.isEmpty())
                    ++unreadable;
            }

            std::cout << bank.name << ": " << bank.presets.size() << " presets";
            if (! bank.presets.empty())
                std::cout << ", first \"" << bank.presets.front().ref.name << "\", last \"" << bank.presets.back().ref.name << "\"";
            std::cout << ", author \"" << bank.author << "\"" << (unreadable > 0 ? ", UNREADABLE: " + juce::String (unreadable) : juce::String()) << "\n";
            problems += unreadable;
        }

        return problems == 0 ? 0 : 1;
    }

    // Makes the generated banks (see Tests/MakeBanks.h): UltraGateSmokeTest --make-banks <folder> [--motion-only]
    if (argc > 2 && juce::String (argv[1]) == "--make-banks")
        return ug::tools::makeBanks (juce::File (argv[2]), argc > 3 && juce::String (argv[3]) == "--motion-only");

    // Writes the banks that are built into the plug-in (the Starter bank with Init) as folders of presets, the way the plug-in installs them on its first
    // run; the installer ships them: UltraGateSmokeTest --embedded-banks <folder>
    if (argc > 2 && juce::String (argv[1]) == "--embedded-banks")
    {
        ug::Settings::setFileOverride (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ultragate_embedded_" + uniqueSuffix() + ".xml"));
        const juce::File folder (argv[2]);
        ug::PresetLibrary::setFolderOverride (folder);
        ug::PresetLibrary::ensureFolder();
        const int written = ug::PresetLibrary::restoreEmbeddedBanks (false);
        std::cout << "wrote " << written << " built-in presets to " << folder.getFullPathName() << "\n";
        return written > 0 ? 0 : 1;
    }

    // Makes the pictures of the help (resources/help): UltraGateSmokeTest --help-images <folder>
    if (argc > 2 && juce::String (argv[1]) == "--help-images")
        return writeHelpImages (juce::File (argv[2]));

    // The help as it looks in its own window: UltraGateSmokeTest --help-window <png> [page] [width height]
    if (argc > 2 && juce::String (argv[1]) == "--help-window")
    {
        ug::Settings::setFileOverride (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ultragate_helpwin_" + uniqueSuffix() + ".xml"));
        ug::HelpViewer viewer ([] {});
        viewer.setWindowed (true);
        viewer.setBounds (0, 0, argc > 5 ? juce::String (argv[4]).getIntValue() : 640, argc > 5 ? juce::String (argv[5]).getIntValue() : 600);
        viewer.goTo (argc > 3 ? juce::String (argv[3]).getIntValue() : 0);
        pump (200);
        const auto image = viewer.createComponentSnapshot (viewer.getLocalBounds(), true, 1.0f);
        juce::File file (argv[2]);
        file.deleteFile();
        juce::FileOutputStream stream (file);
        juce::PNGImageFormat png;
        return stream.openedOk() && png.writeImageToStream (image, stream) ? 0 : 1;
    }

    // Writes a sample debug report to look at (a preset loaded and changed, in a throw-away library): UltraGateSmokeTest --debug-report <base file>
    if (argc > 2 && juce::String (argv[1]) == "--debug-report")
    {
        const auto scratch = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ultragate_report_sample_" + uniqueSuffix());
        ug::Settings::setFileOverride (scratch.getChildFile ("settings.xml"));
        ug::PresetLibrary::setFolderOverride (scratch.getChildFile ("Presets"));
        ug::PresetLibrary::ensureFolder();

        UltraGateAudioProcessor sample;
        sample.prepareToPlay (kSampleRate, kBlock);
        ug::PresetMeta meta;
        meta.author = "Sample";
        meta.category = "Test";
        meta.tags = juce::StringArray ({ "demo", "<unsafe>" });
        meta.description = "A sample for the report page.";
        sample.savePreset ({ "Demo", "Sample Preset" }, &meta);
        setParam (sample, ug::idx::gateGain, 0.37f);
        setParam (sample, ug::idx::chain (0, ug::idx::filterCutoff), 0.81f);
        sample.applyDefaultMacros();
        setParam (sample, ug::idx::macro (3), 0.5f);
        const auto result = ug::report::write (sample, juce::File (argv[2]));
        std::cout << (result.ok ? "wrote " + result.htmlFile.getFullPathName() + " and " + result.jsonFile.getFullPathName() : "FAILED: " + result.error) << "\n";
        scratch.deleteRecursively();
        return result.ok ? 0 : 1;
    }


    return std::nullopt;
}
} // namespace ugtest
