// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "PanelForms.h"

#include "BankInfoPage.h"
#include "BankNamePage.h"
#include "GenerateBank.h"
#include "GenerateBankPage.h"
#include "MainLayout.h"
#include "PluginProcessor.h"
#include "PresetLibrary.h"
#include "Settings.h"

namespace ug
{
PanelForms::PanelForms (UltraGateAudioProcessor& processor, SlidePanel& panel, Host forms)
    : proc (processor), sidePanel (panel), host (std::move (forms))
{
}

juce::String PanelForms::takePendingBank()
{
    return std::exchange (pendingBank, juce::String());
}

bool PanelForms::isFormOpen() const
{
    if (! sidePanel.isOpen())
        return false;

    const auto& title = sidePanel.getTitle();
    return title == panels::saveAs || title == panels::presetInfo || title == panels::newBank
        || title == panels::renameBank || title == panels::bankNotes;
}

void PanelForms::save()
{
    if (isFormOpen())
        return;   // a form is open already: SAVE here would replace it

    const auto active = proc.getActivePreset();

    if (proc.saveActivePreset())
    {
        host.flash ("Saved \"" + active.name + "\" in " + active.bank);
        return;
    }

    // A preset of the original format is not overwritten: SAVE AS stores a copy in the new format, named after it to start with.
    if (proc.isActivePresetLegacy())
    {
        host.flash ("\"" + active.name + "\" is in the original format: save a copy in the new format");
        showForm (SavePresetPage::Mode::saveAs, { active.bank, active.name.substring (0, PresetLibrary::kMaxNameLength - 13).trim() + " (new format)" }, false);
        return;
    }

    showForm (SavePresetPage::Mode::saveAs, { active.bank, active.name }, false);
}

/** Opens the SAVE AS or INFO form in the side panel. Leaving the form goes back to the browser if it came from there. */
void PanelForms::showForm (SavePresetPage::Mode mode, const PresetRef& target, bool fromBrowser)
{
    SavePresetPage::Request request;
    request.mode = mode;
    request.target = target;

    if (mode == SavePresetPage::Mode::editInfo)
    {
        PresetInfo stored;
        if (PresetLibrary::load (target, stored))
            request.info = stored.meta;
    }
    else
    {
        // start from the information of the loaded preset, with the saved author name in place of its author
        const auto active = proc.getActivePreset();
        PresetInfo stored;
        request.info = SavePresetPage::startingInfo (active.isValid() && PresetLibrary::load (active, stored) ? stored.meta : PresetMeta(),
                                                     Settings::defaultAuthor());
    }

    SavePresetPage::Actions actions;
    actions.current = [this] { return proc.getActivePreset(); };
    auto note = std::make_shared<juce::String>();   // set when a new preset lands past the host's program list
    actions.save = [this, mode, note] (const PresetRef& ref, const PresetMeta& info)
    {
        if (mode != SavePresetPage::Mode::saveAs)
            return proc.updatePresetInfo (ref, info);

        const bool isNew = ! PresetLibrary::exists (ref);
        const bool ok = proc.savePreset (ref, &info);

        if (ok && isNew)
            *note = PresetLibrary::hostLimitNote (ref);

        return ok;
    };
    actions.done = [this, mode, fromBrowser, note]
    {
        const auto text = mode == SavePresetPage::Mode::saveAs ? juce::String ("Preset saved") : juce::String ("Information saved");
        host.flash (note->isEmpty() ? text : text + ". " + *note);
        leaveForm (fromBrowser);
    };
    actions.cancel = [this, fromBrowser] { leaveForm (fromBrowser); };

    const auto& title = mode == SavePresetPage::Mode::saveAs ? panels::saveAs : panels::presetInfo;
    sidePanel.show (std::make_unique<SavePresetPage> (request, std::move (actions)), title, layout::kPresetsPanelWidth);
}

void PanelForms::showFormLater (SavePresetPage::Mode mode, const PresetRef& target)
{
    juce::MessageManager::callAsync ([safe = juce::WeakReference<PanelForms> (this), mode, target]
    {
        if (safe != nullptr)
            safe->showForm (mode, target, true);
    });
}

/** Opens GENERATE BANK from a button of the RANDOMIZER panel, which it replaces: once that button's click is finished. */
void PanelForms::showGenerateBankLater()
{
    juce::MessageManager::callAsync ([safe = juce::WeakReference<PanelForms> (this)]
    {
        if (safe != nullptr)
            safe->showGenerateBank();
    });
}

/** Opens a panel once the click that asked for it is finished (the panel that made the click is destroyed). */
void PanelForms::showPanelLater (const juce::String& title)
{
    juce::MessageManager::callAsync ([safe = juce::WeakReference<PanelForms> (this), title]
    {
        if (safe != nullptr)
            safe->host.showPanel (title);
    });
}

void PanelForms::showGenerateBank()
{
    const auto saved = Settings::generate();
    const auto active = proc.getActivePreset();

    GenerateBankPage::Start start;
    start.prefix = saved.prefix;
    start.count = saved.count;
    start.options = Settings::randomizer();
    {
        const auto generator = Settings::generator();
        start.mutate = generator.mutate;
        start.mutateSettings.method = generator.method;
        start.mutateSettings.scope = generator.scope;
    }
    start.sourceName = active.isValid() ? active.name : juce::String();
    start.bank = active.isValid() ? active.bank : juce::String();

    GenerateBankPage::Actions actions;
    actions.banks = [] { return PresetLibrary::listBanks(); };
    actions.generate = [this] (const GenerateRequest& request)
    {
        GenerateSource source;
        source.values = proc.currentValues();
        source.context = proc.randomizerContext();
        source.author = Settings::defaultAuthor();
        source.macroLayer = proc.getMacroLayer();

        const auto loaded = proc.getActivePreset();
        source.loaded = loaded;
        source.scopeBank = loaded.isValid() ? loaded.bank : proc.getProgramBank();
        if (loaded.isValid())
        {
            source.presetName = loaded.name;
            PresetInfo info;
            if (PresetLibrary::load (loaded, info))
                source.meta = info.meta;
        }

        const auto result = generateBank (request, source);

        if (result.ok)
        {
            Settings::setGenerate ({ request.prefix.trim(), request.count });
            proc.refreshPrograms();   // the bank may be the one the host's programs follow
        }

        return result;
    };
    actions.done = [this] (const GenerateResult& result)
    {
        pendingBank = result.bank;   // the browser opens on it
        host.flash ("Generated " + juce::String (result.written) + (result.written == 1 ? " preset" : " presets") + " in " + result.bank);
        showPanelLater (panels::presets);
    };
    actions.cancel = [this] { showPanelLater (panels::randomizer); };

    sidePanel.show (std::make_unique<GenerateBankPage> (std::move (start), std::move (actions)), panels::generateBank, layout::kRandomizerPanelWidth);
}

void PanelForms::showBankPromptLater (const juce::String& bank)
{
    juce::MessageManager::callAsync ([safe = juce::WeakReference<PanelForms> (this), bank]
    {
        if (safe != nullptr)
            safe->showBankPrompt (bank);
    });
}

void PanelForms::showBankPrompt (const juce::String& bank)
{
    const bool renaming = bank.isNotEmpty();

    BankNamePage::Actions actions;
    actions.apply = [this, bank, renaming] (const juce::String& name) -> juce::String
    {
        const bool sameBank = renaming && name.equalsIgnoreCase (bank);

        if (name.equalsIgnoreCase (PresetLibrary::defaultBank()))
            return "\"" + PresetLibrary::defaultBank() + "\" is the bank for presets outside any folder.";

        if (! sameBank && PresetLibrary::listBanks().contains (name, true))
            return "A bank called \"" + name + "\" already exists.";

        const bool ok = renaming ? proc.renameBank (bank, name) : PresetLibrary::createBank (name);
        return ok ? juce::String() : juce::String (renaming ? "Could not rename the bank." : "Could not create the bank.");
    };
    actions.done = [this, renaming] (const juce::String& name)
    {
        pendingBank = name;   // the browser opens on it
        host.flash (renaming ? "Bank renamed" : "Bank created");
        leaveForm (true);
    };
    actions.cancel = [this] { leaveForm (true); };

    sidePanel.show (std::make_unique<BankNamePage> (bank, renaming, std::move (actions)),
                    renaming ? panels::renameBank : panels::newBank, layout::kPresetsPanelWidth);
}

/** Opens BANK NOTES for a bank once the click that asked for it is finished. */
void PanelForms::showBankInfoLater (const juce::String& bank)
{
    juce::MessageManager::callAsync ([safe = juce::WeakReference<PanelForms> (this), bank]
    {
        if (safe != nullptr)
            safe->showBankInfo (bank);
    });
}

void PanelForms::showBankInfo (const juce::String& bank)
{
    const auto info = PresetLibrary::scanBank (bank);
    if (! info.has_value())
    {
        host.flash ("That bank no longer exists");
        leaveForm (true);
        return;
    }

    BankInfoPage::Actions actions;
    actions.save = [bank] (const juce::String& author, const juce::String& description)
    {
        return PresetLibrary::updateBankInfo (bank, author, description);
    };
    actions.done = [this, bank]
    {
        pendingBank = bank;
        host.flash ("Bank notes saved");
        leaveForm (true);
    };
    actions.cancel = [this, bank] { pendingBank = bank; leaveForm (true); };

    sidePanel.show (std::make_unique<BankInfoPage> (info->name, static_cast<int> (info->presets.size()),
                                                    info->author, info->description, std::move (actions)),
                    panels::bankNotes, layout::kPresetsPanelWidth);
}

void PanelForms::leaveForm (bool backToBrowser)
{
    // The form is destroyed when the panel changes, and this is called from one of its own buttons.
    juce::MessageManager::callAsync ([safe = juce::WeakReference<PanelForms> (this), backToBrowser]
    {
        if (safe == nullptr)
            return;

        if (backToBrowser)
            safe->host.showPanel (panels::presets);
        else
            safe->sidePanel.hide();
    });
}
} // namespace ug
