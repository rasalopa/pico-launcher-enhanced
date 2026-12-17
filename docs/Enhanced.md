# Enhanced Features
This fork adds a number of quality-of-life features on top of Pico Launcher. This document describes each of them.

## Controls
These controls are available in the rom browser, on top of the standard ones (see [Usage](Usage.md)):

| Input | Action |
|---|---|
| L / R | Jump to the previous or next initial (see [Jumping by initial](#jumping-by-initial)) |
| X (short press) | Toggle favorite for the highlighted game |
| X (hold ~half a second) | Toggle completed for the highlighted game |
| A on a DS game with extra saves | Pick the save to start (see [Save slots](#save-slots)) |
| SELECT + A | Launch a random game from the current folder |
| START (hold ~half a second) | Save a screenshot of both screens (see [Screenshots](#screenshots)) |
| Menu button (app bar, the three dots) | Open the menu: recently played, favorites, statistics, delete game, a new save, the game's language and the two filters (see [The menu](#the-menu)) |
| Light row (display settings) | Set the DS Lite backlight level (4 levels) |
| Folder button (display settings) | Toggle hiding empty folders |

## The menu
The app bar has three buttons: back, the menu (three dots) and display settings. The menu opens a sheet with everything the bar used to hold as icons, each with its name: Recently played, Favorites, Statistics and Delete game in two columns, then **New save** and **Language** side by side when a DS game is highlighted (see [Save slots](#save-slots) and [Game language](#game-language)), and the two filters side by side, Only favorites and Completed, whose name turns red or green while on. Tap an entry, or highlight it with the d-pad and press A. Picking a panel closes the menu and opens the panel in its place; New save starts the game; Language moves the game to its next language and a filter changes, and the menu stays open with both. B, or a tap outside the sheet, closes it and applies the filters. No app bar button hides a second action behind a hold any more; the X and START holds in the table above are unchanged.

The small button at the right of the menu's title opens the **about** sheet: Pico Launcher by the LNH team on one side, Enhanced by rasalopa on the other, then the version with the commit it was built from and the repository the build came from, and a cheat sheet of the controls that have no button of their own, three at a time; up and down scroll it. A build made from another repository names that repository there, so you can always tell where a build came from.

## Game titles
A game without a title of its own, like a GBA game or a file opened with an emulator, is shown by its file name without the extension and without the tags at the end of a No-Intro or GoodTools name: `Metroid Fusion (USA) (Rev 1).gba` shows `Metroid Fusion`. An English article (The, A or An) written after the name goes back in front, so `Legend of Zelda, The (USA).gb` shows `The Legend of Zelda`, and a subtitle after a dash with a space on each side goes to the second line, as in a DS banner: The Minish Cap under The Legend of Zelda. A name that starts with a number before that dash, like the release numbers of numbered sets, stays on one line. Every group in brackets at the end counts as a tag, so `Mario (Classic).gba` shows `Mario`; the line under the title on the top screen still has the whole file name. A DS game with a banner shows its banner title, and folders and other files keep their full name.

On the top screen, a title line that does not fit scrolls, like the file name under it. A folder or another file named by its file name is cut with an ellipsis instead, since the line under it already scrolls the whole name.

## Jumping by initial
In a folder with hundreds of games, paging through the list a screen at a time takes a
while. L and R now jump to where the previous or next initial starts, so crossing a large
folder takes a few presses instead of dozens.

R moves to the first game filed under the next initial. L moves to the top of the current
initial, and again to the top of the one before it, so getting back to the start of a long
run of games sharing an initial does not need a detour.

As you jump, the initial you landed on shows for a moment at the bottom of the touch screen,
the same way the screenshot message does, so it stays easy to see where you are without
watching the list.

Folders and games are stepped through separately, since folders are always listed first.
Games are grouped by the first character of their file name, which is what the list is
sorted by, so the jump always follows the order on screen. This means a game whose file
name starts with an article or a number is filed under that, not under its title.

L and R keep paging in the cheats, favorites and recently played lists.

## Favorites
Press X on a highlighted game to mark it as a favorite (press again to unmark). Favorites show a small heart on the top screen when highlighted. The mark belongs to that ROM **file**: moving it to another folder keeps it, renaming it starts over, and a second copy of the same game is marked separately. See [Data storage](#data-storage) if a mark is not where you expect it.

## Favorites panel
**Favorites** in the menu opens a panel listing your favorites from **every** folder, alphabetically, each with its total play time, handy when the collection is spread across many folders. Tap an entry (or highlight it and press A) to jump to that game's folder with the game preselected; press B to close.

Favorites marked before this feature existed appear in the panel after you toggle them again or launch them once (the panel needs the game's stored path). An entry whose file has moved or is gone still appears, but selecting it does nothing instead of jumping to the card root; re-mark or launch the game from its new location to update it.

## Completed games
Hold X on a highlighted game for about half a second to mark it as completed (hold again to unmark). Completed games show a small green check on the top screen when highlighted, next to the heart. Like favorites, the mark belongs to the ROM file.

## Favorites and completed filters
**Only favorites** in the menu filters the browser down to favorites. **Completed** has three states, named at its end, and each tap moves to the next: All shows every game, Hidden leaves completed games out and Only shows only them. While a filter is on, its name in the menu is red or green, and so is its icon except while the filter is highlighted, when the icon takes the theme's primary color. The browser follows the filters when the menu closes with B or a tap outside it; picking another entry, such as Statistics, leaves them as they were. With Only favorites and Only both on, only games that are favorite *and* completed remain, and with Only favorites and Hidden, the favorites not completed yet. The filters apply per folder, and folders themselves always stay visible.

Marks, play counts and play time all belong to the ROM file, so what the top screen shows and what the filter matches are the same thing (see [GameData.md](GameData.md)). Two copies of a game are marked separately, and a ROM hack no longer inherits its base game's mark. Renaming a ROM outside the launcher starts it over.

## Random game
Hold SELECT and press A to launch a random game from the folder you are currently viewing. With a filter on, it picks among the games the filter leaves. SELECT on its own does nothing, so the DSi brightness shortcut (SELECT + volume) stays free.

## DSi-only games on a DS
On a DS or DS Lite, a game made for the DSi only cannot run: the console never enters DSi mode, and launching it ends in a white screen. The launcher now checks the game's own header when you press A and, if the game is DSi-only, stays where it is and says `Needs a DSi or 3DS` at the bottom of the screen. DSiWare titles count as DSi-only too. Homebrew is left alone: many homebrew apps say DSi only in their header and still run on a DS. On a DSi or 3DS nothing changes.

## Launch tracking and play time
Every launch is recorded automatically, unless you switch that off (see below). The favorite heart and the completed check sit above the game's icon, astride the card's edge, where a gold star also marks the most launched game, the one that heads the statistics panel.

Play time is measured by the game itself, and only with the optional Pico Loader Enhanced: it counts the frames a DS game runs, and the launcher adds them up when you leave the game with the in-game exit. It shows in the statistics panel and in the favorites panel. Because of how it is counted:
- Time with the console asleep is not counted. A game that keeps running with the lid closed keeps counting.
- A session that ends by switching the console off adds nothing, and neither do games without the in-game exit, homebrew, GBA games through an emulator or the official Pico Loader.
- Play time from earlier versions, which timed a session until the next launcher boot, stays in the game data but is not shown.

If you would rather the launcher kept no record of your launches, set `"launchTracking": false` in `settings.json` (see [Usage.md](/docs/Usage.md#settings)). Launching a game then writes nothing to the game data: no launch count, no play time, no last played date. What is still written is which save a game with extra saves was started on, when it changes, so the save sheet opens on it next time, and a new save clears the name and date a deleted save left in its slot. (The launcher still remembers the last game you launched, as it always did, so it can highlight it on the next boot.) The recently played list, the statistics panel and the star of the most launched game keep showing what was recorded before, and favorites and completed marks keep working.

To leave out a single game, like `mass-storage.nds`, give its entry `"countStats": false` in `gamedata.json` (see [GameData.md](/docs/GameData.md)). Its launches are not recorded either, and it drops out of the recently played list, the statistics panel, the play time of the favorites panel and the star, with what was recorded before.

## Recently played
**Recently played** in the menu opens a list of up to 20 recently played games, most recent first, each with the date and time it was last played. Tap an entry (or highlight it and press A) to jump to that game's folder with the game preselected. Press B to close the panel.

## Statistics
**Statistics** in the menu opens a summary panel: a row of four figures with an icon each (games in the folder you are in, played, favorites, completed), your three most launched games with their counts and play time, the total play time next to their heading, and the last game you played with its date and time. File names show without their extension there. The launcher's version sits at the top-right of the panel. The version with the commit it was built from shows on the bottom screen while the launcher boots, and in the about sheet, for when you report something and need to say which build you have. Press B to close it.

## Screenshots
Hold START for about half a second to save both screens to `/_pico/screenshots` on your SD card, as BMP files.

Each hold writes two files that share a number: `shotNNN_bot.bmp` for the bottom screen and `shotNNN_top.bmp` for the top one. The number is the lowest one neither screen has taken yet, so a pair is always the two halves of one press. Up to 1000 pairs fit in the folder.

A short message appears at the bottom of the lower screen once the files are on the card. It confirms the write rather than the button press, so if something goes wrong (a full folder, a card that cannot be written to) it tells you it could not save instead; the reason only goes to the log. Holding START again while the previous pair is still being written shows `Still saving the last one`; wait a moment and try again.

A few things worth knowing:
- The two screens are recorded a couple of frames apart. The console can only capture one screen at a time, so during a fast animation the two halves of a pair will not match exactly.
- The screen flashes while the picture is taken. That is the capture, not a fault.
- The shortcut works in the file browser and in every panel that opens over it (the menu, display settings, cheats, favorites, recently played, statistics, delete confirmation). It does not work in the theme selector, which is a separate screen with its own input handling.
- The hold has to begin while the launcher is running, so a button that was already held down when it started is not read as a request.

## Deleting games
**Delete game** in the menu deletes the highlighted game; the entry is faded on anything else, such as a folder or a text file. A confirmation sheet opens first: press **X** to confirm, or A or B to cancel. Games are DS and GBA games and files opened through any other file association, except a fixed list of text, picture, video and music extensions (see [FileAssociations.md](FileAssociations.md)).

Deleting a DS or GBA game also deletes its save file (same name with a `.sav` extension, next to the ROM) and removes the game's entry from `gamedata.json`. Deleting any other ROM opened through a file association, such as a GB or SNES ROM, removes the ROM and its entry but keeps its save: the emulator may name its save its own way, and a `.sav` with the same name may belong to a DS game. When there is one, the confirmation names it as kept. Note that saves are matched by name without the extension: if `Game.gba` and `Game.nds` sit in the same folder, they share `Game.sav`, and deleting either game deletes it. With `saveLocation` set to `saves` (see [Usage.md](/docs/Usage.md#settings)), deleting a DS game deletes its save in the `saves` folder when there is one, and a save still next to the ROM is then left alone. When the folder has none, because the game was not launched since the setting was turned on, the save next to the ROM is deleted as before. The confirmation names the file that will go.

Deleting a DS game also deletes its [save slots](#save-slots), `.sav1` to `.sav9`, each by the same rule as the regular save: from the `saves` folder when it is there, otherwise next to the ROM. The confirmation says how many slot saves go with it. Only DS games have slots, so deleting a GBA game or any other ROM leaves `.sav1` files with the same name alone.

## Deleting themes

In the theme selector, the trash button at the bottom of the app bar deletes the highlighted theme's folder, with everything in it. A confirmation sheet opens first, naming the theme and its folder, since two themes can share a name: press **X** to confirm, or A or B to cancel. The selector then starts again without it, on the theme that took its place.

The theme you are using and the two that come with the launcher, `material` and `raspberry`, can't be deleted; the button is faded on them. A folder whose `theme.json` can't be read shows under its folder name and can be deleted too. Nothing is deleted when a file in the folder is read-only, when it has more than four levels of folders or 1024 files and folders, when a name can't be read back, or when the card looks damaged around it; the sheet says why, and the folder can still be deleted on a computer. The theme's `theme.json` goes first, so if a delete is cut short, what is left shows as a folder name and can be deleted again.

## Save slots
A DS game can have up to nine extra saves, `<game name>.sav1` to `<game name>.sav9`, the names TWiLight Menu++ gives them. Pressing A on a game that has any opens a sheet with the game's name and its saves: **Main save** (`<game name>.sav`, listed even before the file exists), each extra save and, while one of the nine names is free, **+ New save**, which uses the lowest free one. A or a tap on a save starts the game on it, and B closes the sheet. When the folder and file name are long enough that `<game name>.sav3` next to the game would pass about 250 bytes (a Japanese character takes 3), picking Save 3 shows `Name too long for Save 3` and the game doesn't start; a shorter file or folder name fixes it. Main save is not affected. A game in a folder whose own path is that long shows `Folder path too long` for every save, and a game can also be turned away with `Couldn't read the game` when the card fails to read at that moment. The sheet opens on the save the game was started on last time. SELECT + A opens it too when the random pick has extra saves. Next to each save is the day and month the game was last started on it, which stays as it was while launch tracking is off, and a save named in PicoDex shows that name in place of Main save or Save N. A game without extra saves starts right away; to give it its first one, highlight it and pick **New save** in the menu, which names the save it will use (`Save 1`) and starts the game on it. New save is only in the menu while a DS game is highlighted, and is faded when all nine names are taken. Deleting the game deletes its extra saves too (see [Deleting games](#deleting-games)).

## Game language
A DS game starts in the language set in the console's settings. **Language** in the menu, next to New save, gives the highlighted DS game another one. Each A or tap moves to the next language, and the entry names it at its end: **Console** first, then the languages of the game's region, then Console again. A US game, for example, goes Console, English, French, Spanish. The game starts in the language picked from then on, and the choice belongs to that ROM file, like the favorite and completed marks.

The languages on offer are the ones of the game's region, taken from the last letter of its game code: English, French and Spanish for the US, English, French, German, Italian and Spanish for Europe, English for Australia, Japanese for Japan, Chinese for China, Korean for Korea, and all eight for a game sold everywhere. The ROM doesn't say which languages a game has, and some games lack a few of their region's: one without the language picked starts in its own, the way the US Shantae: Risky's Revenge, which only has English, does with French. Console gives the game the console's language, except that a DSi game running in DSi mode gets one of its region's languages when the console's isn't one of them. Some games read the language from the console's settings again after they start, and those keep the console's language whatever Language says. Homebrew reads it from the console too, so it usually keeps the console's language. GBA games and other files have no Language entry.

Language is faded and does nothing when the launcher can't read the game's code, and with a Pico Loader that can't set a game's language: the official Pico Loader v1.7.1 and earlier, and Pico Loader Enhanced v1.0.1 and earlier.

## In-game exit keys
With the optional Pico Loader Enhanced, holding L + R + Right + Select for a moment in a DS game goes back to the launcher. Other keys can be set with `exitCombo` in `settings.json` (see [Usage.md](/docs/Usage.md#settings)), for example `"exitCombo": "L+R+Start+Down"`. The names are L, R, Start, Select, Up, Down, Left and Right, joined by `+` in any order.

The combo needs at least three keys, with Start or Select among them. Left with Right and Up with Down can't be held together on the d-pad, and L + R + Start + Select resets many games before the exit is held long enough, so those are not taken, and neither are A, B, X and Y. A combo the loader doesn't take, or a name it doesn't know, gives L + R + Right + Select. Holding the combo for about three quarters of a second leaves the game and loses what wasn't saved, so pick keys the game doesn't keep held. It needs a Pico Loader Enhanced newer than v1.0.1.

## Cheats
The cheat list wraps around at both ends: pressing up on the first entry jumps to the last
one, and pressing down on the last entry comes back to the first, so the bottom of a long
cheat database is one press away from the top. Inside a sub-category, pressing up from the
first entry still moves to the back button, as before; the wrap happens where there is
nothing above the list to move to.

The sheet also shows a small `X: all off` hint next to the cheat description while cheats
are listed. Pressing X disables every cheat at once. The launcher supported this already,
but nothing on screen said so. Handy to make sure no code is active before going online or
starting a speedrun.

## Screen brightness (DS Lite)
The display settings sheet (gear button in the app bar) has a **Light** row with the DS Lite's four backlight levels. Tapping a level applies it immediately, and the choice is remembered and restored on every boot. It also stays active inside the game you launch, until the console powers off.

Until you pick a level the launcher leaves the firmware's brightness untouched. On an original DS, a DSi, or a 3DS running the launcher from a DSpico, the row is not shown: the original DS has no brightness levels, and the DSi and 3DS set brightness from their own system menu.

## Hide empty folders
The display settings sheet has a folder toggle that hides folders containing no visible games, homebrew or media of their own (banner, BGM and other system files don't count as content). It's off by default; toggling it refreshes the folder you're currently viewing immediately. While it is on, its circle takes the same color as the chosen options below it.

Subfolders are followed a few levels deep, so a folder containing only other empty folders is hidden too. Launcher support folders (names starting with `_`) are always kept.

Emptiness means "has nothing in it", independently of the favorites and completed filters. With one of those filters on you can therefore still see a folder that turns out to hold nothing matching it. Checking the filters here meant reading every ROM in every folder on each navigation, which was slow enough that folders started reappearing.

## Per-folder music
Place a `bgm.bcstm` file directly inside a folder to give it its own background music. It uses the same DSP-ADPCM `.bcstm` format as theme music (see [Themes](Themes.md)) and supports looping. The music starts when you enter the folder and switches back to the theme music when you leave. Each folder is checked independently: subfolders do not inherit their parent's music.

The `bgm.bcstm` file itself is not shown in the rom browser (file extensions without an association are hidden).

## Time-of-day theme backgrounds
Custom themes can provide night variants of their backgrounds: place `topbg_night.bin` and/or `bottombg_night.bin` next to `topbg.bin` and `bottombg.bin` in the theme folder (same 256x192, 15 bpp format). Between 20:00 and 6:59 the night variants are used when present. The time is checked when the launcher starts. Delete the `_night` files to disable the effect.

`tools/make_night_bg.py` can generate night variants from a theme's existing backgrounds; see [Tools.md](Tools.md).

## Data storage
Favorites, completed marks, launch counts, play time, the recents list and each game's save slot and language are all stored in a single file, `/_pico/gamedata.json`, written by the launcher itself. Saves are atomic, and if the file ever fails to parse the launcher refuses to overwrite it rather than starting over. Deleting the file resets all favorites and statistics.

**Each entry belongs to one ROM file, identified by its file name.** That single rule explains most surprises:

| What you see | Why |
|---|---|
| A game lost its heart and its play time | The file was renamed outside the launcher. The launcher sees a different file, so it starts over. The old entry stays in the file, unused |
| The same game in two folders has separate favorites | They are two files. Marking one does not mark the other |
| A ROM hack does not inherit the base game's marks | Same reason: different files, even though they share an internal game code |
| Two copies with the *same* file name share one entry | The name is the identity, so same name means same entry. Deleting one through the launcher removes the entry both were using |
| A game with a long file name lost its heart and its play time | An older launcher ran on the card. Versions up to v1.11.0 cannot store a file name longer than 96 bytes, and what a newer version stored for that game is gone the first time they save |
| A favorite is missing from the favorites panel | The panel only lists entries with a stored path. Marks made before that existed get one the next time you launch or re-mark the game. Entries whose file has moved or is gone are still listed, but selecting them does nothing |

Earlier versions identified a game by its internal game code instead, which made a ROM hack and its base game share one entry, and could leave the browser filter and the top screen disagreeing about the same game.

The file format is documented in [GameData.md](GameData.md) for anyone writing external tools.
