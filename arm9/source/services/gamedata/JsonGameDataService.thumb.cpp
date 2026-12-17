#include "common.h"
#include <memory>
#include <string.h>
#include <stdlib.h>
#include <malloc.h>
#include "json/ArduinoJson.h"
#include "fat/File.h"
#include "core/task/TaskQueue.h"
#include "JsonGameDataService.h"
#include "GameDataJson.h"

#pragma GCC optimize("Os")

#define GAME_DATA_FILE_PATH   "/_pico/gamedata.json"
// written first, then renamed over the real file, so an interrupted save cannot
// leave the live file truncated (see SaveAsync)
#define GAME_DATA_TEMP_PATH   "/_pico/gamedata.tmp"
#define KEY_GAMES             "games"
#define KEY_GAME_CODE         "gameCode"
#define KEY_FAVORITE          "favorite"
#define KEY_COMPLETED         "completed"
#define KEY_COUNT_STATS       "countStats"
#define KEY_LAUNCH_COUNT      "launchCount"
#define KEY_PLAY_MINUTES      "playMinutes"
#define KEY_PLAY_SECONDS      "playSeconds"
#define KEY_LAST_PLAYED       "lastPlayed"
#define KEY_PATH              "path"
#define KEY_SAVE_SLOT         "saveSlot"
#define KEY_GAME_LANGUAGE     "gameLanguage"
#define KEY_SAVES             "saves"
#define KEY_SAVE_NAME         "name"
#define KEY_SESSION_GAME      "sessionGame"
#define KEY_SESSION_GAME_CODE "sessionGameCode"
#define KEY_SESSION_START     "sessionStart"

// The load hands ArduinoJson one game at a time (see GameDataJson.h). Strings
// are linked, not copied, so a game costs a slot for each member: its own, those
// of its "saves", and the two of each save.
#define GAME_JSON_SIZE (JSON_OBJECT_SIZE(12) +JSON_OBJECT_SIZE(IGameDataService::kMaxSaveSlot + 1) + \
    (IGameDataService::kMaxSaveSlot + 1) * JSON_OBJECT_SIZE(2))
// free entries kept for games first marked or launched in this session
#define ENTRY_HEADROOM            16
// the same for games whose saves get a name or a date
#define GAME_SAVES_HEADROOM       4

// literals, so ArduinoJson links the keys instead of copying them
static const char* const sSaveKeys[] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9" };
static_assert(sizeof(sSaveKeys) / sizeof(sSaveKeys[0]) == IGameDataService::kMaxSaveSlot + 1);

static bool isEmpty(const GameSaveInfo& save)
{
    return save.name.GetString()[0] == 0 && save.lastPlayed.GetString()[0] == 0;
}

// A file name at or over the storage limit would be silently truncated into a
// key that collides with any same-prefixed file: two roms would then share one
// entry in memory and, worse, collapse into a single json member on save, losing
// one of the two marks for good. Refuse those names instead.
static bool isStorableFileName(const char* fileName)
{
    // String<char, N> holds N characters plus the terminator, so a name of
    // exactly FF_LFN_BUF bytes fits, and FatFs returns names that long.
    return fileName && fileName[0] != 0 && strlen(fileName) <= FF_LFN_BUF;
}

// homebrew headers can hold garbage where retail games keep their code; only
// printable codes are worth storing (and safe inside the json file). "####" is
// the toolchain's placeholder, which carries no information at all.
// NOTE: the code is metadata only. It is never used to look an entry up - see
// the comment on IGameDataService::GetEntry.
static bool isUsableGameCode(const char* gameCode)
{
    if (!gameCode || gameCode[0] == 0)
        return false;
    bool allPlaceholder = true;
    for (const char* c = gameCode; *c != 0; c++)
    {
        if (*c < 0x20 || *c >= 0x7F)
            return false;
        if (*c != '#')
            allPlaceholder = false;
    }
    return !allPlaceholder;
}

// The elements are made only once malloc has returned the memory for them.
// free() runs no destructors, so the type must not need any.
template <typename T>
static T* allocateArray(u32 count)
{
    static_assert(std::is_trivially_destructible_v<T>);
    T* array = static_cast<T*>(malloc(count * sizeof(T)));
    if (array)
    {
        for (u32 i = 0; i < count; i++)
            new (&array[i]) T();
    }
    return array;
}

