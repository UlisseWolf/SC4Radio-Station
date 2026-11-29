# SimCity 4.exe (1.1.641) – radio system

Static analysis of the Steam/Deluxe 1.1.641 executable (image base `0x400000`). Addresses are virtual addresses.
None of this has been tested in game yet.

## cRZRadio (system service)

- Service ID `0x1D07B39F` (`kRZRadioDefaultServiceId`), priority `0x7A116`. Constructor `0x8D35AB` (calls the
  cRZBaseSystemService constructor `0x91DE0F`).
- QueryInterface `0x8D2A6E`: `0x287FB697` → object, `0xE0510260` (**cIGZRadio**) → object + `0x1C`.
- Vtables: `+0x00` system service `0xACC3C0`, `+0x04` `0xACC3A4`, `+0x1C` **cIGZRadio `0xACC310`**.
- The game gets the radio with `GetSystemService(0x1D07B39F, 0xE0510260)` (`0x4EF73E`, `0x4F415D`).

## cIGZRadio vtable (`0xACC310`)

The order matches the gzcom-dll header, except where MSVC reverses a pair of overloads (`GetCurrentStation`):

| Slot | Address | Method (verified) |
|---|---|---|
| 8 | `0x8D312A` → `0x8D2C39` | `PlayNextSong(bool)`: posts `0x6AB1A480` to the audio thread |
| 9 | `0x8D3025` | `GetCurrentStation(char* name4)` |
| 10 | `0x8D300B` | `GetCurrentStation(uint32_t& index)` (index at `+0x2C`; the game reads it with `vt+0x28` in `0x4EE270`) |
| 11 | `0x8D484A` | `GetStation(const char* name4)` |
| 12 | `0x8D3048` | `GetStation(uint32_t index)` – station vector at `+0x14..+0x18` |
| 13 | `0x8D490B` | `SetStation(const char* name4, intptr_t* fade)` → resolves the index and calls **slot 14** through the vtable (`0x8D49D1`) |
| 14 | `0x8D3066` | `SetStation(uint32_t index)` – returns early if it is already the current one |
| 15 / 16 | `0x9D8564` / `0x8D2FDC` | Get/SetVolume (max `0x400`) |
| 17 | `0x8D30C7` | `GetStationCount()` |
| 19 | `0x8D38E5` | `AddStation` |
| 22 | `0x8D3733` | `RemoveAllStations(bool)` |
| 28 | `0x8D36D3` | `GetRadioDirectory(cIGZString&)` – `[begin, end)` string at `+0x38` / `+0x3C` |
| 29 | `0x8D3673` | `SetRadioDirectory` |

Station IDs are **indices** into the vector; station names are **4 bytes** (`GetStation(name)` compares exactly 4
characters).

## Station loading

