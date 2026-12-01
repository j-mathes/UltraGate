// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "PresetsPage.h"

#include "Settings.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
namespace
{
    constexpr int kBankListWidth = 150;
}

// ---------------------------------------------------------------------------
// The two list models just forward to the page
// ---------------------------------------------------------------------------
class PresetsPage::BankModel : public juce::ListBoxModel
{
public:
    explicit BankModel (PresetsPage& owner) : page (owner) {}

    int getNumRows() override                                   { return page.numBankRows(); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        page.paintBankRow (row, g, width, height, selected);
    }
    void selectedRowsChanged (int lastRowSelected) override     { page.bankRowSelected (lastRowSelected); }
    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            page.showBankMenu (row, page.banksButton);
    }
    juce::String getNameForRow (int row) override               { return page.bankRowText (row); }

    // the bank's notes, when it has any
    juce::String getTooltipForRow (int row) override
    {
        const int index = row - PresetsPage::kFirstBankRow;
        if (! juce::isPositiveAndBelow (index, static_cast<int> (page.banks.size())))
            return {};

        const auto& bank = page.banks[static_cast<size_t> (index)];
        juce::String text = bank.author.isNotEmpty() ? "By " + bank.author : juce::String();

        if (bank.description.isNotEmpty())
            text << (text.isNotEmpty() ? ". " : "") << bank.description;

        if (static_cast<int> (bank.presets.size()) > PresetLibrary::kMaxHostPrograms)
            text << (text.isNotEmpty() ? " " : "") << "Only the first " << PresetLibrary::kMaxHostPrograms
                 << " presets are host programs.";

        return text;
    }

    juce::var getDragSourceDescription (const juce::SparseSet<int>& rows) override
    {
        return rows.size() == 1 ? page.bankDragDescription (rows[0]) : juce::var();
    }

private:
    PresetsPage& page;
};

class PresetsPage::PresetModel : public juce::ListBoxModel
{
public:
    explicit PresetModel (PresetsPage& owner) : page (owner) {}

    int getNumRows() override                                   { return static_cast<int> (page.rows.size()); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
    {
        page.paintPresetRow (row, g, width, height, selected);
    }
    void listBoxItemClicked (int row, const juce::MouseEvent& e) override   { page.presetRowClicked (row, e); }
    void returnKeyPressed (int row) override                    { page.loadRow (row); }
    juce::String getNameForRow (int row) override               { return page.presetRowName (row); }

    juce::var getDragSourceDescription (const juce::SparseSet<int>& rows) override
    {
        return rows.size() == 1 ? page.presetDragDescription (rows[0]) : juce::var();
    }

    // a preset the host cannot reach says so
    juce::String getTooltipForRow (int row) override
    {
        if (! juce::isPositiveAndBelow (row, static_cast<int> (page.rows.size())))
            return {};

        const auto& entry = page.rows[static_cast<size_t> (row)];
        return entry.position > PresetLibrary::kMaxHostPrograms
                   ? "Number " + juce::String (entry.position) + ": it loads here, but your host's program list and MIDI program change only reach "
                         + juce::String (PresetLibrary::kMaxHostPrograms) + "."
                   : juce::String();
    }

private:
    PresetsPage& page;
};

/** Alt+Up and Alt+Down in the lists change the order. The lists use the arrow keys themselves, so this is a listener
    that is asked first. */
class PresetsPage::OrderKeys : public juce::KeyListener
{
public:
    explicit OrderKeys (PresetsPage& owner) : page (owner) {}