JsonGameDataService::JsonGameDataService()
{
    Load();
}

#define NO_ENTRY 0xFFFFFFFFu

// FNV-1a over the name folded to lower case the way strcasecmp folds it, so the
// names Find takes as equal land in the same slot
static u32 hashFileName(const char* fileName)
{
    u32 hash = 2166136261u;
    for (const char* c = fileName; *c != 0; c++)
    {
        u8 byte = (u8)*c;
        if (byte >= 'A' && byte <= 'Z')
            byte += 'a' - 'A';
        hash = (hash ^ byte) * 16777619u;
    }
    return hash;
}

GameDataEntry* JsonGameDataService::Find(const char* fileName)
{
    if (!_index)
        return nullptr;
    for (u32 slot = hashFileName(fileName) & _indexMask;; slot = (slot + 1) & _indexMask)
    {
        // Any position past the last entry ends the search, not only NO_ENTRY:
        // the empty-folder probe looks games up from the IO thread, and a new
        // game can swap the index out from under it.
        u32 entryIndex = _index[slot];
        if (entryIndex >= _entryCount)
            return nullptr;
        if (!strcasecmp(_entries[entryIndex].fileName.GetString(), fileName))
            return &_entries[entryIndex];
    }
}

// a power of two with at least twice as many slots as entries, so a lookup soon
// meets a free one
static u32 indexSlotCount(u32 entryCapacity)
{
    u32 slotCount = 32;
    while (slotCount < 2 * entryCapacity)
        slotCount *= 2;
    return slotCount;
}

void JsonGameDataService::FillIndex()
{
    for (u32 slot = 0; slot <= _indexMask; slot++)
        _index[slot] = NO_ENTRY;
    for (u32 i = 0; i < _entryCount; i++)
        AddToIndex(i);
}

void JsonGameDataService::AddToIndex(u32 entryIndex)
{
    u32 slot = hashFileName(_entries[entryIndex].fileName.GetString()) & _indexMask;
    while (_index[slot] != NO_ENTRY)
        slot = (slot + 1) & _indexMask;
    _index[slot] = entryIndex;
}

const GameDataEntry* JsonGameDataService::GetEntry(const char* fileName) const
{
    // By name only, and nothing else: every view must agree on what an entry
    // belongs to. Read-only and allocation-free (the empty-folder probe calls
    // this from the IO thread).
    return const_cast<JsonGameDataService*>(this)->Find(fileName);
}

GameDataEntry* JsonGameDataService::GetOrCreateEntry(const char* fileName, const char* gameCode)
{
    if (!isStorableFileName(fileName))
    {
        LOG_ERROR("Game data: file name too long to track (%s)\n", fileName ? fileName : "");
        return nullptr;
    }

    if (auto* existing = Find(fileName))
    {
        // keep the code fresh as metadata; it never affects which entry this is
        if (isUsableGameCode(gameCode))
            existing->gameCode = gameCode;
        return existing;
    }

    if (_entryCount == _entryCapacity)
    {
        // Load sized the array for the file, so this only makes room for new
        // games. Both new arrays are made before either is swapped in: with a
        // few thousand games one may not fit, and then this game goes untracked.
        u32 newCapacity = _entryCapacity + ENTRY_HEADROOM;
        u32 slotCount = indexSlotCount(newCapacity);
        std::unique_ptr<GameDataEntry[], FreeDeleter> newEntries(allocateArray<GameDataEntry>(newCapacity));
        std::unique_ptr<u32[], FreeDeleter> newIndex;
        if (slotCount != _indexMask + 1)
            newIndex.reset(static_cast<u32*>(malloc(slotCount * sizeof(u32))));
        if (!newEntries || (slotCount != _indexMask + 1 && !newIndex))
        {
            LOG_ERROR("Game data: not enough memory to track %s\n", fileName);
            return nullptr;
        }
        for (u32 i = 0; i < _entryCount; i++)
            newEntries[i] = _entries[i];
        _entries = std::move(newEntries);
        _entryCapacity = newCapacity;
        if (newIndex)
        {
            _index = std::move(newIndex);
            _indexMask = slotCount - 1;
            FillIndex();
        }
    }

    auto& entry = _entries[_entryCount++];
    entry = GameDataEntry();
    entry.fileName = fileName;
    if (isUsableGameCode(gameCode))
        entry.gameCode = gameCode;
    AddToIndex(_entryCount - 1);
    return &entry;
}