- Slot 16 of the system service vtable: `0x8D49F8`. It calls `RemoveAllStations(true)`, then for every folder of
  `<radio dir>\Stations\` that contains a `*.id` file it creates a station (`new 0x100`, constructor `0x8D376E`,
  vtable `0xACC290`) and adds it. Subfolders read: `Music\`, `DJ\`, `Jingle\`, `Commercials\` (strings at
  `0xB16044..0xB16054`).
- Station init `0x8D4579`: the **name** is the name of the first `*.id` file (`_splitpath`, stored at `+0x48`), the
  description the first `*.txt` file (`+0x5C`).
- Station slot 9 (`0x8D2E5F`) copies the first 4 bytes of the name.
- Audio extensions: `*.mp3,*.wav,*.xa,*.m3u,*.pls` (`0xB16064`).

## What changes the station

- `kMessageSetRadioStation` handler `0x4EF010` (SC4 audio object, vtable `0xA94164`): `data1 == 1` → `"krgn"`
  (`0xA9411C`, region view), `data1 == 0` → `"kmay"` (`0xA94114`, city view); default fade 4000 ms (`0xB0988C`).
- `0x4EE270(name, fade, flag)`: `SetOnDemandState(false)` (slot 30), compares with the current station and calls
  `SetStation(name, fade)` (slot 13).
- The track check boxes of the audio options (`0x4F2B70..`) handle only `Radio\Stations\Region\Music\` and
  `Radio\Stations\Mayor\Music\`.

## The plugin's hook

Slot 14 (`0xACC348`) is replaced through `VirtualProtect`: while a station is locked, the index is replaced. The
plugin's own calls use the original pointer (`0x8D3066`). At startup the plugin checks the vtables and the address of
every slot it uses; if they do not match, it installs nothing.

## Audio Options dialog and volumes

UI script `0x00000000 / 0x96A006B0 / 0xCA53F06E` in `SimCity_1.dat`, top window id `0xEA53F5DB`, opened by
`0x4F5163` (creates the window from the script, sets `winproc+0x10 = [0xB43CD8]`, initialises the controls in
`0x4F44C0`).

| Control | ID |
|---|---|
| Music check box / slider | `0x8A550C50` / `0x8A550C51` |
| Sound check box / slider | `0x8A550C52` / `0x8A550C53` |
| Playlist grid, Preview, Stop | `0x8A550C56`, `0x8A550C57`, `0x8A550C58` |
| Custom Tunes check box | `0x8A550C5A` |
| Accept / Cancel | `0xEA5509E4` / `0xEA5509E3` |

Window procedure `0x4F4280`. Command messages (`cGZMessage` type 3: `dwData1` = code, `dwData2` = control id,
`dwData3` = value):

| Code | Meaning |
|---|---|
| `0x287259F6` | button clicked |
| `0x287259F7`, `0x287259F8` | check box toggled (`dwData3` = state) |
| `0x887113A3` | slider moved (`dwData3` = value) |
| `0xE8711255` | combo box selection changed |
| `0x9A1552D2` | grid |

Type 5 with `dwData1 == 0x1B` (Esc) cancels. The handler `0x4F35F0` writes the preferences and calls the apply
function:

- `[0xB43CD8]` is the `SC4Preferences*` (the object `cISC4App::GetPreferences` returns); the audio section is at
  `+0x04`: `+0x00` sound on (byte), `+0x04` sound volume, `+0x08` music volume, `+0x0C` music on.
- Sliders run from 0 to 1000; volume = min + (max − min) × slider / 1000 (`0x4F1F90`). Ranges: music
  `[0xB21A3C]`–`[0xB09884]`, sound `[0xB21A40]`–`[0xB09888]` (max `0x400`), loaded from the audio tuning exemplar
  (properties `0x4A7CB3BA..0x4A7CB3BD`, fade `0x4A7CB3BF`) by `0x4F22C0`.
- `0x4F2230` (`__thiscall`, reads only `this+0x10` = preferences): sends event `0x2A5B69C0` (sound volume, 0 when
  off) to the sound system (`0x23CECBA0`) and the message `0xAA650860` (music on, music volume).

The plugin's dialog (`ui/RadioStation.ui`, `0x00000000 / 0x96A006B0 / 0x5AD10C60`) reuses these images, fonts
and attributes, writes the same preferences and calls `0x4F2230` with a stand-in whose `+0x10` is the preferences
pointer. It checks the first bytes of `0x4F2230` and `0x4F22C0` before using them.

- The button image `0x46A006B0 / 0x144161EB` (120 × 30, four 30 × 30 frames) marks its rounded corners with the
  magenta colour key (255, 0, 255). The key is removed only when the button is drawn into a pixel buffer: the game's
  Accept / Cancel sit inside a `GZWinFlatRect` with `winflag_pbuff=yes`, and buttons over a pixel-buffered panel
  look right too. Controls inside a `GZWinBMP` panel do not pass their commands to the dialog, so the plugin keeps
  its buttons as direct children of the dialog and uses its own copy of the image with real transparency
  (`0x856DDBAC / 0x46A006B0 / 0x5AD10C73`, `ui/RadioButton.png`), with a pixel-buffered `GZWinFlatRect` behind
  Accept / Cancel as in the game.

## Radio button

- Button images are horizontal strips of 4 frames, left to right: disabled, normal, pressed, highlighted (toolbar
  icons such as Audio Options `0x46A006B0 / 0x1441631B` are 160 × 29, four 40 × 29 frames).
- The toolbar button template is the Audio Options button `0xA98F4F88` of UI `0x96A006B0 / 0xAA920991`.
- Messages (from the name table at `0xB08xxx`, pairs of id and name): `kSC4MessagePostCityInit` `0x26D31EC1`,
  `kSC4MessagePostRegionInit` `0xCBB5BB45`, `kSC4MessagePreRegionShutdown` `0x8BB5BB46`.
- The plugin's button is UI `0x96A006B0 / 0x5AD10C70` (container `0x5AD10C70`, button `0x5AD10C71`) with image
  `0x856DDBAC / 0x46A006B0 / 0x5AD10C72`, created as a child of `cISC4App::GetMainWindow()` and pulled to the front
  after each region or city init.

## Custom stations (`085-radio-stations` up to 1.2.0, `.sc4radio` packs below Plugins since 1.3.0)

- The loader `0x8D49F8` builds `<radio dir>` + `[0xB16048]` (`"Stations\"`) as the folder to scan; for each station
  `+0x70` = scanned folder + subfolder + `\`, music folder `+0x84` = `+0x70` + `[0xB1604C]` (`"Music\"`), DJ `+0xA0`
  = `+0x70` + `"DJ\"`, then Jingle and Commercials. `[0xB16048]` and `[0xB1604C]` are read only by the loader.