    bool keyPressed (const juce::KeyPress& key, juce::Component*) override
    {
        return page.orderKeyPressed (key, page.presetList.hasKeyboardFocus (true), page.bankList.hasKeyboardFocus (true));
    }

private:
    PresetsPage& page;
};

bool PresetsPage::orderKeyPressed (const juce::KeyPress& key, bool inPresetList, bool inBankList)
{
    const auto mods = key.getModifiers();
    if (! mods.isAltDown() || mods.isCtrlDown() || mods.isShiftDown())
        return false;

    const int delta = key.isKeyCode (juce::KeyPress::upKey) ? -1 : (key.isKeyCode (juce::KeyPress::downKey) ? 1 : 0);
    if (delta == 0)
        return false;

    if (inPresetList)
    {
        // the row the arrow keys have highlighted is the one to move
        const int row = presetList.getSelectedRow();
        if (juce::isPositiveAndBelow (row, static_cast<int> (rows.size())) && rows[static_cast<size_t> (row)].kind == Row::Kind::preset)
            selectPreset (rows[static_cast<size_t> (row)].ref);

        moveSelectedPreset (delta);
        return true;
    }

    if (inBankList)
    {
        moveBank (selectedBank, delta);
        return true;
    }

    return false;
}

// ---------------------------------------------------------------------------
// PresetsPage
// ---------------------------------------------------------------------------
PresetsPage::PresetsPage (Actions a)
    : actions (std::move (a)),
      bankModel (std::make_unique<BankModel> (*this)),
      presetModel (std::make_unique<PresetModel> (*this)),
      orderKeys (std::make_unique<OrderKeys> (*this))
{
    setTitle ("Presets");

    search.setTextToShowWhenEmpty ("Search presets", ug::theme::textDim);
    search.setFont (UltraGateLookAndFeel::bodyFont());
    search.onTextChange = [this] { rebuildRows(); };
    search.onEscapeKey = [this]
    {
        if (search.getText().isNotEmpty())
        {
            search.setText ({}, true);
        }
        else if (onEscape)
        {
            onEscape();
        }
    };
    addAndMakeVisible (search);

    // filters by category and tag, from what the library holds; they combine with the search
    const auto setUpFilter = [this] (juce::ComboBox& box, const juce::String& title, juce::String& state)
    {
        box.setTitle (title);
        box.setTooltip (title);
        box.addItem ("All", 1);
        box.setSelectedId (1, juce::dontSendNotification);
        box.onChange = [this, &box, &state]
        {
            if (updatingFilters)
                return;

            state = box.getSelectedId() == 1 ? juce::String() : box.getText();
            rebuildRows();
        };
        addAndMakeVisible (box);
    };

    setUpFilter (categoryFilter, "Filter by category", categoryText);
    setUpFilter (tagFilter, "Filter by tag", tagText);

    for (auto* list : { &bankList, &presetList })
    {
        list->setRowHeight (22);
        list->setColour (juce::ListBox::backgroundColourId, ug::theme::background);
        list->setColour (juce::ListBox::outlineColourId, ug::theme::cardBorder);
        list->setOutlineThickness (1);
        addAndMakeVisible (*list);
    }

    bankList.setModel (bankModel.get());
    presetList.setModel (presetModel.get());
    bankList.addKeyListener (orderKeys.get());
    presetList.addKeyListener (orderKeys.get());

    // A click loads a preset when the mouse is released, so that pressing on a row and dragging it elsewhere does not
    // load it first.
    presetList.setRowSelectedOnMouseDown (false);
    bankList.setTitle ("Banks");
    presetList.setTitle ("Presets");

    nameField.setTextToShowWhenEmpty ("Preset name", ug::theme::textDim);
    nameField.setFont (UltraGateLookAndFeel::bodyFont());
    nameField.setInputRestrictions (PresetLibrary::kMaxNameLength);
    nameField.onTextChange = [this] { updateButtons(); };
    nameField.onReturnKey = [this] { saveClicked(); };
    nameField.onEscapeKey = [this] { if (onEscape) onEscape(); };
    addAndMakeVisible (nameField);

    const auto setUpButton = [this] (StateButton& button, const juce::String& text, const juce::String& tip,
                                     std::function<bool()> enabled, std::function<void()> click)
    {
        button.getText = [text] { return text; };
        button.isButtonEnabled = std::move (enabled);
        button.onClick = std::move (click);
        button.setTooltip (tip);
        button.setDescription (tip);
        button.refresh();
        addAndMakeVisible (button);
    };

    setUpButton (saveButton, "SAVE", "Save the current settings as a preset with the name above, in the selected bank",
                 [this] { return typedName().isNotEmpty(); }, [this] { saveClicked(); });
    setUpButton (saveAsButton, "SAVE AS", "Save the current settings as a new preset, choosing its bank and information",
                 [] { return true; }, [this] { saveAsClicked(); });
    setUpButton (infoButton, "INFO", "Edit the category, author, tags and notes of the selected preset",
                 [this] { return selectedPreset.isValid() && PresetLibrary::exists (selectedPreset); }, [this] { infoClicked(); });
    setUpButton (moveButton, "MOVE", "Move the selected preset up or down in its bank (Alt+Up / Alt+Down in the list), or to another bank",
                 [this] { return selectedPreset.isValid() && PresetLibrary::exists (selectedPreset); },
                 [this] { moveClicked(); });
    setUpButton (renameButton, "RENAME", "Rename the selected preset to the name above",
                 [this] { return selectedPreset.isValid() && typedName().isNotEmpty() && typedName() != selectedPreset.name; },
                 [this] { renameClicked(); });
    setUpButton (deleteButton, "DELETE", "Delete the selected preset",
                 [this] { return selectedPreset.isValid(); }, [this] { deleteClicked(); });
    setUpButton (banksButton, "BANKS", "New bank, rename, delete, reorder or add notes to the selected bank (also on a right-click)",
                 [] { return true; }, [this] { showBankMenu (-1, banksButton); });
    banksButton.hasDropDown = false;
    setUpButton (folderButton, "FOLDER", "Open the presets folder in Explorer. Copy a bank (a folder of .ugpreset files) or loose presets into it, then use BANKS > Rescan the presets folder",
                 [this] { return actions.openFolder != nullptr; }, [this] { openFolderClicked(); });
    setUpButton (initButton, "INIT", "Load the default settings and unload the preset",
                 [] { return true; }, [this]
                 {
                     if (actions.init)
                         actions.init();

                     selectedPreset = {};
                     nameField.setText ({}, false);
                     updateButtons();
                     refresh (false);
                     showMessage ("Loaded the default settings (Init).", false);
                 });

    message.setFont (UltraGateLookAndFeel::noteFont());
    message.setJustificationType (juce::Justification::centredLeft);
    message.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (message);

    const auto current = actions.current ? actions.current() : PresetRef();
    selectedBank = current.bank;
    selectedPreset = current;
    nameField.setText (current.name, false);
    if (actions.initialBank.isNotEmpty())
        selectedBank = actions.initialBank;

    rescan();
    updateButtons();

    if (banks.empty())
        showMessage ("No presets yet: type a name below and press SAVE.", false);
}

PresetsPage::~PresetsPage() = default;

void PresetsPage::resized()
{
    auto area = getLocalBounds();

    // bottom up: message line, buttons, name field
    message.setBounds (area.removeFromBottom (16));
    area.removeFromBottom (4);

    auto buttonRow = area.removeFromBottom (26);
    const int buttonWidth = (buttonRow.getWidth() - 5 * 5) / 6;
    for (auto* b : { &saveButton, &saveAsButton, &infoButton, &moveButton, &renameButton })
    {
        b->setBounds (buttonRow.removeFromLeft (buttonWidth));
        buttonRow.removeFromLeft (5);
    }
    deleteButton.setBounds (buttonRow);
    area.removeFromBottom (6);

    nameField.setBounds (area.removeFromBottom (24));
    area.removeFromBottom (6);

    auto top = area.removeFromTop (24);
    initButton.setBounds (top.removeFromRight (58));
    top.removeFromRight (6);
    tagFilter.setBounds (top.removeFromRight (92));
    top.removeFromRight (6);
    categoryFilter.setBounds (top.removeFromRight (104));
    top.removeFromRight (6);
    search.setBounds (top);
    area.removeFromTop (6);

    auto left = area.removeFromLeft (kBankListWidth);
    auto bankButtons = left.removeFromBottom (24);
    folderButton.setBounds (bankButtons.removeFromRight (kBankListWidth / 2 - 3));
    bankButtons.removeFromRight (6);
    banksButton.setBounds (bankButtons);
    left.removeFromBottom (6);
    bankList.setBounds (left);
    area.removeFromLeft (6);
    presetList.setBounds (area);

    // Scrolling to the loaded preset only works once the list has its size.
    if (needsInitialScroll && presetList.getHeight() > 0)
    {
        needsInitialScroll = false;
        refresh (true);
    }
}

// ---------------------------------------------------------------------------
// Banks list: row 0 is "All presets", row 1 "Favourites", then one row per bank
// ---------------------------------------------------------------------------
int PresetsPage::numBankRows() const
{
    return static_cast<int> (banks.size()) + kFirstBankRow;
}

int PresetsPage::countFavourites() const
{
    int count = 0;

    for (const auto& bank : banks)
        for (const auto& preset : bank.presets)
            if (isFavourite (preset.meta.id))
                ++count;

    return count;
}

bool PresetsPage::isFavourite (const juce::String& id) const
{
    return id.isNotEmpty() && favouriteIds.contains (id);
}

juce::String PresetsPage::bankRowText (int row) const
{
    if (row == 0)
    {
        int total = 0;
        for (const auto& bank : banks)
            total += static_cast<int> (bank.presets.size());

        return "All presets, " + juce::String (total);
    }

    if (row == kFavouritesRow)
        return "Favourites, " + juce::String (countFavourites());

    if (juce::isPositiveAndBelow (row - kFirstBankRow, static_cast<int> (banks.size())))
    {
        const auto& bank = banks[static_cast<size_t> (row - kFirstBankRow)];
        return bank.name + ", " + juce::String (static_cast<int> (bank.presets.size())) + " presets";
    }

    return {};
}

void PresetsPage::paintBankRow (int row, juce::Graphics& g, int width, int height, bool selected) const
{
    juce::String name = "All presets";
    int count = 0;
    bool holdsLoaded = false;

    if (row == 0)
    {
        for (const auto& bank : banks)
            count += static_cast<int> (bank.presets.size());
    }
    else if (row == kFavouritesRow)
    {
        name = juce::String (juce::CharPointer_UTF8 ("\xE2\x98\x85 Favourites"));
        count = countFavourites();
    }
    else if (juce::isPositiveAndBelow (row - kFirstBankRow, static_cast<int> (banks.size())))
    {
        const auto& bank = banks[static_cast<size_t> (row - kFirstBankRow)];
        name = bank.name;
        count = static_cast<int> (bank.presets.size());
        holdsLoaded = actions.current && actions.current().bank.equalsIgnoreCase (bank.name);
    }
    else
    {
        return;
    }

    if (selected)
    {
        g.setColour (ug::theme::accent.withAlpha (0.22f));
        g.fillRect (0, 0, width, height);
    }

    g.setFont (UltraGateLookAndFeel::uiFont (12.0f, holdsLoaded));
    g.setColour (holdsLoaded ? ug::theme::accent : (row == kFavouritesRow ? ug::theme::accentSoft : ug::theme::textPrimary));
    g.drawText (name, 8, 0, width - 40, height, juce::Justification::centredLeft, true);

    g.setFont (UltraGateLookAndFeel::uiFont (10.5f));
    g.setColour (ug::theme::textDim);
    g.drawText (juce::String (count), width - 38, 0, 30, height, juce::Justification::centredRight, false);
}

void PresetsPage::bankRowSelected (int row)
{
    if (updatingBankSelection || row < 0)
        return;

    favouritesView = row == kFavouritesRow;
    selectedBank = row < kFirstBankRow || ! juce::isPositiveAndBelow (row - kFirstBankRow, static_cast<int> (banks.size()))
                       ? juce::String()
                       : banks[static_cast<size_t> (row - kFirstBankRow)].name;

    rebuildRows();

    for (const auto& bank : banks)
        if (! favouritesView && bank.name.equalsIgnoreCase (selectedBank) && static_cast<int> (bank.presets.size()) > PresetLibrary::kMaxHostPrograms)
            showMessage ("Only the first " + juce::String (PresetLibrary::kMaxHostPrograms) + " presets of this bank are host programs.", false);
}

void PresetsPage::selectBankInList()
{
    int row = favouritesView ? kFavouritesRow : 0;

    for (size_t i = 0; ! favouritesView && i < banks.size(); ++i)
        if (banks[i].name.equalsIgnoreCase (selectedBank))
            row = static_cast<int> (i) + kFirstBankRow;

    const juce::ScopedValueSetter<bool> guard (updatingBankSelection, true);
    bankList.selectRow (row, false, true);
}

// ---------------------------------------------------------------------------
// Presets list
// ---------------------------------------------------------------------------
juce::String PresetsPage::presetRowName (int row) const
{
    if (! juce::isPositiveAndBelow (row, static_cast<int> (rows.size())))
        return {};

    const auto& entry = rows[static_cast<size_t> (row)];
    return isFavourite (entry.id) ? entry.ref.name + ", favourite" : entry.ref.name;   // read out by screen readers
}

bool PresetsPage::isActive (const Row& row) const
{
    return row.kind == Row::Kind::preset && actions.current && row.ref == actions.current();
}

void PresetsPage::paintPresetRow (int row, juce::Graphics& g, int width, int height, bool rowIsSelected) const
{
    if (! juce::isPositiveAndBelow (row, static_cast<int> (rows.size())))
        return;

    const auto& entry = rows[static_cast<size_t> (row)];

    if (entry.kind == Row::Kind::header)
    {
        g.setColour (ug::theme::cardBorder.withAlpha (0.5f));
        g.fillRect (0, 0, width, height);
        g.setColour (ug::theme::textSecondary);
        g.setFont (UltraGateLookAndFeel::uiFont (10.5f, true));
        g.drawText (entry.text, 8, 0, width - 12, height, juce::Justification::centredLeft, true);
        return;
    }

    const bool active = isActive (entry);

    if (rowIsSelected || active)
    {
        g.setColour (ug::theme::accent.withAlpha (active ? 0.28f : 0.14f));
        g.fillRect (0, 0, width, height);
    }

    g.setColour (active ? ug::theme::accent : ug::theme::textPrimary);
    g.setFont (UltraGateLookAndFeel::uiFont (12.0f, active));

    // the place in the bank comes first; past the host's program list it is in the notice colour, and the tooltip says why
    int nameX = 8;
    if (entry.number > 0)
    {
        const bool beyondHost = entry.number > PresetLibrary::kMaxHostPrograms;
        g.setColour (beyondHost ? ug::theme::notice : (active ? ug::theme::accent : ug::theme::textSecondary));
        g.drawText (juce::String (entry.number).paddedLeft ('0', 3), 8, 0, 30, height, juce::Justification::centredLeft, false);
        nameX = 42;
        g.setColour (active ? ug::theme::accent : ug::theme::textPrimary);
    }

    // a preset of the original format carries a LEGACY tag before the star (it is converted when loaded; see the BANKS menu)
    const int tagWidth = entry.legacy ? 48 : 0;
    g.drawText (entry.ref.name, nameX, 0, width - nameX - 28 - tagWidth, height, juce::Justification::centredLeft, true);

    if (entry.legacy)
    {
        g.setColour (ug::theme::notice.withAlpha (0.85f));
        g.setFont (UltraGateLookAndFeel::uiFont (8.5f, true));
        g.drawText ("LEGACY", width - 28 - tagWidth, 0, tagWidth, height, juce::Justification::centredRight, false);
    }

    // the star: filled when the preset is a favourite, a faint outline otherwise; clicking it toggles
    const bool favourite = isFavourite (entry.id);
    g.setColour (favourite ? ug::theme::accentSoft : ug::theme::textDim.withAlpha (0.55f));
    g.setFont (UltraGateLookAndFeel::uiFont (13.0f));
    g.drawText (juce::String (juce::CharPointer_UTF8 (favourite ? "\xE2\x98\x85" : "\xE2\x98\x86")),
                width - 26, 0, 20, height, juce::Justification::centred, false);
}

void PresetsPage::presetRowClicked (int row, const juce::MouseEvent& e)
{
    if (! juce::isPositiveAndBelow (row, static_cast<int> (rows.size())))
        return;

    // a click on the star toggles the favourite instead of loading the preset
    const auto* content = presetList.getViewport() != nullptr ? presetList.getViewport()->getViewedComponent() : nullptr;
    const int rowWidth = content != nullptr ? content->getWidth() : presetList.getWidth();

    if (rows[static_cast<size_t> (row)].kind == Row::Kind::preset && e.x >= rowWidth - 30)
    {
        toggleFavourite (rows[static_cast<size_t> (row)].ref);
        return;
    }

    loadRow (row);
}

void PresetsPage::toggleFavourite (const PresetRef& ref)
{
    juce::String id;

    for (const auto& bank : banks)
        for (const auto& preset : bank.presets)
            if (preset.ref == ref)
                id = preset.meta.id;

    if (id.isEmpty())
    {
        showMessage ("This preset has no id yet. Close and open the browser, and try again.", true);
        return;
    }

    const bool now = ! isFavourite (id);
    Settings::setFavourite (id, now);
    favouriteIds = Settings::favourites();

    bankList.repaint();
    rebuildRows();   // in the Favourites view a preset that was un-starred leaves the list
    showMessage (now ? "Added \"" + ref.name + "\" to the favourites." : "Removed \"" + ref.name + "\" from the favourites.", false);
}

int PresetsPage::missingFavouriteCount() const
{
    juce::StringArray present;
    for (const auto& bank : banks)
        for (const auto& preset : bank.presets)
            if (preset.meta.id.isNotEmpty())
                present.add (preset.meta.id);

    int missing = 0;
    for (const auto& id : Settings::favourites())   // read fresh: the stars may have changed since the page was built
        if (! present.contains (id))
            ++missing;

    return missing;
}

int PresetsPage::removeMissingFavourites()
{
    juce::StringArray present, missing;
    for (const auto& bank : banks)
        for (const auto& preset : bank.presets)
            present.add (preset.meta.id);

    for (const auto& id : Settings::favourites())
        if (! present.contains (id))
            missing.add (id);

    const int removed = Settings::removeFavourites (missing);
    favouriteIds = Settings::favourites();
    bankList.repaint();
    rebuildRows();
    return removed;
}

bool PresetsPage::keyPressed (const juce::KeyPress& key)
{
    // F on a preset in the list toggles its star (the keyboard version of clicking it)
    if (key.getModifiers().isAnyModifierKeyDown() || (key.getTextCharacter() != 'f' && key.getTextCharacter() != 'F')
         || ! presetList.hasKeyboardFocus (true))
        return false;

    const int row = presetList.getSelectedRow();
    if (juce::isPositiveAndBelow (row, static_cast<int> (rows.size())) && rows[static_cast<size_t> (row)].kind == Row::Kind::preset)
    {
        toggleFavourite (rows[static_cast<size_t> (row)].ref);
        return true;
    }

    return false;
}

void PresetsPage::rebuildFilters()
{
    juce::StringArray categories, tags;

    for (const auto& bank : banks)
        for (const auto& preset : bank.presets)
        {
            if (preset.meta.category.isNotEmpty())
                categories.addIfNotAlreadyThere (preset.meta.category, true);

            for (const auto& tag : preset.meta.tags)
                tags.addIfNotAlreadyThere (tag, true);
        }

    categories.sortNatural();
    tags.sortNatural();

    const juce::ScopedValueSetter<bool> guard (updatingFilters, true);

    const auto fill = [] (juce::ComboBox& box, const juce::StringArray& items, juce::String& state, const juce::String& all)
    {
        box.clear (juce::dontSendNotification);
        box.addItem (all, 1);
        for (int i = 0; i < items.size(); ++i)
            box.addItem (items[i], i + 2);

        const int index = state.isEmpty() ? -1 : items.indexOf (state, true);

        if (index >= 0)
        {
            box.setSelectedId (index + 2, juce::dontSendNotification);
        }
        else
        {
            state = {};   // a filter for something that is gone no longer applies
            box.setSelectedId (1, juce::dontSendNotification);
        }
    };

    fill (categoryFilter, categories, categoryText, "All categories");
    fill (tagFilter, tags, tagText, "All tags");
}

juce::StringArray PresetsPage::getVisiblePresetNames() const
{
    juce::StringArray names;

    for (const auto& row : rows)
        if (row.kind == Row::Kind::preset)
            names.add (row.ref.name);

    return names;
}

juce::StringArray PresetsPage::getCategoryChoices() const
{
    juce::StringArray items;
    for (int i = 1; i < categoryFilter.getNumItems(); ++i)
        items.add (categoryFilter.getItemText (i));
    return items;
}

juce::StringArray PresetsPage::getTagChoices() const
{
    juce::StringArray items;
    for (int i = 1; i < tagFilter.getNumItems(); ++i)
        items.add (tagFilter.getItemText (i));
    return items;
}

void PresetsPage::setCategoryFilter (const juce::String& category)
{
    for (int i = 0; i < categoryFilter.getNumItems(); ++i)
        if (i > 0 && categoryFilter.getItemText (i).equalsIgnoreCase (category))
        {
            categoryFilter.setSelectedItemIndex (i, juce::sendNotificationSync);
            return;
        }

    categoryFilter.setSelectedId (1, juce::sendNotificationSync);
}

void PresetsPage::setTagFilter (const juce::String& tag)
{
    for (int i = 0; i < tagFilter.getNumItems(); ++i)
        if (i > 0 && tagFilter.getItemText (i).equalsIgnoreCase (tag))
        {
            tagFilter.setSelectedItemIndex (i, juce::sendNotificationSync);
            return;
        }

    tagFilter.setSelectedId (1, juce::sendNotificationSync);
}

void PresetsPage::showBank (const juce::String& bank)
{
    favouritesView = false;
    selectedBank = bank;
    selectBankInList();
    rebuildRows();
}

void PresetsPage::showFavourites()
{
    favouritesView = true;
    selectedBank = {};
    selectBankInList();
    rebuildRows();
}

void PresetsPage::rescan()
{
    banks = PresetLibrary::scan();
    favouriteIds = Settings::favourites();

    bool found = selectedBank.isEmpty();
    for (const auto& bank : banks)
        found = found || bank.name.equalsIgnoreCase (selectedBank);

    if (! found)
        selectedBank = {};

    rebuildFilters();
    bankList.updateContent();
    selectBankInList();
    rebuildRows();
}

void PresetsPage::rebuildRows()
{
    rows.clear();

    const auto query = search.getText().trim();

    const auto matches = [&] (const PresetInfo& preset)
    {
        if (favouritesView && ! isFavourite (preset.meta.id))
            return false;

        if (categoryText.isNotEmpty() && ! preset.meta.category.equalsIgnoreCase (categoryText))
            return false;

        if (tagText.isNotEmpty() && ! preset.meta.tags.contains (tagText, true))
            return false;

        if (query.isEmpty() || preset.ref.name.containsIgnoreCase (query) || preset.meta.category.containsIgnoreCase (query))
            return true;

        for (const auto& tag : preset.meta.tags)
            if (tag.containsIgnoreCase (query))
                return true;

        return false;
    };

    const bool filtered = query.isNotEmpty() || categoryText.isNotEmpty() || tagText.isNotEmpty() || favouritesView;

    for (const auto& bank : banks)
    {
        const bool grouped = selectedBank.isEmpty();   // all presets, or the favourites: grouped by bank

        if (! grouped && ! bank.name.equalsIgnoreCase (selectedBank))
            continue;

        std::vector<Row> found;
        for (size_t i = 0; i < bank.presets.size(); ++i)
            if (matches (bank.presets[i]))
            {
                Row row;
                row.ref = bank.presets[i].ref;
                row.number = grouped ? 0 : static_cast<int> (i) + 1;
                row.position = static_cast<int> (i) + 1;
                row.id = bank.presets[i].meta.id;
                row.legacy = bank.presets[i].legacy;
                found.push_back (row);
            }

        if (grouped && (! filtered || ! found.empty()))
        {
            Row header;
            header.kind = Row::Kind::header;
            header.text = bank.name.toUpperCase() + "  (" + juce::String (static_cast<int> (filtered ? found.size() : bank.presets.size())) + ")";
            rows.push_back (header);
        }

        rows.insert (rows.end(), found.begin(), found.end());
    }

    presetList.updateContent();
    refresh (false);
}

void PresetsPage::refresh (bool scrollToCurrent)
{
    int row = -1;

    for (size_t i = 0; i < rows.size(); ++i)
        if (isActive (rows[i]))
            row = static_cast<int> (i);

    if (row >= 0)
    {
        presetList.selectRow (row, ! scrollToCurrent, true);
        if (scrollToCurrent)
            presetList.scrollToEnsureRowIsOnscreen (row);
    }
    else
    {
        presetList.deselectAllRows();
    }

    bankList.repaint();   // the bank that holds the loaded preset is highlighted
    presetList.repaint();
}

void PresetsPage::loadRow (int row)
{
    if (! juce::isPositiveAndBelow (row, static_cast<int> (rows.size())))
        return;

    const auto entry = rows[static_cast<size_t> (row)];
    if (entry.kind != Row::Kind::preset)
        return;

    if (actions.load && actions.load (entry.ref))
    {
        selectedPreset = entry.ref;
        nameField.setText (entry.ref.name, false);
        updateButtons();
        showMessage ({}, false);
        refresh (false);
        return;
    }

    showMessage ("Could not load \"" + entry.ref.name + "\". It may have been moved or deleted.", true);
    rescan();
}

// ---------------------------------------------------------------------------
// Save, rename, delete
// ---------------------------------------------------------------------------
PresetRef PresetsPage::saveTarget() const
{
    juce::String bank = selectedBank;

    if (bank.isEmpty() && actions.current)
        bank = actions.current().bank;   // "All presets": the loaded preset's bank

    if (bank.isEmpty())
        bank = PresetLibrary::defaultBank();

    return { bank, typedName() };
}

juce::String PresetsPage::typedName() const
{
    return PresetLibrary::sanitiseName (nameField.getText());
}

void PresetsPage::updateButtons()
{
    saveButton.refresh();
    infoButton.refresh();
    moveButton.refresh();
    renameButton.refresh();
    deleteButton.refresh();
}

void PresetsPage::showMessage (const juce::String& text, bool isError)
{
    message.setColour (juce::Label::textColourId, isError ? ug::theme::danger : ug::theme::textSecondary);
    message.setText (text, juce::dontSendNotification);
}

void PresetsPage::confirm (juce::Component& anchor, const juce::String& question, std::function<void()> onYes)
{
    juce::PopupMenu menu;
    menu.addItem (1, question);
    menu.addItem (2, "Cancel");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor).withMinimumWidth (220),
                        [safe = juce::Component::SafePointer<PresetsPage> (this), onYes = std::move (onYes)] (int result)
                        {
                            if (safe != nullptr && result == 1)
                                onYes();
                        });
}

