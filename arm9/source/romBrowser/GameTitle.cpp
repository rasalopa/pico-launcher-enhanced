#include "common.h"
#include <string.h>
#include "GameTitle.h"

static u32 trimEnd(const TCHAR* text, u32 length)
{
    while (length > 0 && (text[length - 1] == ' ' || text[length - 1] == '_'))
        length--;
    return length;
}

static void append(TCHAR* title, u32 titleSize, u32& position, const TCHAR* text, u32 length)
{
    if (position + length >= titleSize)
        length = titleSize - 1 - position;
    memcpy(title + position, text, length);
    position += length;
}

void MakeGameTitle(const TCHAR* fileName, TCHAR* title, u32 titleSize)
{
    if (titleSize == 0)
        return;

    u32 nameLength = strlen(fileName);
    const TCHAR* dot = strrchr(fileName, '.');
    if (dot && dot != fileName)
        nameLength = dot - fileName;
    nameLength = trimEnd(fileName, nameLength);

    // tags come last, each one in brackets: "(USA, Europe) (Rev 1) [!]"
    u32 length = nameLength;
    while (length > 0 && (fileName[length - 1] == ')' || fileName[length - 1] == ']'))
    {
        TCHAR open = fileName[length - 1] == ')' ? '(' : '[';
        u32 start = length - 1;
        while (start > 0 && fileName[start - 1] != open)
            start--;
        if (start == 0)
            break;
        length = trimEnd(fileName, start - 1);
    }
    if (length == 0)
        length = nameLength;

    // No-Intro puts the subtitle after a dash with a space on each side, and an
    // article after the name, before that dash: "Legend of Zelda, The"
    u32 headLength = length;
    for (u32 i = 1; i + 2 < length; i++)
    {
        if (fileName[i] == ' ' && fileName[i + 1] == '-' && fileName[i + 2] == ' ')
        {
            headLength = i;
            break;
        }
    }
    u32 position = 0;
    // when the part before that dash is only digits, the name stays on one line:
    // the digits are the release number of a numbered set (1986 for Pokemon
    // Emerald) or part of the title (1943: The Battle of Midway)
    bool numbered = headLength < length;
    for (u32 i = 0; numbered && i < headLength; i++)
        numbered = fileName[i] >= '0' && fileName[i] <= '9';
    if (numbered)
    {
        append(title, titleSize, position, fileName, length);
        title[position] = 0;
        return;
    }
    static const char* const sArticles[] = { "The", "A", "An" };
    u32 mainLength = headLength;
    for (const char* article : sArticles)
    {
        u32 articleLength = strlen(article);
        if (headLength <= articleLength + 2)
            continue;
        u32 comma = headLength - articleLength - 2;
        if (fileName[comma] != ',' || fileName[comma + 1] != ' ' ||
            memcmp(fileName + comma + 2, article, articleLength) != 0)
            continue;
        append(title, titleSize, position, article, articleLength);
        append(title, titleSize, position, " ", 1);
        mainLength = comma;
        break;
    }
    append(title, titleSize, position, fileName, mainLength);
    // the subtitle goes to the second line, as in a DS banner
    if (headLength < length)
    {
        append(title, titleSize, position, "\n", 1);
        append(title, titleSize, position, fileName + headLength + 3, length - headLength - 3);
    }
    title[position] = 0;
}
