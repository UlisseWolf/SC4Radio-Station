# Analisi di SimCity 4.exe (1.1.641) – sistema radio

Analisi statica dell'eseguibile Steam/Deluxe 1.1.641 (image base `0x400000`).
Gli indirizzi sono VA. Nulla di questo è stato ancora provato in gioco.

## cRZRadio (servizio di sistema)

- Service ID `0x1D07B39F` (`kRZRadioDefaultServiceId`), priorità `0x7A116`.
  Costruttore `0x8D35AB` (chiama il costruttore di cRZBaseSystemService `0x91DE0F`).
- QueryInterface `0x8D2A6E`: `0x287FB697` → oggetto, `0xE0510260` (**cIGZRadio**) → oggetto+`0x1C`.
- Vtable: `+0x00` system service `0xACC3C0`, `+0x04` `0xACC3A4`, `+0x1C` **cIGZRadio `0xACC310`**.
- Il gioco ottiene la radio con `GetSystemService(0x1D07B39F, 0xE0510260)` (`0x4EF73E`, `0x4F415D`).

## Vtable cIGZRadio (`0xACC310`)

L'ordine coincide con l'header di gzcom-dll, salvo i nomi degli overload:

| Slot | Indirizzo | Metodo (verificato) |
|---|---|---|
| 8 | `0x8D312A` → `0x8D2C39` | `PlayNextSong(bool)`: invia `0x6AB1A480` al thread audio |
| 9 | `0x8D300B` | `GetCurrentStation(uint32_t& index)` (indice a `+0x2C`) |
| 10 | `0x8D3025` | `GetCurrentStation(char* name4)` |
| 11 | `0x8D484A` | `GetStation(const char* name4)` |
| 12 | `0x8D3048` | `GetStation(uint32_t index)` – vettore stazioni a `+0x14..+0x18` |
| 13 | `0x8D490B` | `SetStation(const char* name4, intptr_t* fade)` → trova l'indice e chiama lo **slot 14** via vtable (`0x8D49D1`) |
| 14 | `0x8D3066` | `SetStation(uint32_t index)` – esce se è già la corrente |
| 15/16 | `0x9D8564` / `0x8D2FDC` | Get/SetVolume (max `0x400`) |
| 17 | `0x8D30C7` | `GetStationCount()` |
| 19 | `0x8D38E5` | `AddStation` |
| 22 | `0x8D3733` | `RemoveAllStations(bool)` |
| 28 | `0x8D36D3` | `GetRadioDirectory(cIGZString&)` – stringa `[begin,end)` a `+0x38/+0x3C` |
| 29 | `0x8D3673` | `SetRadioDirectory` |

Gli id delle stazioni sono **indici** nel vettore; i nomi sono di **4 byte**
(`GetStation(name)` confronta esattamente 4 caratteri).

## Caricamento delle stazioni

- Slot 16 della vtable system service: `0x8D49F8`. Chiama `RemoveAllStations(true)`,
  poi per ogni cartella di `<radio dir>\Stations\` che contiene un `*.id` crea una
  stazione (`new 0x100`, costruttore `0x8D376E`, vtable `0xACC290`) e la aggiunge.
  Sottocartelle lette: `Music\`, `DJ\`, `Jingle\`, `Commercials\` (stringhe in `0xB16044..0xB16054`).
- Init della stazione `0x8D4579`: il **nome** è il nome del primo file `*.id`
  (`_splitpath`, salvato a `+0x48`), la descrizione il primo `*.txt` (`+0x5C`).
- Slot 9 della stazione (`0x8D2E5F`) copia i primi 4 byte del nome.
- Estensioni audio: `*.mp3,*.wav,*.xa,*.m3u,*.pls` (`0xB16064`).

## Chi cambia stazione

- Handler `kMessageSetRadioStation` `0x4EF010` (oggetto audio di SC4, vtable `0xA94164`):
  `data1 == 1` → `"krgn"` (`0xA9411C`, regione), `data1 == 0` → `"kmay"` (`0xA94114`, città);
  fade di default 4000 ms (`0xB0988C`).
- `0x4EE270(name, fade, flag)`: `SetOnDemandState(false)` (slot 30), confronta con la
  corrente e chiama `SetStation(name, fade)` (slot 13).
- Le playlist con le caselle nelle opzioni audio (`0x4F2B70..`) gestiscono solo
  `Radio\Stations\Region\Music\` e `Radio\Stations\Mayor\Music\`.

## Hook della mod

Sostituzione dello slot 14 (`0xACC348`) con `VirtualProtect`: con una stazione
bloccata l'indice viene sostituito. Le chiamate della mod usano il puntatore
originale (`0x8D3066`). All'avvio la mod verifica le vtable e gli indirizzi
degli slot usati; se non coincidono non installa nulla.