void PresetsPage::saveClicked()
{
    const auto target = saveTarget();
    if (! target.isValid())
    {
        showMessage ("Type a name for the preset first.", true);
        return;
    }

    const auto current = actions.current ? actions.current() : PresetRef();

    const auto save = [this, target]
    {
        const bool isNew = ! PresetLibrary::exists (target);

        if (actions.save && actions.save (target))
        {
            selectedPreset = target;
            nameField.setText (target.name, false);
            search.setText ({}, false);
            rescan();
            refresh (true);
            updateButtons();

            const auto note = isNew ? PresetLibrary::hostLimitNote (target) : juce::String();
            showMessage ("Saved \"" + target.name + "\" in " + target.bank + "." + (note.isEmpty() ? juce::String() : " " + note), false);
        }
        else
        {
            showMessage ("Could not save the preset.", true);
        }
    };

    // saving over another preset needs a confirmation; saving over the loaded one (the usual "update") does not
    if (PresetLibrary::exists (target) && target != current)
        confirm (saveButton, "Overwrite \"" + target.name + "\"", save);
    else
        save();
}

void PresetsPage::saveAsClicked()
{
    if (actions.saveAs)
        actions.saveAs ({ saveTarget().bank, typedName() });
}

void PresetsPage::infoClicked()
{
    if (selectedPreset.isValid() && actions.editInfo)
        actions.editInfo (selectedPreset);
}

