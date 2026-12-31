# ZandroTas

A Zandronum 3.3 client that plays tool-assisted speedruns (TAS) of Jumpmaze maps on a server, plus
the input tables of the runs.

A run is a CSV table with one line per tic. The client sends those inputs as normal player commands
and lines them up with the server's clock, whatever the ping. Every run announces itself in chat with
`[TAS] This is a tool-assisted run.` Only use it on servers whose owners allow tool-assisted runs.

## Play a run (Windows)

You need Zandronum 3.3 of the same revision as the server (`3.3-alpha-r260925-2352`), an IWAD and the
server's Jumpmaze files. None of these are included.

1. Download the Windows zip from this repository's Releases page.
2. Put `zandronum_tas.exe` and `OpenAL32.dll` in your Zandronum folder, next to `zandronum.pk3`.
3. Copy a table from [`runs/`](runs) to a folder without spaces, for example `C:\Users\Public`.
4. Start `zandronum_tas.exe`, connect, and join the game. Most tables need player slot 1, so connect first.
5. In the console:

       tas_table "C:/Users/Public/map03.csv"
       tas_run

`tas_run` asks for a map reset and plays the table once. `tas_stop` stops it. Lines that start with
`TAS:` in the console say what the client is doing. If a run leaves its table, type `tas_run` again.

Not supported: WMA music and voice chat. Without `OpenAL32.dll` the client runs without sound.

## What is here

| Path | Content |
|---|---|
| [`runs/`](runs) | input tables, with times |
| [`docs/INPUT_FORMAT.md`](docs/INPUT_FORMAT.md) | the table format, for writing your own |
| [`docs/BUILD.md`](docs/BUILD.md) | how to build the Windows client |
| [`docs/CHANGES.md`](docs/CHANGES.md) | what differs from Zandronum |
| `zandronum/` | Zandronum source with the changes |

The commit "Import Zandronum source at 0bf8926534b3" is the unmodified source, so
`git diff <that commit> HEAD -- zandronum` shows every change.

## Licence

This is a modified version of [Zandronum](https://zandronum.com/) and isn't made or endorsed by the
Zandronum team. Zandronum's own code is under [`zandronum/LICENSE.txt`](zandronum/LICENSE.txt), and other
parts have their own licences. [`docs/THIRD_PARTY.md`](docs/THIRD_PARTY.md) lists them.
