#pragma once
#include <memory>
#include <stdlib.h>
#include "IGameDataService.h"

class JsonGameDataService : public IGameDataService
{
public:
    JsonGameDataService();

    const GameDataEntry* GetEntry(const char* fileName) const override;
    void ToggleFavorite(const char* fileName, const char* gameCode = nullptr,
        const char* fullPath = nullptr) override;
    void ToggleCompleted(const char* fileName, const char* gameCode = nullptr,
        const char* fullPath = nullptr) override;
    bool BackfillPath(const char* fileName, const char* fullPath) override;
    bool HasUnpathedFlaggedEntry() const override;
    void RecordLaunch(const char* fileName, const char* gameCode,
        const char* fullPath, const char* lastPlayedDateTime) override;
    bool SetSaveSlot(const char* fileName, u32 saveSlot, const char* gameCode = nullptr) override;
    const GameSaveInfo* GetSaveInfo(const char* fileName, u32 saveSlot) const override;
    bool RecordSaveLaunch(const char* fileName, u32 saveSlot, bool newSave,
        const char* lastPlayedDateTime, const char* gameCode = nullptr) override;
    bool SetGameLanguage(const char* fileName, PicoLoaderGameLanguage gameLanguage,
        const char* gameCode = nullptr) override;
    void RemoveEntry(const char* fileName) override;
    bool CloseOpenSession(u32 playSeconds) override;
    u32 GetEntryCount() const override { return _entryCount; }
    const GameDataEntry& GetEntryByIndex(u32 index) const override { return _entries[index]; }
    u32 GetVersion() const override { return _version; }
    void SaveAsync(TaskQueueBase* ioTaskQueue) override;
    void SavePendingAsync(TaskQueueBase* ioTaskQueue) override;

private:
    /// @brief The saves of one game. Kept out of GameDataEntry because few games
    ///        have more than one save, and inside every entry the names would add
    ///        close to 800 bytes for each game in the file.
    struct GameSaves
    {
        GameSaveInfo saves[kMaxSaveSlot + 1];
        bool inUse = false;
    };

    /// @brief For the arrays that come from malloc: new T[n] fills the elements
    ///        in before anything can check for null, so out of memory it writes
    ///        from address 0.
    struct FreeDeleter
    {
        void operator()(void* memory) const { free(memory); }
    };

    std::unique_ptr<GameDataEntry[], FreeDeleter> _entries;
    u32 _entryCount = 0;
    u32 _entryCapacity = 0;
    /// @brief Positions in _entries by file name, so a lookup does not walk them
    ///        all: open addressing, at least twice as many slots as _entryCapacity.
    std::unique_ptr<u32[], FreeDeleter> _index;
    u32 _indexMask = 0;
    /// @brief Indexed by GameDataEntry::gameSavesIndex. Freed ones stay in the
    ///        array, marked unused, so the indices of the others hold.
    std::unique_ptr<GameSaves[], FreeDeleter> _gameSaves;
    u32 _gameSavesCount = 0;
    u32 _gameSavesCapacity = 0;
    u32 _version = 0;
    /// @brief Set when the data file was present at boot but could not be read
    ///        or parsed. Saving is then refused: writing out an empty or partial
    ///        set would overwrite the file and destroy every mark and play stat
    ///        it still holds.
    bool _loadFailed = false;
    /// @brief Set while a save is being written; the IO task clears it.
    volatile bool _saveInFlight = false;
    /// @brief Set when a save was asked for while another was being written.
    bool _savePending = false;
    String<char, FF_LFN_BUF> _sessionGameFileName;
    String<char, 8> _sessionGameCode;
    String<char, 20> _sessionStart;

    GameDataEntry* Find(const char* fileName);
    void FillIndex();
    void AddToIndex(u32 entryIndex);
    /// @brief Returns nullptr when the name cannot be stored (too long), so
    ///        callers refuse the operation instead of writing a truncated key,
    ///        and when there is no memory for one more game.
    GameDataEntry* GetOrCreateEntry(const char* fileName, const char* gameCode);
    const GameSaves* FindGameSaves(const GameDataEntry& entry) const;
    /// @brief Returns nullptr when there is no memory for it.
    GameSaves* GetOrCreateGameSaves(GameDataEntry& entry);
    void ClearSession();
    void Load();
    /// @brief What a file that cannot be read leaves: no data, and no saving.
    void DropLoadedData();
};