void PresetsPage::moveClicked()
{
    if (! selectedPreset.isValid() || ! actions.movePreset)
        return;

    constexpr int kUp = 1001, kDown = 1002;
    int index = 0, count = 0;
    const bool placed = actions.movePresetInOrder && ! isNarrowed() && positionOf (selectedPreset, index, count);

    juce::PopupMenu menu;

    if (actions.movePresetInOrder)
    {
        menu.addSectionHeader ("Place in " + selectedPreset.bank);
        menu.addItem (kUp, "Move up", placed && index > 0);
        menu.addItem (kDown, "Move down", placed && index < count - 1);
    }

    menu.addSectionHeader ("Move \"" + selectedPreset.name + "\" to");

    std::vector<juce::String> targets;
    for (const auto& bank : banks)
        if (! bank.name.equalsIgnoreCase (selectedPreset.bank))
        {
            targets.push_back (bank.name);
            menu.addItem (static_cast<int> (targets.size()), bank.name);
        }

    if (targets.empty())
        menu.addItem (1000, "(no other bank)", false);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&moveButton).withMinimumWidth (180),
                        [safe = juce::Component::SafePointer<PresetsPage> (this), targets] (int result)
                        {
                            if (safe == nullptr)
                                return;

                            if (result == 1001 || result == 1002)
                            {
                                safe->moveSelectedPreset (result == 1001 ? -1 : 1);
                                return;
                            }

                            if (result < 1 || result > static_cast<int> (targets.size()))
                                return;

                            safe->movePresetToBank (safe->selectedPreset, targets[static_cast<size_t> (result - 1)], true);
                        });
}

