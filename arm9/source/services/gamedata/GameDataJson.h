#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/// @brief Reads gamedata.json one game at a time.
///
/// Handing the whole file to ArduinoJson takes time that grows with the square
/// of the number of games: for every key of "games" the parser first looks the
/// name up among the members it already has. A DS Lite took 16 seconds to parse
/// a file of 2000 games. Here the members are walked by hand, and ArduinoJson
/// only ever sees one key or one game at a time.
namespace GameDataJson
{
    /// @brief A JSON value as it sits in the file, from its first byte to the
    ///        byte after its last. A key keeps its quotes and escapes.
    struct Span
    {
        char* begin;
        char* end;
        /// @brief Set on a value that has an object or an array inside it.
        bool nested = false;

        size_t Size() const { return (size_t)(end - begin); }
    };

    inline char* SkipWhitespace(char* p, const char* end)
    {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r'))
            p++;
        return p;
    }

    /// @brief Returns the byte after the string whose opening quote is at p, or
    ///        nullptr when it does not close before end.
    inline char* SkipString(char* p, const char* end)
    {
        for (p++; p < end; p++)
        {
            if (*p == '\\')
                p++;
            else if (*p == '"')
                return p + 1;
        }
        return nullptr;
    }

    /// @brief Returns the byte after the value that starts at p, or nullptr when it
    ///        does not end before end. It only finds where the value ends: what is
    ///        inside is checked when ArduinoJson parses it. Sets nested when an
    ///        object or an array opens inside the value.
    inline char* SkipValue(char* p, const char* end, bool& nested)
    {
        if (p >= end)
            return nullptr;
        if (*p == '"')
            return SkipString(p, end);
        if (*p == '{' || *p == '[')
        {
            uint32_t depth = 0;
            while (p < end)
            {
                if (*p == '"')
                {
                    p = SkipString(p, end);
                    if (!p)
                        return nullptr;
                    continue;
                }
                if (*p == '{' || *p == '[')
                {
                    if (++depth == 2)
                        nested = true;
                }
                else if ((*p == '}' || *p == ']') && --depth == 0)
                {
                    return p + 1;
                }
                p++;
            }
            return nullptr;
        }
        // a number, true, false or null
        while (p < end && *p != ',' && *p != '}' && *p != ']' &&
            *p != ' ' && *p != '\t' && *p != '\n' && *p != '\r')
            p++;
        return p;
    }

    /// @brief Calls onMember(key, value) for each member of the object that starts
    ///        at p, and stops when it returns false. Returns the byte after the
    ///        object, or nullptr when the object is malformed or a call failed.
    ///        Both spans are found before the call, so it may rewrite the bytes
    ///        inside them, as ArduinoJson does when it parses in place.
    template <typename TOnMember>
    char* ForEachMember(char* p, const char* end, TOnMember onMember)
    {
        p = SkipWhitespace(p, end);
        if (p >= end || *p != '{')
            return nullptr;
        p = SkipWhitespace(p + 1, end);
        if (p < end && *p == '}')
            return p + 1;
        while (p < end && *p == '"')
        {
            Span key { p, SkipString(p, end) };
            if (!key.end)
                return nullptr;
            p = SkipWhitespace(key.end, end);
            if (p >= end || *p != ':')
                return nullptr;
            p = SkipWhitespace(p + 1, end);
            Span value { p, nullptr };
            value.end = SkipValue(p, end, value.nested);
            if (!value.end || value.end == value.begin || !onMember(key, value))
                return nullptr;
            p = SkipWhitespace(value.end, end);
            if (p < end && *p == '}')
                return p + 1;
            if (p >= end || *p != ',')
                return nullptr;
            p = SkipWhitespace(p + 1, end);
        }
        return nullptr;
    }

    /// @brief True when the key is exactly the given name, which has no escapes.
    inline bool KeyIs(const Span& key, const char* name)
    {
        size_t length = strlen(name);
        return key.Size() == length + 2 && !memcmp(key.begin + 1, name, length);
    }

    /// @brief The most values the span can hold: each one after the first is
    ///        preceded by a comma or a colon. Strings may hold either, which only
    ///        makes the count larger.
    inline uint32_t CountValues(const Span& span)
    {
        uint32_t count = 1;
        for (const char* p = span.begin; p < span.end; p++)
            count += *p == ',' || *p == ':';
        return count;
    }
}
