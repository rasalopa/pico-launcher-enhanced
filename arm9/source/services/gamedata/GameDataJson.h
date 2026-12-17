#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/// @brief Reads and writes gamedata.json one game at a time.
///
/// Handing the whole file to ArduinoJson takes time that grows with the square
/// of the number of games: for every key of "games" the parser first looks the
/// name up among the members it already has, and the save does the same when it
/// adds one. A DS Lite took 16 seconds to parse a file of 2000 games. Here the
/// members are walked by hand, and ArduinoJson only ever sees one key or one
/// game at a time.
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

    /// @brief The text of a whole file in chunks, all of chunkSize bytes but the
    ///        last, so no single block of memory has to hold it. With 3000
    ///        games the file is 800 KB, and after reading them the largest
    ///        free block a DS Lite had left was 880 KB.
    struct Output
    {
        static constexpr uint32_t kMaxChunks = 64;

        explicit Output(uint32_t chunkSize)
            : chunkSize(chunkSize) { }

        uint8_t* chunks[kMaxChunks];
        uint32_t chunkCount = 0;
        uint32_t chunkSize;
        size_t size = 0;

        size_t ChunkLength(uint32_t index) const
        {
            return index + 1 < chunkCount ? chunkSize : size - (size_t)index * chunkSize;
        }
    };

    /// @brief Writes objects, strings, numbers and true in the layout of
    ///        serializeJsonPretty: CRLF line breaks, two spaces for each level,
    ///        and the same escapes. Building the ArduinoJson document of 2000
    ///        games and serializing it took a DS Lite 16.5 seconds, while the
    ///        screen waited.
    class Writer
    {
    public:
        /// @param allocateChunk Returns a block of the size it is given, or
        ///        nullptr. After one fails nothing more is written, and Failed()
        ///        says so; the chunks already in output are the caller's to free.
        Writer(Output& output, uint8_t* (*allocateChunk)(uint32_t size))
            : _output(output), _allocateChunk(allocateChunk), _used(output.chunkSize) { }

        /// @brief Opens an object as the next value. The brace waits for the
        ///        first member, because an empty object is written "{}".
        void BeginObject()
        {
            _depth++;
            _hasMembers[_depth] = false;
        }

        void EndObject()
        {
            if (!_hasMembers[_depth])
            {
                Text("{}", 2);
            }
            else
            {
                Text("\r\n", 2);
                Indent(_depth - 1);
                Text("}", 1);
            }
            _depth--;
        }

        /// @brief Starts a member of the innermost object. Its value follows.
        void Key(const char* key)
        {
            Text(_hasMembers[_depth] ? ",\r\n" : "{\r\n", 3);
            _hasMembers[_depth] = true;
            Indent(_depth);
            String(key);
            Text(": ", 2);
        }

        void String(const char* text)
        {
            Text("\"", 1);
            const char* run = text;
            for (const char* p = text;; p++)
            {
                char c = *p;
                if (c != '"' && c != '\\' && (uint8_t)c >= 0x20)
                    continue;
                Text(run, (size_t)(p - run));
                if (c == 0)
                    break;
                char escaped[2] = { '\\', Escape(c) };
                // other control characters go out as they are, as in ArduinoJson
                if (escaped[1] != 0)
                    Text(escaped, 2);
                else
                    Text(p, 1);
                run = p + 1;
            }
            Text("\"", 1);
        }

        void Number(uint32_t value)
        {
            char digits[10];
            size_t count = 0;
            do
            {
                digits[sizeof(digits) - ++count] = (char)('0' + value % 10);
                value /= 10;
            } while (value != 0);
            Text(digits + sizeof(digits) - count, count);
        }

        void True() { Text("true", 4); }
        void False() { Text("false", 5); }

        bool Failed() const { return _failed; }

    private:
        static constexpr uint32_t kMaxDepth = 8;

        Output& _output;
        uint8_t* (*_allocateChunk)(uint32_t size);
        uint8_t* _chunk = nullptr;
        uint32_t _used;
        bool _failed = false;
        uint32_t _depth = 0;
        bool _hasMembers[kMaxDepth + 1];

        static char Escape(char c)
        {
            switch (c)
            {
                case '"': return '"';
                case '\\': return '\\';
                case '\b': return 'b';
                case '\f': return 'f';
                case '\n': return 'n';
                case '\r': return 'r';
                case '\t': return 't';
                default: return 0;
            }
        }

        void Indent(uint32_t depth)
        {
            static const char spaces[] = "                ";
            Text(spaces, depth * 2);
        }

        void Text(const char* text, size_t length)
        {
            while (length != 0)
            {
                if (_used == _output.chunkSize && !NextChunk())
                    return;
                size_t count = _output.chunkSize - _used;
                if (count > length)
                    count = length;
                memcpy(_chunk + _used, text, count);
                _used += count;
                _output.size += count;
                text += count;
                length -= count;
            }
        }

        bool NextChunk()
        {
            if (_failed || _output.chunkCount == Output::kMaxChunks)
            {
                _failed = true;
                return false;
            }
            uint8_t* chunk = _allocateChunk(_output.chunkSize);
            if (!chunk)
            {
                _failed = true;
                return false;
            }
            _output.chunks[_output.chunkCount++] = chunk;
            _chunk = chunk;
            _used = 0;
            return true;
        }
    };
}