- `AddStation` (slot 19, `0x8D38E5`) refuses duplicates, calls the station's `SetRadio` (slot 6) and keeps the
  caller's reference; `RemoveAllStations(true)` (slot 22, `0x8D3733`) releases every station.
- The plugin AddRefs the game's stations, sets the radio directory (slot 29) to `085-radio-stations`, points the two
  globals at `""`, runs the loader, restores globals and directory, then rebuilds the list as game stations followed
  by the custom ones (AddStation takes over the extra references) and reselects the current station.

## Images from disk and GZWinBMP (station logos)

- Gimex image loader: `GetClassObject(0xA2FFB5D3, 0x02FFBB60)` (CLSID / IID of cIGZGimexFactory). The game loads
  images read from disk with slot 4, `LoadFromFile(cIGZString const& path, cIGZBuffer** out, colorType)`, colour type
  8 (R8G8B8), e.g. at `0x42BEF9` and in the image wrapper `0x6027C0` (the global `[0xB43CD0]` holds the same factory).
- `GZWinBMP`: script class id `0x82FE68C4`, interface `IGZWinBMP` = `0xC12CEA13` (name table at `0x953066`); object
  `new 0xFC`, constructor `0x9BC4BA`, cIGZWinBMP sub-object at `+0xD8` with vtable `0xADF66C`.
  - slot 3 `AsIGZWin`, slot 4 `SetImage(cIGZBuffer*)` (`0x9BC57E`: AddRef the new buffer, Release the old one, reset
    the image area to (0, 0, window width, window height) clamped to the buffer, redraw), slot 8/9 Set/GetImageRect.
  - No scaling: a buffer larger than the window is cropped, a smaller one leaves the rest empty.
- The MySim photo uses this path: `GetChildAs(0xEA9457BA, 0xC12CEA13)` then slot 4 with a buffer loaded from disk
  (`0x4385FB`).
- The plugin fits each logo into 96 × 96 on the frame colour (237, 243, 240) with WIC, writes
  `%TEMP%\SC4RadioStation\logo_<id>.png`, loads it with Gimex slot 4 (type 8) and calls slot 4 of the dialog's
  GZWinBMP `0x5AD10C6C`, after checking that the slot holds `0x9BC57E`.

## Languages and LTEXT

- Language IDs (names at `0x9247A0`): 1 English, 2 UK English, 3 French, 4 German, 5 Italian, 6 Spanish, 7 Dutch,
  8 Danish, 9 Swedish, 10 Norwegian, 11 Finnish, 12 Hebrew, 13 Russian, 14 Portuguese, 15 Japanese, 16 Polish,
  17 Simplified Chinese, 18 Traditional Chinese, 19 Thai, 20 Korean.