bool PresetsPage::isNarrowed() const
{
    return favouritesView || search.getText().trim().isNotEmpty() || categoryText.isNotEmpty() || tagText.isNotEmpty();
}

bool PresetsPage::positionOf (const PresetRef& ref, int& index, int& count) const
{
    for (const auto& bank : banks)
        for (size_t i = 0; i < bank.presets.size(); ++i)
            if (bank.presets[i].ref == ref)
            {
                index = static_cast<int> (i);
                count = static_cast<int> (bank.presets.size());
                return true;
            }

    return false;
}

bool PresetsPage::bankPosition (const juce::String& bank, int& index, int& count) const
{
    count = 0;
    index = -1;

    for (const auto& info : banks)
    {
        if (info.folder == PresetLibrary::getFolder() || info.name.equalsIgnoreCase (PresetLibrary::defaultBank()))
            continue;   // the home of loose presets stays last

        if (info.name.equalsIgnoreCase (bank))
            index = count;

        ++count;
    }

    return index >= 0;
}

void PresetsPage::selectPreset (const PresetRef& ref)
{
    selectedPreset = ref;
    nameField.setText (ref.name, false);
    updateButtons();

    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i].kind == Row::Kind::preset && rows[i].ref == ref)
        {
            presetList.selectRow (static_cast<int> (i), false, true);
            break;
        }
}

