# SC4Radio-Station

**Pick a radio station in SimCity 4 and hear only its music.**

[![Build](https://github.com/UlisseWolf/SC4Radio-Station/actions/workflows/build.yml/badge.svg?branch=master)](https://github.com/UlisseWolf/SC4Radio-Station/actions/workflows/build.yml)
[![License: LGPL v2.1](https://img.shields.io/badge/License-LGPL_v2.1-blue.svg)](LICENSE)
![Platform](https://img.shields.io/badge/platform-Windows%20(x86)-lightgrey)
![Game](https://img.shields.io/badge/SimCity%204-1.1.641-green)

SC4Radio-Station is a DLL plugin for SimCity 4 Deluxe / Rush Hour (version 1.1.641). By default the game decides the
music for you: the *Region* station plays in the region view and the *Mayor* station in a city. With this plugin you
choose the station yourself, it keeps playing when you switch views, and adding a station takes nothing more than a
folder of MP3 files.

The idea comes from [ExtendedRadio](https://github.com/AlphaGaming7780/ExtendedRadio) for Cities: Skylines II. The
plugin is built on the [gzcom-dll](https://github.com/SC4SDK/gzcom-dll) SDK.

> **Status:** version 1.3.0, tested in game with SimCity 4 Deluxe 1.1.641 (Steam), station packs included. Bug
> reports are welcome.
>
> **New to custom stations?** Read the manual [Creating a Radio Station](docs/Creating-a-Radio-Station.pdf) (PDF).

---

## Contents

- [Features](#features)
- [Requirements](#requirements)
- [Installation](#installation)
- [Usage](#usage)
- [Adding a station](#adding-a-station) ([PDF manual](docs/Creating-a-Radio-Station.pdf))
- [Station packs (.sc4radio)](#station-packs-sc4radio)
- [Configuration](#configuration)
- [How it works](#how-it-works)
- [Building from source](#building-from-source)
- [Releases](#releases)
- [Troubleshooting](#troubleshooting)
- [Contributing](#contributing)
- [Changelog](Changelog.md)
- [Credits](#credits)
- [License](#license)

## Features

- **Lock a station.** The station you choose keeps playing in the region view and in every city; the game's automatic
  switching is redirected to it.
- **Custom stations without configuration.** A folder of MP3 files in `Plugins\085-radio-stations` is a station,
  named after the folder, with its logo taken from an image in the folder. No `.ini`, `.id` or DAT file to write.
- **Radio button.** A radio icon over the game window, in the region view and in cities, opens the dialog with one
  click; position and visibility are set in the INI.
- **In-game dialog.** A *Radio Station* window in the game's own style: pick a station, previous / next station, skip song,
  and the music and sound effect volumes, with Accept and Cancel.
- **Quick controls.** Pick, cycle and skip straight from the cheat box (Ctrl+X).
- **Station packs.** A whole station in **one `.sc4radio` file**: music, DJ announcements, jingles, commercials and
  logo. The songs play straight from the pack, nothing is extracted; `make_station_dat.py` creates it.
- **DJ, jingles and commercials.** Like the game's stations, a station can have `DJ`, `Jingle` and `Commercials`
  clips between songs, and you choose how often they play (`DJChance`, `JingleChance`, `CommercialChance`).
- **Songs in order.** Each station plays its songs in album order, from the first: by the ID3 track number, else by
  the number at the start of the file name, else alphabetically, instead of the game's random order (`SongOrder`).
- **No silence.** Changing station starts its next song at once, and the next song follows without the game's
  4-second pause (`SongGap`).
- **Remembers your choice.** The station is saved in `SC4RadioStation.ini` and locked again at the next start.
- **Safe.** It checks every address it changes before changing it, and stays off (with a line in the log) on any
  version other than 1.1.641. Nothing is changed on disk in the game folder; all changes are made in memory while
  the game runs.

## Requirements

- SimCity 4 Deluxe or Rush Hour, **version 1.1.641** (Windows; the Steam and GOG versions are 641).
- Windows 10 or 11.
- Music turned on in the game's audio options.

## Installation

1. Download `SC4RadioStation.dll`, `SC4RadioStation.dat` and `SC4RadioStation.ini` from the
   [releases](../../releases), or [build them](#building-from-source).
2. Copy the three files to the **top level** of the Plugins folder (`Documents\SimCity 4\Plugins`), not to a
   subfolder: the game loads DLL plugins only from there. `SC4RadioStation.dat` holds the dialog and the radio
   button.
3. Start the game. `SC4RadioStation.log` appears next to the DLL and lists the stations it found:
   ```
   SC4Radio-Station 1.3.0
   Station packs (.sc4radio): enabled
   Radio directory: C:\...\SimCity 4 Deluxe Edition\Radio\
   Station 1: 'Mayor' (id kmay)
   Station 2: 'Region' (id krgn)
   Song order: track
   Song gap: 0 ms
   Clip chances: DJ 50%, jingles 10%, commercials 10%
   ```

## Usage

Click the **radio button** in the top-right corner of the game window (region view or city) to open the
**Radio Station** dialog. The cheat `Radio` (Ctrl+X) opens it too.

![Radio button](ui/RadioIcon.png)

| Control | Effect |
|---|---|
| Station list | *Automatic (game default)* or any station; the choice applies at once. |
| Logo, Now playing | Logo and name of the station that is playing, and the song: title and artist from the MP3's tags, or the file name. Updated every second. |
| < Station / Station > | Locks the previous / next station (the song does not change by itself: use Skip Song). |
| Skip Song | Next song of the current station. |
| Music, Sound Effects | On/off and volume, the same settings as the game's Audio Options. |
| Accept / Cancel | Keep the changes, or go back to the station and volumes you had when the dialog opened. |

The same actions are available as commands in the cheat box:

| Command | Effect |
|---|---|
| `Radio` | Opens the dialog (without `SC4RadioStation.dat`, a plain list of the stations). |
| `Radio <station>` | Locks a station: its number in the list, its folder name or its 4-character id (`Radio 2`, `Radio Jazz`, `Radio krgn`). |
| `Radio auto` | Back to the game's behaviour: Region music in the region view, Mayor music in cities. |
| `RadioNext` / `RadioPrev` | Locks the next / previous station. |
| `RadioSkip` | Skips to the next song. |

With `DebugCheats=true` in the INI (off by default), two commands help when testing a station:

| Command | Effect |
|---|---|
| `RadioClip DJ` / `RadioClip Jingle` / `RadioClip Commercial` | Plays a clip of the current station now, in place of what is playing; the station then goes on with its songs. |
| `RadioInfo` | Shows the current station, the song playing, how many songs, DJ clips, jingles and commercials the station has, and the song gap and chances (also written to the log). |

The game pauses while the dialog is open, as with its other dialogs.

## Adding a station

Custom stations live in the **`085-radio-stations`** folder of your Plugins folder
(`Documents\SimCity 4\Plugins\085-radio-stations`; the plugin creates it at the first start). Each subfolder is a
station:

```
Plugins\085-radio-stations\
├── Jazz FM\             the folder name is the station name
│   ├── logo.png         the station logo (optional)
│   ├── track01.mp3
│   └── track02.mp3
└── Rock City\
    ├── track01.mp3
    ├── DJ\              optional, like the game's stations
    ├── Jingle\          optional
    └── Commercials\     optional
```

- Put the audio files **directly in the station folder**. The game plays `.mp3`, `.wav` and `.xa` files and `.m3u` /
  `.pls` playlists.
- **Order:** songs play in album order, from the first, and start again from the first after the last:
  1. by the **track number in the ID3 tags** (disc number first, if set), so a tagged album needs no renaming;
  2. files without a track number by the **number at the start of the file name**: `01 - Intro.mp3`,
     `02 - First song.mp3`, ...;
  3. files with neither after them, in alphabetical order (numbers by value: `2` before `10`).

  `SongOrder=alphabetical` uses only the file names; `SongOrder=shuffle` the game's random order.
- **Logo:** `logo.png`, or else the first `.png`, `.jpg`, `.jpeg`, `.bmp` or `.gif` image in the station folder. Any
  size works: it is fitted into a 96 × 96 square, keeping its proportions; a 96 × 96 image is shown pixel for pixel.
  For the game's own stations the logo can also be in their `Music` subfolder (`Radio\Stations\Mayor\Music\`).
  The game's Region and Mayor stations are shown as **Genesis Wave FM** and **City Hall FM**, with logos built into
  the plugin (`GameStationNames`). Without an image, the plugin draws a logo with the station's initials.
- Restart the game to load new stations.
- Nothing else is needed. The game identifies stations by a 4-character name read from a `.id` file, so the plugin
  writes a hidden one in each station folder (and renames it if two stations would clash). You never edit it.
- The number 085 follows the [sc4pac](https://memo33.github.io/sc4pac/) convention: odd-numbered folders are for
  files installed by hand and are never touched by sc4pac.
- The game's own stations (`Region`, `Mayor` in `<SimCity 4 folder>\Radio\Stations`) keep working as before. The
  track check boxes of the game's audio options cover only those two; a custom station plays every file in its folder.

To share a station, zip its folder: whoever receives it extracts it into `085-radio-stations`.

The manual [Creating a Radio Station](docs/Creating-a-Radio-Station.pdf) (PDF, also in the release zip) explains
every step in detail: preparing and converting the audio files, setting the song order with tags or file names,
making a logo, testing the station, sharing it and solving common problems. It is generated by
`tools/make_manual.py` (`python tools/make_manual.py docs/Creating-a-Radio-Station.pdf`, needs ReportLab).

## Station packs (.sc4radio)

> **New in 1.1.0.** Songs and clips must be MP3 files.

A station can keep all its songs, and its logo, in **one file** instead of loose MP3 files. The folder structure does
not change: the pack goes in the station folder, and the folder name is still the station name.

```
Plugins\085-radio-stations\
└── Jazz FM\
    └── Jazz FM.sc4radio
```

Create it with the script `make_station_dat.py` (Python 3, in the release zip and in `tools/`):

```
python tools/make_station_dat.py "path\to\Jazz FM"
```

It reads the MP3 files directly in the folder (the music), those in its `DJ`, `Jingle` and `Commercials`
subfolders (announcements, jingles and commercials, as in the game's stations) and its logo (`logo.png`, or the
first image), and writes
`dist\085-radio-stations\Jazz FM\Jazz FM.sc4radio`, ready to zip. Song order, titles and artists still come from
the ID3 tags inside the MP3 files.

Nothing is extracted or copied: the songs play straight from the pack. At startup the plugin writes a hidden playlist
(`_sc4radio-station.m3u`) in the station folder, next to the hidden `.id` file, and keeps it up to date; you never
edit or share it. DJ, jingles and commercials get the same playlist in the folders the game reads them from: the game
builds them as `DJ\<language>\`, `Jingle\<language>\` and `Commercials\<language>\` inside the station folder,
so the plugin reads the folders from the loaded station and creates them, hidden, only when the pack has such clips.
Each station plays only its own commercials: the plugin points every custom station at its own
`Commercials\<language>\` folder (the game would read one folder for all the custom stations). A `.dat` file with
songs in a station folder works too.

The pack also stores the station name (the folder name when the pack is made). It is used for stations installed
by sc4pac, whose folder has another name (see below).

The format is a DBPF 1.0 archive with the songs stored uncompressed (see [`src/StationPack.h`](src/StationPack.h)).

### Distributing a station with sc4pac

> **New in 1.3.0.**

sc4pac installs a package into `Plugins\<NNN-folder>\<group>.<name>.<version>.sc4pac\` and only ships DBPF files
without checksums, so a station for sc4pac is a single `.sc4radio` pack. The plugin finds the packs in the
`.sc4pac` folders of every Plugins subfolder and loads them as stations:

- the station is named after the name stored in the pack (`make_station_dat.py` and SC4 Modding Suite write it),
  else after the `.sc4radio` file name, so the name does not change with the package version;
- the hidden `.id` file and playlists go into the package folder; sc4pac replaces that folder on every update and
  the plugin writes them again at the next start;
- DJ announcements, jingles and commercials must be inside the pack; they play like in any other station;
- a station installed by hand in `085-radio-stations` wins over an sc4pac one with the same name.

Example metadata for a station package (`150-mods` is one of the subfolders the sc4pac Main channel accepts):

```yaml
group: your-name
name: radio-jazz-fm
version: "1.0.0"
subfolder: 150-mods
dependencies:
  - ulisse-wolf:sc4-radio-station
assets:
  - assetId: your-name-radio-jazz-fm
    include:
      - "/Jazz FM\\.sc4radio$"
info:
  summary: Jazz FM, a radio station for SC4Radio-Station
```

## Languages

The dialog follows the language of the game:

- Texts the game already has (*Radio Station*, *Volume*, *Music*, *Sound*, *Accept*, *Cancel*) come from the game's
  own strings, so they appear in whatever language SimCity 4 is installed in.
- The plugin's other texts are LTEXT resources in `SC4RadioStation.dat`, in every language of the game: English, French, German, Italian, Spanish, Dutch, Danish, Swedish, Norwegian, Finnish, Russian, Portuguese, Japanese, Polish, Simplified and Traditional Chinese, Thai and Korean (UK English uses the English texts). A translation is
  stored in the English group plus the game's language ID, the same convention as the game's localized strings;
  missing translations fall back to English.

To add a language, add its texts to `TEXTS` and its offset to `LANGUAGES` in `tools/build_dat.py`, then rebuild the
DAT. Language IDs: 1 English, 2 UK English, 3 French, 4 German, 5 Italian, 6 Spanish, 7 Dutch, 8 Danish, 9 Swedish,
10 Norwegian, 11 Finnish, 13 Russian, 14 Portuguese, 15 Japanese, 16 Polish, 17 Simplified Chinese, 18 Traditional
Chinese, 19 Thai, 20 Korean.

Station names, song titles and artists are shown as they are: folder names in the Windows code page, tags in their
own encoding, all converted to UTF-8 for the game's UI.

## Configuration

`SC4RadioStation.ini`, next to the DLL:

```ini
[RadioStation]
Station=auto
RememberStation=true
SongOrder=track
SongGap=0
MusicChance=default
DJChance=default
JingleChance=default
CommercialChance=default
ShowIcon=true
IconX=-8
IconY=8
GameStationNames=true
DebugCheats=false
```

| Key | Default | Description |
|---|---|---|
| `Station` | `auto` | Station locked at startup: shown name, folder name or 4-character id; `auto` keeps the game's behaviour. |
| `RememberStation` | `true` | Saves the station chosen in the dialog or with the cheats to `Station`. |
| `SongOrder` | `track` | `track`: songs by ID3 track number, else by the number at the start of the file name; `alphabetical`: by file name; `shuffle`: the game's random order. |
| `SongGap` | `0` | Pause between two songs in milliseconds (0 to 60000). The game waits 4000; `default` restores it. |
| `MusicChance` | `default` | Chance, 0 to 100 %, that a station plays another song before moving on to its next turn (DJ, jingle, commercial). The game's value is 75; lower it for more frequent clips. |
| `DJChance`, `JingleChance`, `CommercialChance` | `default` | Chance, 0 to 100 %, that a station plays a DJ announcement, a jingle or a commercial when its turn comes between songs. `default` keeps the game's values: 50, 10 and 10. 0 = never, 100 = every time. |
| `ShowIcon` | `true` | Shows the radio button over the game window. |
| `GameStationNames` | `true` | Shows the game's Region and Mayor stations as **Genesis Wave FM** and **City Hall FM**, with their own logos (built into the DLL). `false` keeps the folder names and the initials. |
| `DebugCheats` | `false` | Enables the debug commands `RadioClip` and `RadioInfo`. |
| `IconX`, `IconY` | `-8`, `8` | Button position in pixels from the left / top edge of the game window; a negative value is measured from the right / bottom edge. |

## How it works

The game's radio is the `cRZRadio` system service (`0x1D07B39F`). When you enter a city or go back to the region,
the game sends `kMessageSetRadioStation`, whose handler calls `SetStation("kmay")` or `SetStation("krgn")`. That call
resolves the name to an index and goes through `cIGZRadio::SetStation(index)`, slot 14 of the radio's vtable.

SC4Radio-Station replaces that slot. While a station is locked, any index the game asks for is replaced with the
locked station's; the plugin's own calls use the original function. At startup it checks the vtables and the address
of every slot it uses, and does nothing if they do not match the 1.1.641 executable.

The volumes use the game's preferences (`SC4Preferences`, audio section) and the same function the Audio Options
dialog calls to apply them, with the volume ranges of the game's audio tuning, so both dialogs always agree. The
dialog is a UI script (`ui/RadioStation.ui`) built from the attributes of the game's Audio Options window and packed
into `SC4RadioStation.dat`. The radio button is a second script (`ui/RadioIcon.ui`) created as a child of the game's
main window after every `PostRegionInit` / `PostCityInit` message and brought to the front; its image is a
4-frame strip (disabled, normal, pressed, highlighted) like the game's toolbar icons.

Custom stations are loaded with the game's own station loader: the plugin points the radio at
`085-radio-stations`, empties the loader's `Stations\` and `Music\` path parts so that it scans that folder and
reads the music from each station folder, then puts the game's stations back in front of the new ones.

The game keeps each station's songs in a list that it shuffles with `rand()` every time the station is activated
(or sorts by file modification time, a mode it never uses). Unless `SongOrder=shuffle`, the plugin sets every
station to the sorted mode and replaces the station's sort function with its own, which reads the ID3 track numbers
(only the frame headers and the number frames, cached by file modification time) and relinks the list.

When the station changes, the game's `SetStation` stops the song and activates the new station, which would start
its next song only on its own schedule; the plugin then posts the same play-next message as Skip Song. After a song
ends, the station waits until a stopwatch passes 4000 ms before it picks the next one; the plugin writes `SongGap`
into that comparison, and `DJChance`, `JingleChance`, `CommercialChance` into the `rand() % 100` thresholds that
decide whether a DJ announcement, a jingle or a commercial plays when its turn comes.

Clips also need the station's clip options, which are normally off, and the game's original code never plays jingles
(it asks for an option that does not exist). The plugin answers those option checks itself: DJ announcements,
jingles and commercials are on unless their chance is 0. When the station's turn comes, the game builds the clip's
path from the clip folder and the playlist entry; for a pack clip that gives the clip folder followed by the pack
path, which the plugin recognises too. Entering a city or going back to the region stops the song, and the station
then moves on to its next turn, so a clip can follow a song that was cut short.

The song line reads the file the radio is playing from the radio itself and the title and artist from the file's
ID3v2 or ID3v1 tags, refreshed by a one-second Windows timer while the dialog is open.

A GZWinBMP window shows its image without scaling, so the plugin fits each logo into 96 × 96 with Windows Imaging
Component, saves it as a PNG in `%TEMP%\SC4RadioStation`, loads it with the game's Gimex image loader (the same call
the game uses for images read from disk) and hands the buffer to the dialog's logo window.

Station packs: the game's radio only plays files, so each song of a pack gets a virtual path
(`<pack>\<instance>\<file name>`) written in a hidden playlist, which the radio reads like any `.m3u`. The radio's
existence checks answer yes for those paths, and when the game's MP3 reader opens one, the plugin gives that reader's
internal file object functions that read the song from the pack, in memory. Nothing else in the game is affected.

The addresses and the analysis of the executable are documented in [docs/exe-analysis.md](docs/exe-analysis.md).

## Building from source

Visual Studio 2022 with the *Desktop development with C++* workload. The game is 32-bit, so the DLL must be built
for **x86 (Win32)**. The game's interfaces follow the MSVC ABI: MinGW builds compile but must not be used in game.

**Get the source**

The [gzcom-dll](https://github.com/SC4SDK/gzcom-dll) SDK is a git submodule in `vendor/gzcom-dll`, so clone with
submodules:

```sh
git clone --recursive -b staging https://github.com/UlisseWolf/SC4Radio-Station.git
```

In a copy cloned without `--recursive`, run `git submodule update --init`. A ZIP downloaded from GitHub does not
contain the submodule.

**CMake**

```sh
cmake -S . -B build -A Win32
cmake --build build --config Release
```

The DLL is `build\Release\SC4RadioStation.dll`.

**Dialog**

`SC4RadioStation.dat` is in the repository. After changing the layouts in `tools/make_ui.py` or the icon in
`tools/make_icon.py`, rebuild it with Python 3 (the icon needs [Pillow](https://pypi.org/project/pillow/)):

```sh
python tools/make_icon.py
python tools/make_ui.py
python tools/build_dat.py
```

## Releases

The workflows in `.github/workflows` run only for the `master` branch:

- `build.yml` builds the DLL on every push to `master` and every pull request into `master`, and keeps it as a
  workflow artifact with `SC4RadioStation.dat` and `SC4RadioStation.ini`. Work on `staging` is built when it is merged or proposed into
  `master`.
- `release.yml` runs for a `vMAJOR.MINOR.PATCH` tag (or `v1.0.0-rc.1` for a prerelease). It refuses tags on commits
  that are not in `master` and tags that do not match `kModVersion` in `src/Version.h`. Then the reusable workflow of
  [sc4-dll-actions](https://github.com/memo33/sc4-dll-actions) builds a zip with the DLL, the DAT, the INI, the PDF manual, `make_station_dat.py`, README, changelog,
  licenses and `SHA256SUMS.txt`, attests the zip and the DLL, and leaves them in a draft release.

To release, merge `staging` into `master`, then tag the merge commit and push the tag:

```sh
git checkout master && git merge staging && git push origin master
git tag v1.3.0 && git push origin v1.3.0
```

Anyone can check a download:

```sh
gh attestation verify SC4RadioStation-v1.3.0-win32.zip --repo UlisseWolf/SC4Radio-Station \
  --deny-self-hosted-runners --signer-repo memo33/sc4-dll-actions \
  --signer-digest c7aa3d2d748a9bd52a573a79f1f6ba78dde6f25f
```

Publishing the draft starts `sc4pac.yml`, which updates the package in an
[sc4pac](https://memo33.github.io/sc4pac/) channel with
[sc4pac-release-action](https://github.com/caspervg/sc4pac-release-action). It skips prereleases and is off until:

1. a fork of the channel exists (default `sebamarynissen/simtropolis-channel`),
2. the environment `sc4pac` (tags `v*` only) has the secret `SC4PAC_FORK_TOKEN`, a fine-grained token with
   *Contents: Read and write* on that fork,
3. the repository variable `SC4PAC_ASSET_ID` names the release zip's asset in the channel (`SC4PAC_CHANNEL` for
   another channel).

Dependabot proposes updates of the actions to `master` once a month.

## Troubleshooting

| Problem | What to check |
|---|---|
| No `SC4RadioStation.log` | The DLL must be at the top level of `Plugins`, not in a subfolder. |
| `Unsupported game build` in the log | Only version 1.1.641 is supported. |
| A logo is not shown | The log says if the image could not be read (`Cannot read the logo`); the default logo is used instead. Convert the image to PNG. |
| A station is missing from the list | It must be a subfolder of `Plugins\085-radio-stations` with audio files directly inside (not in a `Music` subfolder); the log says why a folder was skipped. Restart the game after adding it. |
| `Radio` does nothing | Type the command in the Ctrl+X box, without extra characters before it. |
| `Radio` shows a plain list instead of the dialog, or no radio button | `SC4RadioStation.dat` is missing from the top level of `Plugins`. |
| The radio button covers something | Move it with `IconX` / `IconY`, or hide it with `ShowIcon=false`. |
| The volume controls are greyed out | The log says why (`Volume controls disabled`); the station controls still work. |
| No music at all | Music must be on in the game's audio options (or in the dialog), and the station folder must contain MP3 files or a `.sc4radio` pack. |
| A `.sc4radio` station is silent | The log shows `Station '…': … .sc4radio, N songs, …` at startup and `MP3 bridge: opening …` for each song; `MP3 bridge: unexpected …` means the game build is not the expected one. Songs must be stored uncompressed (the script does it). |
| Songs play twice in a pack station | Remove the loose MP3 files once the pack is made. |
| DJ clips, jingles or commercials never play | They play only when their turn comes and their chance wins: raise `DJChance` / `JingleChance` / `CommercialChance` (100 = every time), or lower `MusicChance`. With `DebugCheats=true`, `RadioClip DJ` (or `Jingle`, `Commercial`) plays one at once, and the startup line `Station '…' lists: …` in the log says how many clips each station has. |
| A clip interrupts a song | Entering a city or going back to the region stops the song; the station then plays its next turn, which can be a clip. This is the game's behaviour. |
| An sc4pac station is missing | The log lists `Station '…' from sc4pac: …` for each pack found in a `.sc4pac` folder; the pack must be directly in the package folder. A station with the same name in `085-radio-stations` wins. |

## Contributing

Issues and pull requests are welcome. Please:

- keep calls into the radio on the verified vtable slots of `src/RadioHook.cpp`, and document new addresses in
  `docs/exe-analysis.md`;
- test with SimCity 4 1.1.641 and describe the test in the pull request.

## Credits

- [gzcom-dll](https://github.com/SC4SDK/gzcom-dll) by the SC4SDK contributors, from the original SDK by
  [nsgomez](https://github.com/nsgomez/gzcom-dll): the game interfaces the plugin uses.
- [ExtendedRadio](https://github.com/AlphaGaming7780/ExtendedRadio) by AlphaGaming7780: the inspiration for custom
  stations and radio controls.
- Andreas Roth: the German translation.
- [sc4-seamless-region](https://github.com/caspervg/sc4-seamless-region) by caspervg: the GitHub workflows, and
  [sc4-dll-actions](https://github.com/memo33/sc4-dll-actions) by memo33: the attested release build.

## License

SC4Radio-Station is released under the [GNU Lesser General Public License, version 2.1](LICENSE).

Third-party code in `vendor/`:

| Component | License |
|---|---|
| [gzcom-dll](https://github.com/SC4SDK/gzcom-dll) SDK (`vendor/gzcom-dll`, git submodule) | LGPL 2.1, see `vendor/gzcom-dll/LICENSE` |

SimCity 4 is a trademark of Electronic Arts Inc. This project is not affiliated with or endorsed by Electronic Arts.