- The game's localized string loader (`0x603580` → `0x603300`) looks up LTEXT `0x2026960B` in group + language ID
  (`cIGZLanguageManager::GetCurrentLanguage`, slot 7) and then in the base group.
- UI scripts: `captionres` (keyword token `0x106`) is read by `0x94C58D` with the base group only, without the
  language offset. The game's own texts are in `SimCityLocale.DAT` (5963 LTEXT), which every localized install
  replaces, so `captionres` to them is already in the installed language.
- Game texts reused by the plugin: Radio Station `{0x0A554AE0, 0x8A5EA69F}`, Volume `{0x6A231EAA, 0x8BF5791D}`,
  Music `{0x6A231EAA, 0x4A602453}`, Sound `{0x0A554AF5, 0x6A6CD407}`, Accept `{0x0A554AE8, 0xEA6CD8E7}`,
  Cancel `{0x6A231EAA, 0x6A56B0BB}`.

## Current song

- `0x8D3132` plays a file through the sound object at `object+0x6C` and then calls `SetCurrentSong(path)` (slot 33,
  `0x8D50AA`), which assigns the cRZString at `iface+0x58`.
- `GetCurrentSong` (slot 32, `0x8D5092`) copies it only while the byte at `iface+0x6C` is set, with the non-virtual
  cRZString assignment `0x424380`, which writes the caller's string as a cRZString (`+4` begin, `+8` end): it must
  not be called with a string of another class. The plugin reads `[iface+0x5C, iface+0x60)` directly instead.
- Calls that are safe with the plugin's own `cIGZString`: `SetRadioDirectory` (copies with `Strlen` / `Data`,
  `0x90E20A`), Gimex `LoadFromFile` (`0x40AE00` copies with the same virtuals), `cISC4App::GetUserPluginDirectory`
  (slot 59, `0x449EA0`, writes with `FromChar`).

## Song order

- Station lists (STLport `std::list<cRZString>`, sentinel pointer at): music `+0x98` (cursor `+0x9C`), DJ `+0xB4`,
  jingles `+0xD0`, commercials `+0xEC`. Node: `+0` next, `+4` prev, `+8` cRZString (char range `+0x0C`/`+0x10`).
- Refresh (slot 16, `0x8D3960`) clears the lists and scans Music, DJ, Jingle and Commercials with the pattern
  `[0xB16064]`; slot 25 (`0x8D5827`) adds the files of each folder.
- Reorder (slot 17, `0x8D4317`, `(int mode)`) calls SortList (slot 18, `0x8D5EC3`, `(cRZString const* dir,
  list*, int mode)`) on each non-empty list, then sets each cursor to the first node.
  - mode 1: `std::sort` (`0x8D5E50`) with a comparator (`0x8D3C67`) that compares `_stat` (`0xA6E307`) modification
    times of dir + file (`0x918CB1`, type 2), newest first;
  - other: `random_shuffle` (`0x8D546F`, CRT `rand` `0x9EFB9F`, elements of 0x14 bytes).
- The mode is `station+0xFC`, set by SetOrderMode (slot 13, `0x8D29FC`); the loader sets it to bit 0 of the radio
  options (`iface+0x10`, from ReadSettings slot 35), 0 by default → shuffle. Activate (slot 7, `0x8D29D0`) runs
  Refresh + Reorder(`+0xFC`); the playlist path (slot 26, `0x8D3F3D`) reorders again when it wraps.
- PlayNext (slot 23, `0x8D4127`, `(int type)`, type 0 = music) moves the cursor to the next node (back to the first
  after the sentinel) before playing, so after Reorder the second node plays first.
- The station "format" (`+0x10` vector of segment types: 0 music, 1 DJ, 2 jingle, 3 commercial) is shuffled by
  slot 19 (`0x8D3485` → `0x8D3442`) and stepped by the tick (slot 5, `0x8D2CFD`) with `rand() % 100` thresholds
  (75 / 50 / 10 / 10).
- Reorder passes `station+0x84` (the station folder, a cRZString: `+4` begin, `+8` end) as `dir` for the music list;
  the comparator concatenates dir + file name (`0x408AE0`), so the nodes hold names relative to it.