bool PresetsPage::moveSelectedPreset (int delta)
{
    if (! selectedPreset.isValid() || ! actions.movePresetInOrder || delta == 0)
        return false;

    if (isNarrowed())
    {
        showMessage ("Clear the search, the filters and Favourites to change the order.", true);
        return false;
    }

    int index = 0, count = 0;
    if (! positionOf (selectedPreset, index, count))
    {
        showMessage ("Select a preset first.", true);
        return false;
    }

    if ((delta < 0 && index == 0) || (delta > 0 && index == count - 1))
    {
        showMessage ("\"" + selectedPreset.name + "\" is already " + (delta < 0 ? "first" : "last") + " in " + selectedPreset.bank + ".", false);
        return false;
    }

    if (! actions.movePresetInOrder (selectedPreset, delta))
    {
        showMessage ("Could not change the order.", true);
        return false;
    }

    const auto moved = selectedPreset;
    rescan();
    selectPreset (moved);
    updateButtons();

    if (positionOf (moved, index, count))
        showMessage ("Moved \"" + moved.name + "\" to place " + juce::String (index + 1) + " of " + juce::String (count) + " in " + moved.bank + ".", false);

    return true;
}

bool PresetsPage::moveBank (juce::String bank, int delta)
{
    if (! actions.moveBankInOrder || delta == 0)
        return false;

    if (bank.equalsIgnoreCase (PresetLibrary::defaultBank()))
    {
        showMessage ("\"" + PresetLibrary::defaultBank() + "\" always stays last.", false);
        return false;
    }

    int index = 0, count = 0;
    if (! bankPosition (bank, index, count))
    {
        showMessage ("Select a bank first.", true);
        return false;
    }

    if ((delta < 0 && index == 0) || (delta > 0 && index == count - 1))
    {
        showMessage ("\"" + bank + "\" is already " + (delta < 0 ? "first" : "last") + ".", false);
        return false;
    }

    if (! actions.moveBankInOrder (bank, delta))
    {
        showMessage ("Could not change the order.", true);
        return false;
    }

    rescan();
    showMessage ("Moved the bank \"" + bank + "\" " + (delta < 0 ? "up." : "down."), false);
    return true;
}

// ---------------------------------------------------------------------------
// Dragging rows
// ---------------------------------------------------------------------------
bool PresetsPage::movePresetToBank (PresetRef from, juce::String bank, bool follow)
{   // by value: the arguments may point into `banks`, which rescan() replaces
    if (! from.isValid() || ! actions.movePreset || bank.equalsIgnoreCase (from.bank))
        return false;

    if (! actions.movePreset (from, bank))
    {
        showMessage ("Could not move the preset. A preset of that name may already be in " + bank + ".", true);
        return false;
    }

    if (follow)
    {
        selectedPreset = { bank, from.name };
        selectedBank = bank;
    }
    else if (selectedPreset == from)
    {
        selectedPreset = {};
        nameField.setText ({}, false);
    }

    rescan();
    refresh (follow);
    updateButtons();
    showMessage ("Moved \"" + from.name + "\" to " + bank + ".", false);
    return true;
}

juce::var PresetsPage::presetDragDescription (int row) const
{
    if (! juce::isPositiveAndBelow (row, static_cast<int> (rows.size())) || rows[static_cast<size_t> (row)].kind != Row::Kind::preset)
        return {};

    const auto& ref = rows[static_cast<size_t> (row)].ref;
    return "ugpreset|" + ref.bank + "|" + ref.name;   // '|' cannot be part of a bank or preset name
}

juce::var PresetsPage::bankDragDescription (int row) const
{
    const int index = row - kFirstBankRow;
    int position = 0, count = 0;

    if (! juce::isPositiveAndBelow (index, static_cast<int> (banks.size()))
         || ! bankPosition (banks[static_cast<size_t> (index)].name, position, count))
        return {};   // All presets, Favourites and Uncategorized stay where they are

    return "ugbank|" + banks[static_cast<size_t> (index)].name;
}

PresetsPage::Dragged PresetsPage::parseDragged (const juce::var& description)
{
    Dragged result;

    if (! description.isString())
        return result;

    const auto parts = juce::StringArray::fromTokens (description.toString(), "|", "");

    if (parts.size() == 3 && parts[0] == "ugpreset")
    {
        result.kind = Dragged::Kind::preset;
        result.preset = { parts[1], parts[2] };
    }
    else if (parts.size() == 2 && parts[0] == "ugbank")
    {
        result.kind = Dragged::Kind::bank;
        result.bank = parts[1];
    }

    return result;
}

void PresetsPage::groupRange (const juce::String& bank, int& first, int& end) const
{
    first = -1;
    end = 0;

    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i].kind == Row::Kind::preset && rows[i].ref.bank.equalsIgnoreCase (bank))
        {
            if (first < 0)
                first = static_cast<int> (i);

            end = static_cast<int> (i) + 1;
        }

    if (first < 0)
        first = end = 0;
}

int PresetsPage::movableBankCount() const
{
    int index = 0, count = 0;
    bankPosition ({}, index, count);
    return count;
}

PresetsPage::DropMark PresetsPage::dropMarkFor (const Dragged& dragged, juce::Point<int> position) const
{
    DropMark mark;

    if (dragged.kind == Dragged::Kind::preset)
    {
        if (bankList.getBounds().contains (position))
        {
            // dropped on another bank: the preset moves there
            const auto local = bankList.getLocalPoint (this, position);
            const int row = bankList.getRowContainingPosition (local.x, local.y);
            const int index = row - kFirstBankRow;

            if (juce::isPositiveAndBelow (index, static_cast<int> (banks.size()))
                 && ! banks[static_cast<size_t> (index)].name.equalsIgnoreCase (dragged.preset.bank))
            {
                mark.kind = DropMark::Kind::bankRow;
                mark.row = row;
            }
        }
        else if (presetList.getBounds().contains (position) && ! isNarrowed())
        {
            // dropped between the presets of its own bank: it goes there (beyond either end of the bank: first or last)
            int first = 0, end = 0;
            groupRange (dragged.preset.bank, first, end);

            if (end > first)
            {
                const auto local = presetList.getLocalPoint (this, position);
                mark.kind = DropMark::Kind::presetGap;
                mark.row = juce::jlimit (first, end, presetList.getInsertionIndexForPosition (local.x, local.y));
            }
        }
    }
    else if (dragged.kind == Dragged::Kind::bank && bankList.getBounds().contains (position))
    {
        const auto local = bankList.getLocalPoint (this, position);
        mark.kind = DropMark::Kind::bankGap;
        mark.row = juce::jlimit (kFirstBankRow, kFirstBankRow + movableBankCount(),
                                 bankList.getInsertionIndexForPosition (local.x, local.y));
    }

    return mark;
}

bool PresetsPage::movePresetToRow (const PresetRef& ref, int insertionRow)
{
    int first = 0, end = 0;
    groupRange (ref.bank, first, end);

    int from = -1;
    for (int i = first; i < end; ++i)
        if (rows[static_cast<size_t> (i)].kind == Row::Kind::preset && rows[static_cast<size_t> (i)].ref == ref)
            from = i - first;

    if (from < 0)
        return false;

    const int gap = juce::jlimit (0, end - first, insertionRow - first);   // the place it is dropped before, counted in the bank
    const int to = gap > from ? gap - 1 : gap;                              // the place it ends up at, once it has left its old one

    if (to == from)
        return false;

    selectPreset (ref);
    return moveSelectedPreset (to - from);
}

