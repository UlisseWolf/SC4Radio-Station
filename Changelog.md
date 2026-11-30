# Changelog

All notable changes to SC4Radio-Station are listed here, newest first. Versions follow
[Semantic Versioning](https://semver.org).

## 1.3.0

- **Custom stations live in `Plugins\160-radio-stations`**, one `.sc4radio` pack per subfolder, installed by hand
  (`160-radio-stations\Jazz FM\Jazz FM.sc4radio`) or by **sc4pac** (`160-radio-stations\<package>.sc4pac\`).
  The plugin also reads the station packages sc4pac installed in **`Plugins\150-mods`** (the `.sc4pac` package
  folders with a `.sc4radio` inside), a subfolder the sc4pac Main channel already accepts. Stations in any other
  folder are not read; of two stations with the same name, the one in `160-radio-stations` wins.
  The `085-radio-stations` folder and stations of loose MP3 files are gone: make a pack of an old station with
  `make_station_dat.py`; the log names the old folders that are no longer loaded, and the plugin removes its old
  hidden files from them.
- The hidden `.id` file and playlists go next to each pack (sc4pac replaces the package folder on update;
  they are written again at the next start).
- **Only the game's own music plays from the game folder**: the Region and Mayor stations. Stations added to
  `<SimCity 4>\Radio\Stations` are no longer loaded (the log names them); make packs of them for
  `160-radio-stations`.
- Packs store the **station name** (new entry `0x5AD10CA7`, written by `make_station_dat.py` and SC4 Modding Suite),
  so a station keeps its name and 4-character id wherever it is installed; without it, the `.sc4radio` file name.
  Of two packs with the same name, the first one found wins.
- **Each station has its own commercials**: every custom station reads `<station>\Commercials\<language>\` instead
  of the folder the game shares between all custom stations; the old shared playlist is removed.
- `make_station_dat.py` writes `dist\<Station>\<Station>.sc4radio`.
- **Compact log**: by default the log lists the stations, one `Playing '<file>'` line per song from a pack, the
  station choices, `Skip song` and any problem. `DebugLog=true` in the INI (off by default) adds the details for bug
  reports: every file access of the station packs, the playlists the game reads, list sizes, logo sources.
- Manual rewritten for packs: quick start, where stations live, making the pack, sharing by hand and with sc4pac.

## 1.2.0

- The game's own stations get a name and a logo: **Genesis Wave FM** (Region) and **City Hall FM** (Mayor), with
  original logos built into the DLL (`tools/make_station_logos.py`). `GameStationNames=false` in the INI keeps the
  folder names and the initials. A logo image in the station folder (or its `Music` subfolder) still wins.
- `Radio Genesis Wave FM` and `Radio City Hall FM` lock the stations; `Radio Region`, `Radio Mayor`, `Radio krgn` and
  `Radio kmay` still work, and so does a saved station from an older version.

## 1.1.3

- The captions of the < Station, Station > and Skip Song buttons are 1 pixel higher, centred in the button.

## 1.1.2

- A 96 x 96 logo is shown pixel for pixel: the logo now fills the whole 96 x 96 frame (it was fitted into
  92 x 92, which blurred it); other sizes are scaled with high-quality cubic filtering.
- A logo for one of the game's stations can also be in its `Music` subfolder (`Radio\Stations\Mayor\Music\`,
  `Radio\Stations\Region\Music\`), where the game keeps their songs. The log names the logo of each station.
- The Volume title is 6 pixels lower, in line with the Station title.

## 1.1.1

- The dialog and the radio button speak every language of the game: German by Andreas Roth, plus French, Spanish,
  Dutch, Danish, Swedish, Norwegian, Finnish, Russian, Portuguese, Japanese, Polish, Simplified and Traditional
  Chinese, Thai and Korean (English and Italian as before; UK English uses English).
- The Radio Station dialog is 24 pixels wider, so that longer translations fit: the Skip Song button is 110 pixels
  wide (German "Überspringen" did not fit), and the station list, the song line, the volume sliders and Accept /
  Cancel are wider too.
- The music and sound volume rows are 6 pixels lower, centred in their panel.
- Manual: commercials shared by all custom stations, testing clips with `RadioClip` and `RadioInfo`, clip
  troubleshooting.

## 1.1.0

Tested in game: station packs with music, DJ and commercials, instant station change, no pause between songs.

- Station packs: a station folder can hold its songs and logo in one `.sc4radio` file (DBPF) instead of loose MP3
  files, including DJ announcements, jingles and commercials. The songs play straight from the pack through the
  game's MP3 reader: nothing is extracted. New script
  `tools/make_station_dat.py` to create a pack from a station folder.
- No pause between songs (the game waits 4 seconds), set with `SongGap` (milliseconds, `0` in the included INI).
- New settings `DJChance`, `JingleChance` and `CommercialChance` (0-100 %): how often a station plays a DJ
  announcement, a jingle or a commercial when its turn comes; `default` keeps the game's 50 / 10 / 10.
  `MusicChance` sets how often another song plays before that turn comes (game: 75). The game also needs a radio
  option for each kind, normally off, and never plays jingles (it asks the wrong option); the plugin answers these
  options itself: a kind plays unless its chance is 0.
- Changing station (dialog, cheats, Automatic) starts the new station's next song at once, instead of waiting for
  the station's own schedule, which could leave minutes of silence.
- Song names are compared by their file name only, also for playlist entries with a full path.
- Debug commands, off by default (`DebugCheats=true`): `RadioClip DJ|Jingle|Commercial` plays a clip of the
  current station now, `RadioInfo` shows the station, the song, the list sizes and the settings.
- DJ clips, jingles and commercials of a pack play: the game puts the clip folder in front of their playlist
  entries, and the plugin now finds the pack path inside such paths.
- Log lines for station packs (playlist read by the game, existence checks, MP3 reader).

## 1.0.0

First stable version, tested in game with SimCity 4 Deluxe 1.1.641 (Steam). The release candidates
0.1.0-rc.1 to rc.4 led to it: build check fixed, dialog controls and button edges fixed, songs in album order.

- Lock a radio station: the game's automatic switching between the Region and Mayor stations is redirected to the
  station you picked, so only its music plays.
- *Radio Station* dialog in the game's style (`SC4RadioStation.dat`), opened with the `Radio` cheat: station list,
  previous / next station (`< Station` / `Station >`), skip song, music and sound effect on/off and volume, Accept / Cancel.
- Radio button over the game window (region view and cities) that opens the dialog; `ShowIcon`, `IconX`, `IconY`.
- Volumes through the game's audio preferences and apply function, with the ranges of its audio tuning.
- Cheats: `Radio` (dialog), `Radio <station>` (by number, folder name or 4-character id), `Radio auto`,
  `RadioNext`, `RadioPrev`, `RadioSkip`.
- Songs play in a fixed order, from the first, instead of the game's random order: by ID3 track number (disc,
  then track), else by the number at the start of the file name, else by file name (`SongOrder=track`, default);
  `SongOrder=alphabetical` sorts by file name only, `SongOrder=shuffle` restores the game's behaviour.
- Song that is playing in the dialog: title and artist from the ID3v2 / ID3v1 tags, or the file name; refreshed
  every second.
- Languages: the game's own strings for the texts it already has (Radio Station, Volume, Music, Sound, Accept,
  Cancel); the plugin's other texts as LTEXT in English and Italian (English group + language ID).
- Station logos: `logo.png` or the first image in the station folder, fitted into 96 × 96; a logo with the initials
  when there is none. Shown in the dialog with the station that is playing.
- Custom stations from `Plugins\085-radio-stations`: one folder of audio files per station, named after the folder,
  loaded with the game's station loader after the game's own stations; the plugin manages hidden `.id` files.
- `SC4RadioStation.ini` with `Station` and `RememberStation`; `SC4RadioStation.log` next to the
  DLL.
- Checks the game build at startup and stays off on any version other than 1.1.641.
- License: GNU Lesser General Public License, version 2.1.
- Manual *Creating a Radio Station* (`docs/Creating-a-Radio-Station.pdf`, in the release zip): a detailed guide to
  building, testing and sharing a custom station.
