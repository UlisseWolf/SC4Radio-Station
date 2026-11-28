# SC4Radio-Station

DLL mod per **SimCity 4** (1.1.641, Steam/Deluxe) che permette di scegliere una
stazione radio e ascoltare solo le musiche di quella stazione, invece del cambio
automatico del gioco (musica *Region* nella vista regione, *Mayor* in città).

Ispirata a [ExtendedRadio](https://github.com/AlphaGaming7780/ExtendedRadio) per
Cities: Skylines II: stazioni personalizzate create da semplici cartelle, cambio
rapido di stazione, salto del brano e ricordo dell'ultima stazione scelta.
Scritta con [gzcom-dll](https://github.com/SC4SDK/gzcom-dll).

## Installazione

1. Copia `SC4RadioStation.dll` e `SC4RadioStation.ini` nella cartella `Plugins`
   (`Documenti\SimCity 4\Plugins` oppure `<installazione SC4>\Plugins`).
2. Avvia il gioco. Il log `SC4RadioStation.log` accanto alla DLL elenca le
   stazioni trovate.

## Comandi in gioco

Apri la finestra dei trucchi con **Ctrl+X** e scrivi:

| Comando | Effetto |
|---|---|
| `Radio` | mostra l'elenco delle stazioni (quella attiva è marcata con `>`) |
| `Radio <stazione>` | blocca una stazione: numero dell'elenco, nome cartella o id di 4 lettere |
| `Radio auto` | torna al comportamento del gioco (Region/Mayor) |
| `RadioNext` / `RadioPrev` | stazione successiva / precedente |
| `RadioSkip` | brano successivo |

Con una stazione bloccata, i cambi chiesti dal gioco (ingresso in città,
ritorno alla regione) vengono ignorati e continua a suonare solo la stazione
scelta. La scelta viene salvata nel file `.ini` (`RememberStation=true`).

## Creare una stazione

Le stazioni sono le cartelle in `<installazione SC4>\Radio\Stations\`:

```
Radio\Stations\
├── Region\          (stazione del gioco, id "krgn")
├── Mayor\           (stazione del gioco, id "kmay")
└── Jazz\            (nuova stazione)
    ├── jazz.id      (file vuoto: il nome di 4 lettere è l'id della stazione)
    └── Music\
        ├── brano1.mp3
        └── brano2.mp3
```

- Formati supportati dal gioco: `.mp3`, `.wav`, `.xa` e playlist `.m3u`/`.pls`.
- Il file `.id` è necessario perché il gioco carichi la cartella. Se manca e la
  cartella contiene `Music\`, la mod lo crea all'avvio (`AutoCreateIdFiles=true`)
  con un id ricavato dal nome della cartella.
- Il gioco usa solo i **primi 4 caratteri** del nome del file `.id`: usa nomi
  di esattamente 4 caratteri e diversi tra loro.
- Facoltativo, come nelle stazioni originali: sottocartelle `DJ\`, `Jingle\` e
  `Commercials\`.

## Impostazioni (`SC4RadioStation.ini`)

| Chiave | Default | Descrizione |
|---|---|---|
| `Station` | `auto` | stazione bloccata all'avvio (nome cartella o id) |
| `RememberStation` | `true` | salva la stazione scelta con i comandi |
| `AutoCreateIdFiles` | `true` | crea i file `.id` mancanti |

## Compilazione

Serve **MSVC** (Visual Studio 2019/2022) a 32 bit: le interfacce del gioco
seguono l'ABI MSVC.

```
git clone --recursive https://github.com/UlisseWolf/SC4Radio-Station
cmake -S . -B build -A Win32
cmake --build build --config Release
```

La GitHub Action `Build` compila la DLL a ogni push e la pubblica come artifact.

## Come funziona

La radio del gioco è il servizio di sistema `cRZRadio` (`0x1D07B39F`). Ogni cambio
di stazione del gioco passa da `cIGZRadio::SetStation(index)`: la mod sostituisce
quella voce della vtable e, se c'è una stazione bloccata, cambia l'indice con
quello della stazione scelta. Indirizzi e analisi dell'eseguibile sono in
[`docs/exe-analysis.md`](docs/exe-analysis.md). La mod controlla la versione
dell'eseguibile all'avvio e si disattiva (scrivendolo nel log) se non è la 641.

## Licenza

gzcom-dll è distribuito con licenza LGPL 2.1 (sottomodulo in `vendor/gzcom-dll`).
