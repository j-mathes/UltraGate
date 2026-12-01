// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ParamControls.h"
#include "PresetLibrary.h"

namespace ug
{
/** Preset browser for the side panel. Banks are listed on the left ("All presets" first) with a BANKS menu below
    (New bank, Rename, Delete, Move up / down, Notes; right-click a bank for the same menu), the presets of the selected
    bank (or of every bank, grouped) on the right, with a search box and INIT above and a name field with SAVE, SAVE AS,
    INFO, MOVE, RENAME and DELETE below. MOVE changes a preset's place in its bank or moves it to another bank; Alt+Up
    and Alt+Down do the same for the highlighted preset, or for the highlighted bank in the bank list. Rows can also be
    dragged: a preset between the presets of its bank (or onto another bank in the left list), a bank between the banks.
    A click loads a preset when the mouse is released.

    Clicking (or pressing Enter on) a preset loads it; the panel stays open so presets can be auditioned. Clicking a
    preset also puts its name in the name field, so INFO, MOVE, RENAME and DELETE act on it. SAVE stores the current
    settings under the typed name in the selected bank (in the loaded preset's bank while "All presets" is selected,
    or in "Uncategorized"); SAVE AS opens the form where the bank and the preset's information can be chosen too. */
class PresetsPage : public juce::Component,
                    public juce::DragAndDropTarget
{
public:
    struct Actions
    {
        std::function<PresetRef()> current;                       // the loaded preset, empty if none
        std::function<bool (const PresetRef&)> load, save, remove;
        std::function<bool (const PresetRef&, const juce::String&)> rename;
        std::function<void (const PresetRef& suggestion)> saveAs;     // opens the SAVE AS form (name and bank to start with)
        std::function<void (const PresetRef&)> editInfo;              // opens the INFO form for a preset
        std::function<void()> init;                                   // loads the default settings (no preset)
        std::function<void()> newBank;                                // opens the NEW BANK form
        std::function<void (const juce::String& bank)> renameBank;    // opens the RENAME BANK form
        std::function<bool (const juce::String& bank)> deleteBank;
        std::function<bool (const PresetRef&, const juce::String& bank)> movePreset;
        std::function<bool (const PresetRef&, int delta)> movePresetInOrder;   // up (negative) or down in its bank
        std::function<bool (const juce::String& bank, int delta)> moveBankInOrder;
        std::function<void (const juce::String& bank)> editBankInfo;          // opens the BANK NOTES form
        std::function<void (const juce::String& targetBank)> importPresets;   // asks for files; single presets go into this bank
        std::function<void (const juce::String& bank)> exportBank;            // asks where to write the bank's .ugbank
        std::function<void (const PresetRef&)> exportPreset;                  // asks where to write the preset's .ugpreset
        std::function<void (bool overwrite)> restoreBuiltIn;                  // brings back the built-in presets (overwrite: resets them)
        std::function<void (const PresetRef&)> saveAsNewFormat;               // saves a copy of a preset of the original format in the new one
        std::function<void (const juce::String& bank)> saveBankAsNewFormat;   // the same for a bank, into a new bank
        std::function<bool()> openFolder;                                     // opens the presets folder in Explorer (false: it could not be opened)
        std::function<void()> rescanFolder;                                   // reads the presets folder again (files were copied in by hand)
        juce::String initialBank;                                     // the bank to show first (default: the loaded preset's)
    };

    explicit PresetsPage (Actions actions);
    ~PresetsPage() override;

    /** Called when Escape is pressed in the search box (the panel closes). */
    std::function<void()> onEscape;

    /** Re-reads the loaded preset: updates the highlight and optionally scrolls it into view. */
    void refresh (bool scrollToCurrent);

    /** The library changed behind the page's back (an import finished, built-in presets were restored): reads it again,
        shows `message`, and selects `selectBank` if it is given. */
    void libraryChanged (const juce::String& message, bool isError, const juce::String& selectBank = {});

    // What the page shows, for the keyboard and for tests.
    juce::StringArray getVisiblePresetNames() const;                  // the presets in the list, in order (not the headers)
    juce::StringArray getCategoryChoices() const;                     // the categories the filter offers
    juce::StringArray getTagChoices() const;                          // the tags the filter offers
    void setSearchText (const juce::String& text)                     { search.setText (text, true); }
    void setCategoryFilter (const juce::String& category);            // empty: every category
    void setTagFilter (const juce::String& tag);                      // empty: every tag
    void showBank (const juce::String& bank);                         // empty: all presets
    void showFavourites();
    /** Marks or unmarks a preset as a favourite (what the star in its row does). */
    void toggleFavourite (const PresetRef& ref);
    /** How many favourites belong to presets that are not in the library (deleted outside the plugin, or in a bank that
        was moved away). They are not shown anywhere, and stay in the settings until removed. */
    int missingFavouriteCount() const;
    /** Removes those favourites (what "Remove missing favourites" in the BANKS menu does). Returns how many. */
    int removeMissingFavourites();
    /** Alt+Up / Alt+Down, as the lists receive them: moves the highlighted preset (`inPresetList`) or the selected bank
        (`inBankList`). Returns true if the key was one of these, whether or not anything moved. */
    bool orderKeyPressed (const juce::KeyPress&, bool inPresetList, bool inBankList);
    /** Makes a preset the selected one without loading it (what clicking it does besides loading). */
    void selectPreset (const PresetRef& ref);
    /** Moves the selected preset `delta` places in its bank's play order (Alt+Up / Alt+Down in the list, or MOVE). Only
        while the list is not narrowed by a search, a filter or the Favourites view, because the places that count are
        the bank's. Returns true if it moved. */
    bool moveSelectedPreset (int delta);
    /** Moves a bank `delta` places in the list of banks (Alt+Up / Alt+Down in the bank list, or the BANKS menu). */
    bool moveBank (juce::String bank, int delta);

    // What dropping a dragged row does. A preset row can be dropped between the presets of its own bank (the row is the
    // insertion point, counted as the list's rows are, headers included) or on another bank; a bank row between the
    // banks (insertion point counted as the bank list's rows are, with All presets and Favourites first).
    bool movePresetToRow (const PresetRef& ref, int insertionRow);
    bool moveBankToRow (const juce::String& bank, int insertionRow);
    /** Moves a preset to another bank. With `follow` the browser then shows that bank (what MOVE does); without, it stays
        where it is, which suits putting several presets into banks one after the other. */
    bool movePresetToBank (PresetRef from, juce::String bank, bool follow);

    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;

    // juce::DragAndDropTarget
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails& details) override   { itemDragMove (details); }
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

private:
    class BankModel;
    class PresetModel;
    class OrderKeys;
    struct Row
    {
        enum class Kind { header, preset };
        Kind kind = Kind::preset;
        PresetRef ref;
        int number = 0;       // 1-based position in the bank (0 = do not show)
        int position = 0;     // 1-based position in the bank, always
        bool legacy = false;  // the file is in the original format
        juce::String text;    // header text
        juce::String id;      // the preset's id (favourites are kept by id)
    };

