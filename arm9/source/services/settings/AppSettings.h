#pragma once
#include <memory>
#include "core/String.h"
#include "RomBrowserDisplaySettings.h"
#include "SaveLocation.h"
#include "FileAssociation.h"

class AppSettings
{
public:
    String<char, 16> language = "english";
    String<char, 64> theme = "material";
    String<char, 256> lastUsedFilePath = "";
    /// @brief DS Lite backlight level (0 = low .. 3 = max), or -1 to leave
    ///        the firmware's level untouched (the default until the user
    ///        picks one in display settings).
    s8 backlightLevel = -1;
    SaveLocation saveLocation = SaveLocation::NextToRom;
    /// @brief Whether a launch is recorded in the game data (launch count,
    ///        play time, last played). Off, nothing about launches is
    ///        written; favorites and completed marks keep working.
    bool launchTracking = true;
    /// @brief Off, Delete game is faded in the menu and does nothing, so games
    ///        and their saves can only be deleted from a computer.
    bool deleteGames = true;
    static constexpr u32 EXIT_COMBO_MAX_LENGTH = 64;
    /// @brief The in-game exit combo as settings.json has it, kept to write it back
    ///        unchanged when it fits, and its keys for Pico Loader Enhanced: 0 when it
    ///        is empty or names an unknown key, and the loader turns 0 into its default.
    String<char, EXIT_COMBO_MAX_LENGTH> exitCombo = "";
    u16 exitComboKeys = 0;
    RomBrowserDisplaySettings romBrowserDisplaySettings;

    std::unique_ptr<FileAssociation[]> fileAssociations;
    u32 numberOfFileAssociations = 0;
};