- The plugin (`SongOrder=track` or `alphabetical`) replaces slot 18 of the station vtable `0xACC290`: in mode 1 it
  relinks the nodes sorted (track: by ID3 TRCK/TPOS or ID3v1.1 track of dir + file, else by the leading number of
  the file name, numbered songs first; ties and alphabetical mode by file name, case-insensitive, digits by value)
  with the last one moved to the front, so playback starts with the first; then it calls SetOrderMode(1) and
  Reorder(1) on every station.

## Station packs: playing MP3 from a pack file

- Play path: station PlayNext `0x8D4127` copies the song name; if `0x919E96(name)` (file exists, via
  GetFileAttributes `[0xB628F4]`) is false it prepends the station folder. Radio slot 7 `0x8D3DC6` checks existence
  again, `0x8D3BF8` posts message `0xEAB186DF` with the path, handler `0x8D321C` → `0x8D3132` → sound stream object
  `radio+0x6C`, slot 36 (+0x90) play file (path, 1). `radio+0x6C` is created in radio Init (service slot 8,
  `0x8D4687`): sound service `GetSystemService(0x1AF85BFB, 0x3AF85BB7)` (interface at +0x1C, vtable `0xAD7300`),
  slot 9 returns the stream class ID, GZCOM CreateInstance with IID `0x206077D2`.
- Playlists: station slot 25 `0x8D5827(dir, list)` replaces each `*.m3u` / `*.pls` entry (pattern `0xACC1A0`) of
  the song list by the entries of the playlist (`0x8D6B22` reads it: `#EXTM3U`, `[playlist]` or plain lines) and
  inserts them as they are (`0x4580E0`). Existence is checked only for the playlist file itself (`0x8D58EF`).
- Calls to `0x919E96` in the radio code: `0x8D3DD0`, `0x8D3EA9`, `0x8D3F04`, `0x8D3F68`, `0x8D409A`, `0x8D41B2`,
  `0x8D58EF` (all `push path; call; pop`). The plugin redirects these seven calls only.
- MPEG decoder (`CMpegBase`, Open `0xA66BEF`, feed `0x94A079`, decode `0x94A0E4`) works on memory buffers. The MP3
  reader (vtable `0xAD4ED8`, size 0x1104, constructor `0x94A4D8`) has the path in a cRZString at +0x10D4 and an
  embedded cRZFile at +0x20 (vtable `0xABFED0`, 33 slots with the scalar deleting destructor `0x81D150`). Slot 3
  `0x94AEAE` sets the path and calls slot 7 `0x94AC88` (Open: checks the `.mp3` extension, then `SetPath` slot 28
  and `Open(1, 2, 1)` slot 3 on the cRZFile; reads with slot 14 and `Length` slot 7). Slot 2 `0x94A5C0` is Release
  (count at +4, deletes through slot 21). Slot 5 `0x94A977` opens from a resource key but only reads a path from it:
  the game cannot stream MP3 bytes from a DBPF record by itself.
- Plugin: in reader slot 7, for a virtual path, the embedded cRZFile gets a copy of `0xABFED0` whose Open, IsOpen,
  Close, Position, Length, Seek*, Read, ReadWithCount and Exists serve the song from memory (state per object,
  under a lock); slot 2 restores the original vtable before the reader is deleted.