const JsonGameDataService::GameSaves* JsonGameDataService::FindGameSaves(const GameDataEntry& entry) const
{
    return entry.gameSavesIndex == GameDataEntry::kNoGameSaves ? nullptr : &_gameSaves[entry.gameSavesIndex];
}

JsonGameDataService::GameSaves* JsonGameDataService::GetOrCreateGameSaves(GameDataEntry& entry)
{
    if (entry.gameSavesIndex != GameDataEntry::kNoGameSaves)
        return &_gameSaves[entry.gameSavesIndex];

    u32 index = 0;
    while (index < _gameSavesCount && _gameSaves[index].inUse)
        index++;
    if (index == _gameSavesCount)
    {
        if (_gameSavesCount == _gameSavesCapacity)
        {
            u32 newCapacity = _gameSavesCapacity + GAME_SAVES_HEADROOM;
            std::unique_ptr<GameSaves[], FreeDeleter> newGameSaves(allocateArray<GameSaves>(newCapacity));
            if (!newGameSaves)
            {
                LOG_ERROR("Game data: not enough memory for save names\n");
                return nullptr;
            }
            for (u32 i = 0; i < _gameSavesCount; i++)
                newGameSaves[i] = _gameSaves[i];
            _gameSaves = std::move(newGameSaves);
            _gameSavesCapacity = newCapacity;
        }
        _gameSavesCount++;
    }
    _gameSaves[index] = GameSaves();
    _gameSaves[index].inUse = true;
    entry.gameSavesIndex = (u16)index;
    return &_gameSaves[index];
}

void JsonGameDataService::ToggleFavorite(const char* fileName, const char* gameCode,
    const char* fullPath)
{
    auto* entry = GetOrCreateEntry(fileName, gameCode);
    if (!entry)
        return;
    entry->favorite = !entry->favorite;
    if (fullPath)
        entry->path = fullPath;
    _version++;
}

void JsonGameDataService::ToggleCompleted(const char* fileName, const char* gameCode,
    const char* fullPath)
{
    auto* entry = GetOrCreateEntry(fileName, gameCode);
    if (!entry)
        return;
    entry->completed = !entry->completed;
    if (fullPath)
        entry->path = fullPath;
    _version++;
}

bool JsonGameDataService::BackfillPath(const char* fileName, const char* fullPath)
{
    if (!fullPath || fullPath[0] == 0)
        return false;
    GameDataEntry* entry = Find(fileName);
    // only fill a still-empty path on an entry a panel would navigate to
    if (!entry || entry->path.GetString()[0] != 0 || (!entry->favorite && !entry->completed))
        return false;
    entry->path = fullPath;
    _version++;
    return true;
}

bool JsonGameDataService::HasUnpathedFlaggedEntry() const
{
    for (u32 i = 0; i < _entryCount; i++)
    {
        const auto& entry = _entries[i];
        if ((entry.favorite || entry.completed) && entry.path.GetString()[0] == 0)
            return true;
    }
    return false;
}

void JsonGameDataService::RecordLaunch(const char* fileName, const char* gameCode,
    const char* fullPath, const char* lastPlayedDateTime)
{
    auto* entry = GetOrCreateEntry(fileName, gameCode);
    if (!entry)
        return;
    entry->launchCount++;
    entry->lastPlayed = lastPlayedDateTime;
    entry->path = fullPath;
    // a play session opens now and closes at the next launcher boot
    _sessionGameFileName = fileName;
    _sessionGameCode = isUsableGameCode(gameCode) ? gameCode : "";
    _sessionStart = lastPlayedDateTime;
    _version++;
}

bool JsonGameDataService::CloseOpenSession(u32 playSeconds)
{
    if (_sessionStart.GetString()[0] == 0)
        return false;

    // by name, like every other lookup: a rom renamed since its launch gets nothing
    if (auto* entry = Find(_sessionGameFileName.GetString()))
        entry->playSeconds += playSeconds;
    ClearSession();
    return true;
}