bool PresetsPage::moveBankToRow (const juce::String& bank, int insertionRow)
{
    int from = 0, count = 0;
    if (! bankPosition (bank, from, count))
        return false;

    const int gap = juce::jlimit (0, count, insertionRow - kFirstBankRow);
    const int to = gap > from ? gap - 1 : gap;
    return to != from && moveBank (bank, to - from);
}

bool PresetsPage::isInterestedInDragSource (const SourceDetails& details)
{
    return parseDragged (details.description).kind != Dragged::Kind::none;
}

void PresetsPage::itemDragMove (const SourceDetails& details)
{
    const auto dragged = parseDragged (details.description);
    const auto mark = dropMarkFor (dragged, details.localPosition);

    if (mark.kind != dropMark.kind || mark.row != dropMark.row)
    {
        dropMark = mark;
        repaint();
    }

    // near the top or bottom of a list it scrolls, so a long bank can be reordered in one drag
    for (auto* list : { &bankList, &presetList })
        if (auto* viewport = list->getViewport())
        {
            const auto local = viewport->getLocalPoint (this, details.localPosition);
            if (viewport->getLocalBounds().contains (local))
                viewport->autoScroll (local.x, local.y, 20, 10);
        }
}

void PresetsPage::itemDragExit (const SourceDetails&)
{
    dropMark = {};
    repaint();
}

void PresetsPage::itemDropped (const SourceDetails& details)
{
    const auto dragged = parseDragged (details.description);
    const auto mark = dropMarkFor (dragged, details.localPosition);

    dropMark = {};
    repaint();

    if (mark.kind == DropMark::Kind::presetGap)
    {
        movePresetToRow (dragged.preset, mark.row);
    }
    else if (mark.kind == DropMark::Kind::bankGap)
    {
        moveBankToRow (dragged.bank, mark.row);
    }
    else if (mark.kind == DropMark::Kind::bankRow)
    {
        const auto& bank = banks[static_cast<size_t> (mark.row - kFirstBankRow)];
        movePresetToBank (dragged.preset, bank.name, false);
    }
}

void PresetsPage::paintOverChildren (juce::Graphics& g)
{
    if (dropMark.kind == DropMark::Kind::none)
        return;

    g.setColour (ug::theme::accent);

    const auto drawGap = [this, &g] (juce::ListBox& list, int insertion, int rowCount)
    {
        const int y = rowCount == 0 ? 0
                                    : (insertion < rowCount ? list.getRowPosition (insertion, true).getY()
                                                            : list.getRowPosition (rowCount - 1, true).getBottom());
        const auto top = getLocalPoint (&list, juce::Point<int> (0, y));

        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (list.getBounds());
        g.fillRect (top.x + 2, top.y - 1, list.getWidth() - 4, 2);
    };

    if (dropMark.kind == DropMark::Kind::presetGap)
    {
        drawGap (presetList, dropMark.row, static_cast<int> (rows.size()));
    }
    else if (dropMark.kind == DropMark::Kind::bankGap)
    {
        drawGap (bankList, dropMark.row, numBankRows());
    }
    else
    {
        const auto area = getLocalArea (&bankList, bankList.getRowPosition (dropMark.row, true));
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (bankList.getBounds());
        g.drawRect (area, 2);
    }
}

juce::String PresetsPage::managedBank (int row) const
{
    juce::String name;

    if (row < 0)
        name = selectedBank;
    else if (row >= kFirstBankRow && juce::isPositiveAndBelow (row - kFirstBankRow, static_cast<int> (banks.size())))
        name = banks[static_cast<size_t> (row - kFirstBankRow)].name;

    for (const auto& bank : banks)
        if (bank.name.equalsIgnoreCase (name) && bank.folder != PresetLibrary::getFolder())
            return bank.name;   // a real folder; the home of loose presets is the presets folder itself

    return {};
}

void PresetsPage::libraryChanged (const juce::String& text, bool isError, const juce::String& selectBank)
{
    if (selectBank.isNotEmpty())
    {
        selectedBank = selectBank;
        favouritesView = false;
    }

    rescan();
    updateButtons();
    showMessage (text, isError);
}

