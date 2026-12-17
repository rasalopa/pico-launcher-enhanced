#pragma once
#include "fat/ff.h"
#include "core/StringUtil.h"
#include "FileInfo.h"

/// @brief Turns a game's file name into the title shown for a game without one of its
///        own, laid out like a DS banner. The extension and the tags No-Intro and
///        GoodTools put at the end, like "(USA)", "(Rev 1)" or "[!]", are left out, an
///        article moved after the name goes back in front, and the subtitle after the
///        first dash with a space on each side goes to a second line: the No-Intro
///        name of The Minish Cap gives "The Legend of Zelda\nThe Minish Cap". A name
///        made only of tags keeps them.
/// @param fileName The file name, in UTF-8.
/// @param title Where the title goes, cut to fit.
/// @param titleSize The size of title in bytes.
void MakeGameTitle(const TCHAR* fileName, TCHAR* title, u32 titleSize);

/// @brief Room for the title of a game without one of its own. Keep it out of the
///        stack: list rows are bound on the io thread, whose stack is small.
class GameTitleBuffer
{
public:
    /// @return The title of a game without one of its own (see MakeGameTitle), or
    ///         nullptr for a file that is not a game, which keeps its file name as title.
    const char16_t* Make(const FileInfo& file)
    {
        if (file.GetFileType()->GetClassification() != FileTypeClassification::Game)
            return nullptr;
        MakeGameTitle(file.GetFileName(), _utf8, sizeof(_utf8));
        StringUtil::Copy(_title, _utf8, FF_LFN_BUF + 1);
        return _title;
    }

private:
    TCHAR _utf8[FF_LFN_BUF + 1];
    char16_t _title[FF_LFN_BUF + 1];
};