void JsonGameDataService::ClearSession()
{
    _sessionStart = "";
    _sessionGameFileName = "";
    _sessionGameCode = "";
    _version++;
}

bool JsonGameDataService::SetSaveSlot(const char* fileName, u32 saveSlot, const char* gameCode)
{
    if (saveSlot > kMaxSaveSlot)
        return false;
    // slot 0 is what a game without an entry uses already: nothing to create
    if (saveSlot == 0 && !Find(fileName))
        return false;
    auto* entry = GetOrCreateEntry(fileName, gameCode);
    if (!entry)
        return false;
    entry->saveSlot = (u8)saveSlot;
    _version++;
    return true;
}

const GameSaveInfo* JsonGameDataService::GetSaveInfo(const char* fileName, u32 saveSlot) const
{
    const auto* entry = GetEntry(fileName);
    const auto* gameSaves = entry && saveSlot <= kMaxSaveSlot ? FindGameSaves(*entry) : nullptr;
    return gameSaves ? &gameSaves->saves[saveSlot] : nullptr;
}

bool JsonGameDataService::RecordSaveLaunch(const char* fileName, u32 saveSlot, bool newSave,
    const char* lastPlayedDateTime, const char* gameCode)
{
    if (saveSlot > kMaxSaveSlot)
        return false;
    bool changed = false;
    GameDataEntry* entry = Find(fileName);
    GameSaves* gameSaves = entry && entry->gameSavesIndex != GameDataEntry::kNoGameSaves
        ? &_gameSaves[entry->gameSavesIndex] : nullptr;
    // counted before the new save below can take the only date away
    bool hasDates = false;
    if (gameSaves)
    {
        for (const auto& save : gameSaves->saves)
            hasDates |= save.lastPlayed.GetString()[0] != 0;
    }
    if (newSave && gameSaves)
    {
        // the slot's last save was deleted, and its name was for that one
        gameSaves->saves[saveSlot] = GameSaveInfo();
        changed = true;
    }
    if (lastPlayedDateTime)
    {
        if (!entry)
            entry = GetOrCreateEntry(fileName, gameCode);
        auto* newGameSaves = entry ? GetOrCreateGameSaves(*entry) : nullptr;
        if (newGameSaves)
        {
            auto& saves = newGameSaves->saves;
            // Saves from before they had dates: the one the last launch was on was
            // started at the game's lastPlayed. Only while no save has a date, as a
            // later launch with tracking off moves saveSlot and leaves lastPlayed behind.
            if (!hasDates)
                saves[entry->saveSlot].lastPlayed = entry->lastPlayed.GetString();
            saves[saveSlot].lastPlayed = lastPlayedDateTime;
            changed = true;
        }
    }
    if (changed)
        _version++;
    return changed;
}

bool JsonGameDataService::SetGameLanguage(const char* fileName, PicoLoaderGameLanguage gameLanguage,
    const char* gameCode)
{
    // the console's language is what a game without an entry gets already
    if (gameLanguage == PLOAD_GAME_LANGUAGE_AUTO && !Find(fileName))
        return false;
    auto* entry = GetOrCreateEntry(fileName, gameCode);
    if (!entry)
        return false;
    entry->gameLanguage = (u8)gameLanguage;
    _version++;
    return true;
}

void JsonGameDataService::RemoveEntry(const char* fileName)
{
    GameDataEntry* entry = Find(fileName);
    if (!entry)
        return;
    if (entry->gameSavesIndex != GameDataEntry::kNoGameSaves)
        _gameSaves[entry->gameSavesIndex].inUse = false;
    _entryCount--;
    *entry = _entries[_entryCount];
    // the last entry moved into the freed place
    FillIndex();
    _version++;
}

// a multiple of the sector size, so FatFs writes each full chunk to the card
// straight from it
#define SAVE_CHUNK_SIZE (32 * 1024)

// aligned like new(cache_align), and freed with free() like the Output
static u8* allocateChunk(u32 size)
{
    return static_cast<u8*>(memalign(32, size));
}

