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

The order matches the gzcom-dll header, apart from the overload names:

| Slot | Address | Method (verified) |
|---|---|---|
| 8 | `0x8D312A` → `0x8D2C39` | `PlayNextSong(bool)`: posts `0x6AB1A480` to the audio thread |
| 9 | `0x8D300B` | `GetCurrentStation(uint32_t& index)` (index at `+0x2C`) |
| 10 | `0x8D3025` | `GetCurrentStation(char* name4)` |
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