- Station Refresh (slot 16, `0x8D3960`) scans the music folder (+0x84), `DJ\` (+0xA0), `Commercials\` (+0xBC)
  and `Jingle\` (+0xD8) into the lists +0x98 / +0xB4 / +0xD0 / +0xEC, then calls slot 25 (`0x8D5827`) on each
  (folder, list) pair, so a playlist works in every one of them. The station tick (`0x8D2CFD`) picks the next
  segment from its format: music, DJ (type 1, 50 % at its turn), commercials (type 2, 10 %), jingles (type 3, 10 %). The
  plugin writes the DJ, jingle and commercial playlists of a pack in hidden `DJ\`, `Jingle\` and `Commercials\`
  subfolders.
- The chances are `cmp edx, imm8` after `rand() % 100` in the tick: music again `0x8D2D74` (75), DJ `0x8D2DCB`
  (50), commercial `0x8D2DF2` (10), jingle `0x8D2E15` (10). Segment types in PlayNext `0x8D4127`: 1 = DJ (list
  +0xB4, folder +0xA0), 2 = commercials (+0xD0, folder +0xBC `[0xB16044]`), 3 = jingles (+0xEC, folder +0xD8
  `[0xB16054]`). The plugin writes `DJChance`, `JingleChance` and
  `CommercialChance` into the last three immediates.
- Pause between songs: when the stream stops, the tick sets +0x24 and starts a stopwatch (+0x28, `0x88FF0A` /
  `0x8905C4`); the next segment is chosen only when the elapsed time (`0x890198`) reaches 4000 ms
  (`cmp eax, 0FA0h; jb` at `0x8D2D45`). The plugin writes `SongGap` into that immediate.
- Reorder (`0x8D4317`) sorts only the music list (+0x98 with folder +0x84); the DJ, jingle and commercial lists
  keep the folder order. The plugin logs the size of the four lists when the music list is sorted
  (`Station '<id>' lists: …`) and writes `MusicChance` into the 75 at `0x8D2D74`.
- Clip folders: the loader (`0x8D49F8`) builds the DJ folder (+0xA0) as `<station>\` + `[0xB16050]` ("DJ\") and
  then appends a language folder: service slot 18 (`0x8D3D33`, language name from `radio+0x64` slot 15, plus "\")
  for index 0 is used when there is only one language or when that folder has audio (service slot 17 `0x8D3D5D`,
  pattern `[0xB16064]`); otherwise index 1 if cIGZRadio option 3 allows it, else nothing. Commercials (+0xBC) and
  jingles (+0xD8) are built the same way. The plugin therefore reads the three folders from the loaded station
  (`RadioHook::GetClipFolders`) and writes the pack's clip playlists there; a playlist in the plain `DJ\` folder is
  not read (first test: 0 DJ, 0 commercials).
- Commercials are shared: their folder (+0xBC) is built from the loader's base folder (`[ebp+0x14]`, the radio
  folder, here `085-radio-stations\`) and not from the station folder, so all the custom stations read
  `085-radio-stations\Commercials\<language>\`. Since 1.3.0 the plugin gives every custom station its own folder:
  it writes `<station>\Commercials\` + the DJ folder's language part into +0xBC with the game cRZString's
  `cIGZString::FromChar` (same vtable as +0xA0); Activate (slot 7) runs Refresh, which re-reads the folder.
- The loader can run several times (one base folder each: since 1.3.0, the parent of every folder below Plugins
  that holds a `.sc4radio` pack, e.g. `075-my-plugins\` and `150-mods\`): each run starts with `RemoveAllStations(true)`, so the plugin keeps a reference to the stations of
  the previous runs and adds them all back after the game's own stations.
- A station plays a kind of clip only if station slot 20 (`0x8D2EB0`) is true: the list is not empty and cIGZRadio
  slot 26 GetOption (`0x8D2BA3`) is true for 0 (DJ, byte +0x30), 1 (commercials, +0x31) or 2 (jingles). GetOption
  knows only 0, 1 and 3 (+0x32, language fallback), so jingles never play in the game; the options come from the
  game's settings (ReadSettings, slot 35) and are normally off. The plugin replaces slot 26: indexes 0-2 are true
  unless the matching chance is 0, index 3 keeps the game's value.
- PlayNext (`0x8D4127`) checks existence only for music (type 0: the entry is used as it is if it exists, else the
  folder is put in front). For DJ, commercials and jingles it always builds `<clip folder> + <entry>`, so an
  absolute playlist entry becomes `...\DJ\English\C:\...\x.sc4radio\<instance>\<name>`. The plugin resolves a pack
  path wherever it starts after a folder separator.
- The radio's OnTick (service slot 10 `0x8D365B` → cIGZRadio slot 5 `0x8D30D1`) calls the current station's slot 5
  (`0x8D2CFD`) on every tick while the radio is on.