// malloc rather than new, for the reason given at FreeDeleter
static GameDataJson::Output* newOutput()
{
    void* memory = malloc(sizeof(GameDataJson::Output));
    return memory ? new (memory) GameDataJson::Output(SAVE_CHUNK_SIZE) : nullptr;
}

static void freeOutput(GameDataJson::Output* output)
{
    for (u32 i = 0; i < output->chunkCount; i++)
        free(output->chunks[i]);
    free(output);
}

void JsonGameDataService::SaveAsync(TaskQueueBase* ioTaskQueue)
{
    // The file existed but this run could not read it, so memory holds at most
    // a fraction of what is on the card. A save rewrites the whole file, and the
    // prune below drops every default-valued entry, so writing now would destroy
    // marks and play time for good. Better to lose this session's changes.
    if (_loadFailed)
    {
        LOG_ERROR("Game data not saved: the existing file failed to load\n");
        return;
    }

    // Each save holds the whole file in memory until it is written, and with a
    // few thousand games two copies do not fit
    if (_saveInFlight)
    {
        _savePending = true;
        return;
    }
    _savePending = false;

    // Serialization happens on the calling (main) thread: it reads _entries,
    // which a concurrent mutation could reallocate if this ran on the IO thread.
    // Only the finished chunks cross threads.
    auto* output = newOutput();
    if (!output)
    {
        LOG_ERROR("Game data not saved: not enough memory\n");
        return;
    }
    GameDataJson::Writer writer(*output, allocateChunk);
    auto string = [&writer] (const char* key, const char* value)
    {
        if (value[0] != 0)
        {
            writer.Key(key);
            writer.String(value);
        }
    };
    auto number = [&writer] (const char* key, u32 value)
    {
        if (value != 0)
        {
            writer.Key(key);
            writer.Number(value);
        }
    };
    auto flag = [&writer] (const char* key, bool value)
    {
        if (value)
        {
            writer.Key(key);
            writer.True();
        }
    };

    // the members in the order the file has always had them
    writer.BeginObject();
    writer.Key(KEY_GAMES);
    writer.BeginObject();
    for (u32 i = 0; i < _entryCount; i++)
    {
        const auto& entry = _entries[i];
        const auto* gameSaves = FindGameSaves(entry);
        bool hasSaveInfo = false;
        if (gameSaves)
        {
            for (const auto& save : gameSaves->saves)
                hasSaveInfo |= !isEmpty(save);
        }
        // entries reset back to all-default state are pruned on write
        if (!entry.favorite && !entry.completed && entry.countStats && entry.launchCount == 0 &&
            entry.playMinutes == 0 && entry.playSeconds == 0 && entry.saveSlot == 0 &&
            entry.gameLanguage == PLOAD_GAME_LANGUAGE_AUTO && !hasSaveInfo)
            continue;
        writer.Key(entry.fileName.GetString());
        writer.BeginObject();
        string(KEY_GAME_CODE, entry.gameCode.GetString());
        flag(KEY_FAVORITE, entry.favorite);
        flag(KEY_COMPLETED, entry.completed);
        // only written when off, so a file without it counts every game
        if (!entry.countStats)
        {
            writer.Key(KEY_COUNT_STATS);
            writer.False();
        }
        number(KEY_LAUNCH_COUNT, entry.launchCount);
        number(KEY_PLAY_MINUTES, entry.playMinutes);
        number(KEY_PLAY_SECONDS, entry.playSeconds);
        string(KEY_LAST_PLAYED, entry.lastPlayed.GetString());
        string(KEY_PATH, entry.path.GetString());
        number(KEY_SAVE_SLOT, entry.saveSlot);
        if (entry.gameLanguage != PLOAD_GAME_LANGUAGE_AUTO)
        {
            writer.Key(KEY_GAME_LANGUAGE);
            writer.Number(entry.gameLanguage);
        }
        if (hasSaveInfo)
        {
            writer.Key(KEY_SAVES);
            writer.BeginObject();
            for (u32 slot = 0; slot <= kMaxSaveSlot; slot++)
            {
                const auto& save = gameSaves->saves[slot];
                if (isEmpty(save))
                    continue;
                writer.Key(sSaveKeys[slot]);
                writer.BeginObject();
                string(KEY_SAVE_NAME, save.name.GetString());
                string(KEY_LAST_PLAYED, save.lastPlayed.GetString());
                writer.EndObject();
            }
            writer.EndObject();
        }
        writer.EndObject();
    }
    writer.EndObject();
    if (_sessionStart.GetString()[0] != 0)
    {
        writer.Key(KEY_SESSION_GAME);
        writer.String(_sessionGameFileName.GetString());
        string(KEY_SESSION_GAME_CODE, _sessionGameCode.GetString());
        writer.Key(KEY_SESSION_START);
        writer.String(_sessionStart.GetString());
    }
    writer.EndObject();
    if (writer.Failed())
    {
        // the file on the card stays as the last save left it
        LOG_ERROR("Game data not saved: not enough memory\n");
        freeOutput(output);
        return;
    }

    _saveInFlight = true;
    ioTaskQueue->Enqueue([this, output] (const vu8& cancelRequested)
    {
        // Write to a temporary file and only then swap it in. Opening the real
        // file with FA_CREATE_ALWAYS truncates it to zero before a single byte is
        // written, so losing power (or the card) mid-write used to leave an empty
        // file, which the next boot reads as "no data" and the next save makes
        // permanent. This way the previous file survives until a complete new one
        // exists on the card.
        bool written = false;
        {
            const auto file = std::make_unique<File>();
            if (file->Open(GAME_DATA_TEMP_PATH, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
            {
                LOG_ERROR("Couldn't open game data temp file for writing\n");
            }
            else
            {
                bool chunksWritten = true;
                for (u32 i = 0; chunksWritten && i < output->chunkCount; i++)
                {
                    u32 length = output->ChunkLength(i);
                    u32 bytesWritten;
                    chunksWritten = file->Write(output->chunks[i], length, bytesWritten) == FR_OK &&
                        bytesWritten == length;
                }
                if (!chunksWritten)
                {
                    LOG_ERROR("Error while writing game data file\n");
                }
                // Close explicitly and check it: the flush happens here, so a
                // failure at close means the temp file is incomplete. Letting the
                // destructor do it silently would rename a short file over the
                // good one.
                else if (file->Close() != FR_OK)
                {
                    LOG_ERROR("Error while flushing game data file\n");
                }
                else
                {
                    written = true;
                }
            }
        }
        if (written)
        {
            // f_rename refuses to overwrite, so the old file goes first. The
            // window this opens is a few milliseconds wide and, unlike the
            // truncate it replaces, a complete replacement is already on the card.
            f_unlink(GAME_DATA_FILE_PATH);
            if (f_rename(GAME_DATA_TEMP_PATH, GAME_DATA_FILE_PATH) != FR_OK)
            {
                LOG_ERROR("Couldn't swap in the new game data file\n");
            }
            else
            {
                LOG_DEBUG("Game data file written\n");
            }
        }
        else
        {
            f_unlink(GAME_DATA_TEMP_PATH);
        }
        freeOutput(output);
        _saveInFlight = false;
        return TaskResult<void>::Completed();
    });
}

void JsonGameDataService::SavePendingAsync(TaskQueueBase* ioTaskQueue)
{
    if (_savePending && !_saveInFlight)
        SaveAsync(ioTaskQueue);
}

void JsonGameDataService::Load()
{
    // A previous run may have died partway through the swap in SaveAsync. If it
    // died AFTER the live file was unlinked, the temp file is the only copy left
    // and deleting it here would destroy everything the atomic save exists to
    // protect - so promote it instead. Only when a live file is present is the
    // leftover a stale duplicate safe to drop.
    FILINFO tempInfo;
    if (f_stat(GAME_DATA_TEMP_PATH, &tempInfo) == FR_OK)
    {
        FILINFO liveInfo;
        if (f_stat(GAME_DATA_FILE_PATH, &liveInfo) == FR_OK)
        {
            f_unlink(GAME_DATA_TEMP_PATH);
        }
        else if (f_rename(GAME_DATA_TEMP_PATH, GAME_DATA_FILE_PATH) == FR_OK)
        {
            LOG_ERROR("Recovered game data from an interrupted save\n");
        }
    }

    const auto file = std::make_unique<File>();
    FRESULT openResult = file->Open(GAME_DATA_FILE_PATH, FA_READ | FA_OPEN_EXISTING);
    if (openResult != FR_OK)
    {
        // no file yet is the normal first run; anything else means the data is
        // there but unreachable, so saving must not overwrite it
        if (openResult != FR_NO_FILE && openResult != FR_NO_PATH)
        {
            LOG_ERROR("Couldn't open game data file (%d)\n", openResult);
            _loadFailed = true;
        }
        return;
    }

    u32 fileSize = file->GetSize();
    if (fileSize == 0)
    {
        // nothing to lose, so leave saving enabled: an empty file is what an
        // interrupted write used to leave behind
        LOG_ERROR("Game data file is empty\n");
        return;
    }

    // From here on, running out of memory is handled as a file that cannot be
    // read: the launcher starts without the data, and does not save over it.
    std::unique_ptr<u8[]> fileData(new(cache_align) u8[fileSize]);
    if (!fileData)
    {
        LOG_ERROR("Game data not read: not enough memory for %u bytes\n", fileSize);
        _loadFailed = true;
        return;
    }
    u32 bytesRead = 0;
    if (file->Read(fileData.get(), fileSize, bytesRead) != FR_OK)
    {
        LOG_ERROR("Couldn't read game data file\n");
        _loadFailed = true;
        return;
    }

    using GameDataJson::Span;
    char* data = (char*)fileData.get();
    const char* dataEnd = data + fileSize;

    // First pass, parsing nothing: count the games, and the games with names or
    // dates for their saves (in a game only "saves" nests), so each array is
    // allocated once. Growing them as the games come in would hold the old and
    // the new array at once, and with a few thousand games the two do not fit.
    u32 gameCount = 0;
    u32 gameSavesCount = 0;
    bool wellFormed = GameDataJson::ForEachMember(data, dataEnd, [&] (Span key, Span value)
    {
        if (!GameDataJson::KeyIs(key, KEY_GAMES) || *value.begin != '{')
            return true;
        return GameDataJson::ForEachMember(value.begin, value.end, [&] (Span, Span game)
        {
            gameCount++;
            gameSavesCount += game.nested;
            return true;
        }) != nullptr;
    }) != nullptr;
    if (!wellFormed)
    {
        LOG_ERROR("Couldn't parse game data file\n");
        _loadFailed = true;
        return;
    }

    _entryCapacity = gameCount + ENTRY_HEADROOM;
    _entries.reset(allocateArray<GameDataEntry>(_entryCapacity));
    _indexMask = indexSlotCount(_entryCapacity) - 1;
    _index.reset(static_cast<u32*>(malloc((_indexMask + 1) * sizeof(u32))));
    if (gameSavesCount != 0)
    {
        _gameSavesCapacity = gameSavesCount + GAME_SAVES_HEADROOM;
        _gameSaves.reset(allocateArray<GameSaves>(_gameSavesCapacity));
    }
    if (!_entries || !_index || (gameSavesCount != 0 && !_gameSaves))
    {
        LOG_ERROR("Game data not read: not enough memory for %u games\n", gameCount);
        DropLoadedData();
        return;
    }
    FillIndex();

    auto loadGame = [this] (const char* fileName, JsonVariantConst game)
    {
        auto* entry = GetOrCreateEntry(fileName, game[KEY_GAME_CODE] | "");
        // an unstorable key (too long) is skipped rather than truncated into a
        // collision; it would be unreachable from the browser anyway. Without
        // memory for it the load fails instead, as the next save would drop it.
        if (!entry)
            return !isStorableFileName(fileName);
        entry->favorite = game[KEY_FAVORITE] | false;
        entry->completed = game[KEY_COMPLETED] | false;
        entry->countStats = game[KEY_COUNT_STATS] | true;
        entry->launchCount = game[KEY_LAUNCH_COUNT] | 0u;
        entry->playMinutes = game[KEY_PLAY_MINUTES] | 0u;
        entry->playSeconds = game[KEY_PLAY_SECONDS] | 0u;
        entry->lastPlayed = game[KEY_LAST_PLAYED] | "";
        entry->path = game[KEY_PATH] | "";
        // a slot this build can't name a save for falls back to the regular one
        u32 saveSlot = game[KEY_SAVE_SLOT] | 0u;
        entry->saveSlot = saveSlot <= kMaxSaveSlot ? (u8)saveSlot : 0;
        // like the loader, anything past Korean is the console's language
        u32 gameLanguage = game[KEY_GAME_LANGUAGE] | (u32)PLOAD_GAME_LANGUAGE_AUTO;
        entry->gameLanguage = gameLanguage <= PLOAD_GAME_LANGUAGE_KOREAN ? gameLanguage : PLOAD_GAME_LANGUAGE_AUTO;
        for (auto saveJson : game[KEY_SAVES].as<JsonObjectConst>())
        {
            // "0" to "9"; like saveSlot, one this build has no save for is dropped
            const char* key = saveJson.key().c_str();
            if (key[0] < '0' || key[0] > '0' + (int)kMaxSaveSlot || key[1] != 0)
                continue;
            // Too long is dropped, not cut: a cut could split a UTF-8 character, and
            // the labels read all the bytes its first byte announces, even past the end.
            const char* name = saveJson.value()[KEY_SAVE_NAME] | "";
            const char* lastPlayed = saveJson.value()[KEY_LAST_PLAYED] | "";
            GameSaveInfo save;
            if (strlen(name) <= GameSaveInfo::kMaxNameBytes)
                save.name = name;
            if (strlen(lastPlayed) <= GameSaveInfo::kDateLength)
                save.lastPlayed = lastPlayed;
            if (!isEmpty(save))
            {
                auto* gameSaves = GetOrCreateGameSaves(*entry);
                if (!gameSaves)
                    return false;
                gameSaves->saves[key[0] - '0'] = save;
            }
        }
        return true;
    };

    // Second pass: ArduinoJson parses one key or one game at a time, in place in
    // the file's buffer, so its strings cost no copies.
    DynamicJsonDocument gameJson(GAME_JSON_SIZE);
    StaticJsonDocument<JSON_OBJECT_SIZE(1)> stringJson;
    // anything but a string reads as empty, as with the document before
    auto readString = [&stringJson] (Span value)
    {
        return deserializeJson(stringJson, value.begin, value.Size()) == DeserializationError::Ok
            ? stringJson.as<JsonVariantConst>() | "" : "";
    };
    bool parsed = GameDataJson::ForEachMember(data, dataEnd, [&] (Span key, Span value)
    {
        if (GameDataJson::KeyIs(key, KEY_GAMES))
        {
            if (*value.begin != '{')
                return true;
            return GameDataJson::ForEachMember(value.begin, value.end, [&] (Span name, Span game)
            {
                // a game with more values than it can save, from a newer version
                u32 poolSize = JSON_OBJECT_SIZE(GameDataJson::CountValues(game));
                if (poolSize > gameJson.capacity())
                    gameJson = DynamicJsonDocument(poolSize);
                if (deserializeJson(stringJson, name.begin, name.Size()) != DeserializationError::Ok ||
                    deserializeJson(gameJson, game.begin, game.Size()) != DeserializationError::Ok)
                    return false;
                // the key is a string in the buffer, so it outlives the next parse of stringJson
                return loadGame(stringJson.as<const char*>(), gameJson.as<JsonVariantConst>());
            }) != nullptr;
        }
        if (GameDataJson::KeyIs(key, KEY_SESSION_GAME))
            _sessionGameFileName = readString(value);
        else if (GameDataJson::KeyIs(key, KEY_SESSION_GAME_CODE))
            _sessionGameCode = readString(value);
        else if (GameDataJson::KeyIs(key, KEY_SESSION_START))
            _sessionStart = readString(value);
        return true;
    }) != nullptr;
    if (!parsed)
    {
        // what was read so far is dropped, as when the whole document failed
        LOG_ERROR("Couldn't parse game data file\n");
        DropLoadedData();
    }
}

void JsonGameDataService::DropLoadedData()
{
    _loadFailed = true;
    _entries.reset();
    _entryCount = _entryCapacity = 0;
    _index.reset();
    _indexMask = 0;
    _gameSaves.reset();
    _gameSavesCount = _gameSavesCapacity = 0;
    _sessionGameFileName = "";
    _sessionGameCode = "";
    _sessionStart = "";
}