    /** Rows of the bank list: 0 is "All presets", 1 "Favourites", then one row per bank. */
    static constexpr int kFavouritesRow = 1, kFirstBankRow = 2;

    // banks list
    int numBankRows() const;
    juce::String bankRowText (int row) const;
    void paintBankRow (int row, juce::Graphics&, int width, int height, bool selected) const;
    void bankRowSelected (int row);

    // presets list
    void paintPresetRow (int row, juce::Graphics&, int width, int height, bool selected) const;
    juce::String presetRowName (int row) const;
    void presetRowClicked (int row, const juce::MouseEvent&);
    void loadRow (int row);
    bool isActive (const Row&) const;
    bool isFavourite (const juce::String& id) const;
    int countFavourites() const;
    void rebuildFilters();
    bool isNarrowed() const;                       // a search, a filter or the Favourites view hides some presets
    /** Position of a preset in its bank (0-based) and the size of the bank; false if it is not on the page. */
    bool positionOf (const PresetRef& ref, int& index, int& count) const;
    /** Position of a bank in the movable banks (those that are folders and not "Uncategorized"), and their number. */
    bool bankPosition (const juce::String& bank, int& index, int& count) const;

    // dragging rows: what a row describes itself as, and where a dragged row would land
    struct Dragged
    {
        enum class Kind { none, preset, bank };
        Kind kind = Kind::none;
        PresetRef preset;
        juce::String bank;
    };

    struct DropMark
    {
        enum class Kind { none, presetGap, bankGap, bankRow };
        Kind kind = Kind::none;
        int row = 0;   // the insertion row of a gap, or the bank row that would take the preset
    };

    juce::var presetDragDescription (int row) const;
    juce::var bankDragDescription (int row) const;
    static Dragged parseDragged (const juce::var& description);
    DropMark dropMarkFor (const Dragged&, juce::Point<int> position) const;
    void groupRange (const juce::String& bank, int& first, int& end) const;   // the rows of a bank's presets: [first, end)
    int movableBankCount() const;

    void rescan();
    void rebuildRows();
    void selectBankInList();
    PresetRef saveTarget() const;
    juce::String typedName() const;
    void updateButtons();
    void showMessage (const juce::String& text, bool isError);
    void confirm (juce::Component& anchor, const juce::String& question, std::function<void()> onYes);
    void saveClicked();
    void saveAsClicked();
    void infoClicked();
    void moveClicked();
    void renameClicked();
    void deleteClicked();

    /** The menu of the BANKS button and of a right-click on a bank row (row < 0: the selected bank). */
    void showBankMenu (int row, juce::Component& anchor);
    void openFolderClicked();
    void rescanFolderClicked();
    /** The real (folder) bank a menu acts on, or an empty string for "All presets" and the home of loose presets. */
    juce::String managedBank (int row) const;
    void deleteBankClicked (const juce::String& bank);

    Actions actions;
    juce::TextEditor search, nameField;
    juce::ComboBox categoryFilter, tagFilter;
    std::unique_ptr<BankModel> bankModel;
    std::unique_ptr<PresetModel> presetModel;
    std::unique_ptr<OrderKeys> orderKeys;
    juce::ListBox bankList { "Banks", nullptr }, presetList { "Presets", nullptr };
    StateButton saveButton, saveAsButton, infoButton, moveButton, renameButton, deleteButton, initButton, banksButton, folderButton;
    juce::Label message;

    std::vector<BankInfo> banks;     // what is on disk
    std::vector<Row> rows;           // what the presets list shows, after the bank, the filters and the search
    juce::StringArray favouriteIds;  // the favourites, read again when the library is
    juce::String selectedBank;       // empty = all presets (or the favourites)
    bool favouritesView = false;     // the "Favourites" row of the bank list is selected
    juce::String categoryText, tagText;   // the filters; empty = none
    PresetRef selectedPreset;        // RENAME and DELETE act on it
    bool updatingBankSelection = false, updatingFilters = false;
    bool needsInitialScroll = true;
    DropMark dropMark;               // where a dragged row would land, drawn over the lists
};
} // namespace ug