void PresetsPage::showBankMenu (int row, juce::Component& anchor)
{
    const auto bank = managedBank (row);

    // the bank an export acts on: any bank, including "Uncategorized", but not "All presets"
    juce::String exportable = bank;
    if (exportable.isEmpty())
    {
        const auto name = row < 0 ? selectedBank : (row >= kFirstBankRow && juce::isPositiveAndBelow (row - kFirstBankRow, static_cast<int> (banks.size()))
                                                        ? banks[static_cast<size_t> (row - kFirstBankRow)].name : juce::String());
        for (const auto& info : banks)
            if (info.name.equalsIgnoreCase (name))
                exportable = info.name;
    }

    const bool presetSelected = selectedPreset.isValid() && PresetLibrary::exists (selectedPreset);

    bool selectedIsOld = false, bankHasOld = false;
    for (const auto& info : banks)
        for (const auto& preset : info.presets)
        {
            if (! preset.legacy)
                continue;

            selectedIsOld = selectedIsOld || (presetSelected && preset.ref == selectedPreset);
            bankHasOld = bankHasOld || info.name.equalsIgnoreCase (exportable);
        }

    juce::PopupMenu menu;
    menu.addItem (1, "New bank...", actions.newBank != nullptr);
    menu.addItem (2, bank.isNotEmpty() ? "Rename \"" + bank + "\"..." : juce::String ("Rename bank..."), bank.isNotEmpty() && actions.renameBank != nullptr);
    menu.addItem (3, bank.isNotEmpty() ? "Delete \"" + bank + "\"..." : juce::String ("Delete bank..."), bank.isNotEmpty() && actions.deleteBank != nullptr);
    menu.addSeparator();

    int bankIndex = 0, bankCount = 0;
    const bool movable = bank.isNotEmpty() && actions.moveBankInOrder != nullptr && bankPosition (bank, bankIndex, bankCount);
    menu.addItem (10, "Move bank up", movable && bankIndex > 0);
    menu.addItem (11, "Move bank down", movable && bankIndex < bankCount - 1);
    menu.addItem (12, exportable.isNotEmpty() ? "Notes for \"" + exportable + "\"..." : juce::String ("Bank notes..."),
                  exportable.isNotEmpty() && actions.editBankInfo != nullptr);
    menu.addSeparator();
    menu.addItem (4, "Import presets or a bank...", actions.importPresets != nullptr);
    menu.addItem (5, exportable.isNotEmpty() ? "Export \"" + exportable + "\" as a bank file..." : juce::String ("Export bank..."),
                  exportable.isNotEmpty() && actions.exportBank != nullptr);
    menu.addItem (6, presetSelected ? "Export \"" + selectedPreset.name + "\" as a preset file..." : juce::String ("Export preset..."),
                  presetSelected && actions.exportPreset != nullptr);
    menu.addItem (16, "Open the presets folder", actions.openFolder != nullptr);
    menu.addItem (17, "Rescan the presets folder", actions.rescanFolder != nullptr);
    menu.addSeparator();
    juce::String favouriteId;
    for (const auto& info : banks)
        for (const auto& preset : info.presets)
            if (presetSelected && preset.ref == selectedPreset)
                favouriteId = preset.meta.id;
    menu.addItem (9, isFavourite (favouriteId) ? "Remove \"" + selectedPreset.name + "\" from the favourites"
                                               : (presetSelected ? "Add \"" + selectedPreset.name + "\" to the favourites" : juce::String ("Add to favourites")),
                  presetSelected);
    const int missingFavourites = missingFavouriteCount();
    menu.addItem (13, missingFavourites > 0 ? "Remove " + juce::String (missingFavourites) + " favourite" + (missingFavourites == 1 ? "" : "s") + " of missing presets..."
                                             : juce::String ("Remove favourites of missing presets..."),
                  missingFavourites > 0);
    menu.addSeparator();
    menu.addItem (14, selectedIsOld ? "Save \"" + selectedPreset.name + "\" as new format (a copy)" : juce::String ("Save a preset as new format (a copy)"),
                  selectedIsOld && actions.saveAsNewFormat != nullptr);
    menu.addItem (15, bankHasOld ? "Save \"" + exportable + "\" as new format (a new bank)" : juce::String ("Save a bank as new format (a new bank)"),
                  bankHasOld && actions.saveBankAsNewFormat != nullptr);
    menu.addSeparator();
    menu.addItem (7, "Restore missing built-in presets", actions.restoreBuiltIn != nullptr);
    menu.addItem (8, "Reset built-in presets to the originals...", actions.restoreBuiltIn != nullptr);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor).withMinimumWidth (220),
                        [safe = juce::Component::SafePointer<PresetsPage> (this), bank, exportable, missingFavourites] (int result)
                        {
                            if (safe == nullptr)
                                return;

                            auto& a = safe->actions;

                            if (result == 1 && a.newBank)
                                a.newBank();
                            else if (result == 2 && a.renameBank)
                                a.renameBank (bank);
                            else if (result == 3)
                                safe->deleteBankClicked (bank);
                            else if (result == 10 || result == 11)
                                safe->moveBank (bank, result == 10 ? -1 : 1);
                            else if (result == 12 && a.editBankInfo)
                                a.editBankInfo (exportable);
                            else if (result == 4 && a.importPresets)
                                a.importPresets (safe->saveTarget().bank);
                            else if (result == 5 && a.exportBank)
                                a.exportBank (exportable);
                            else if (result == 6 && a.exportPreset)
                                a.exportPreset (safe->selectedPreset);
                            else if (result == 16)
                                safe->openFolderClicked();
                            else if (result == 17)
                                safe->rescanFolderClicked();
                            else if (result == 9)
                                safe->toggleFavourite (safe->selectedPreset);
                            else if (result == 13)
                                safe->confirm (safe->banksButton, "Remove " + juce::String (missingFavourites) + " favourite"
                                                                      + (missingFavourites == 1 ? "" : "s") + " of presets that are gone",
                                               [safe]
                                               {
                                                   const int removed = safe->removeMissingFavourites();
                                                   safe->showMessage ("Removed " + juce::String (removed) + (removed == 1 ? " favourite" : " favourites")
                                                                          + " of presets that are no longer in the library.", false);
                                               });
                            else if (result == 14 && a.saveAsNewFormat)
                                a.saveAsNewFormat (safe->selectedPreset);
                            else if (result == 15 && a.saveBankAsNewFormat)
                                a.saveBankAsNewFormat (exportable);
                            else if (result == 7 && a.restoreBuiltIn)
                                a.restoreBuiltIn (false);
                            else if (result == 8 && a.restoreBuiltIn)
                                safe->confirm (safe->banksButton, "Reset every built-in preset, including ones you changed",
                                               [safe] { safe->actions.restoreBuiltIn (true); });
                        });
}

void PresetsPage::openFolderClicked()
{
    if (! actions.openFolder)
        return;

    if (actions.openFolder())
        showMessage ("Opened the presets folder. Copy a bank folder or .ugpreset files into it, then BANKS > Rescan the presets folder.", false);
    else
        showMessage ("Could not open the presets folder.", true);
}

void PresetsPage::rescanFolderClicked()
{
    if (actions.rescanFolder)
        actions.rescanFolder();

    int presets = 0;
    const auto found = PresetLibrary::scan();
    for (const auto& bank : found)
        presets += static_cast<int> (bank.presets.size());

    const int count = static_cast<int> (found.size());
    libraryChanged ("Read the presets folder again: " + juce::String (presets) + (presets == 1 ? " preset" : " presets") + " in "
                        + juce::String (count) + (count == 1 ? " bank." : " banks."), false);
}

void PresetsPage::deleteBankClicked (const juce::String& bank)
{
    if (bank.isEmpty() || ! actions.deleteBank)
        return;

    int count = 0;
    for (const auto& info : banks)
        if (info.name.equalsIgnoreCase (bank))
            count = static_cast<int> (info.presets.size());

    confirm (banksButton, "Delete \"" + bank + "\" and its " + juce::String (count) + (count == 1 ? " preset" : " presets")
                              + " (to the Recycle Bin)",
            [this, bank]
            {
                if (actions.deleteBank (bank))
                {
                    if (selectedBank.equalsIgnoreCase (bank))
                        selectedBank = {};

                    if (selectedPreset.bank.equalsIgnoreCase (bank))
                    {
                        selectedPreset = {};
                        nameField.setText ({}, false);
                    }

                    rescan();
                    updateButtons();
                    showMessage ("Deleted the bank \"" + bank + "\".", false);
                }
                else
                {
                    showMessage ("Could not delete the bank.", true);
                }
            });
}

void PresetsPage::renameClicked()
{
    const auto from = selectedPreset;
    const auto to = typedName();

    if (! from.isValid() || to.isEmpty())
        return;

    if (PresetLibrary::exists ({ from.bank, to }) && ! to.equalsIgnoreCase (from.name))
    {
        showMessage ("A preset called \"" + to + "\" already exists in this bank.", true);
        return;
    }

    if (actions.rename && actions.rename (from, to))
    {
        selectedPreset = { from.bank, to };
        rescan();
        refresh (true);
        updateButtons();
        showMessage ("Renamed to \"" + to + "\".", false);
    }
    else
    {
        showMessage ("Could not rename the preset.", true);
    }
}

void PresetsPage::deleteClicked()
{
    const auto preset = selectedPreset;
    if (! preset.isValid())
        return;

    confirm (deleteButton, "Delete \"" + preset.name + "\"", [this, preset]
    {
        if (actions.remove && actions.remove (preset))
        {
            selectedPreset = {};
            nameField.setText ({}, false);
            rescan();
            updateButtons();
            showMessage ("Deleted \"" + preset.name + "\".", false);
        }
        else
        {
            showMessage ("Could not delete the preset.", true);
        }
    });
}
} // namespace ug
