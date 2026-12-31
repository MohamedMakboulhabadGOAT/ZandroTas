# Licences

This lists the main parts. The notices inside the source files are unchanged from upstream and take precedence.
Some parts (Build engine code, the MAME OPL emulator, the Doom source licence) don't allow commercial use.

| Part | Licence | Text |
|---|---|---|
| Zandronum | Zandronum licence (BSD style, source must be available) | `zandronum/LICENSE.txt` |
| Skulltag | Skulltag licence | `zandronum/docs/Skulltag-license.txt` |
| Doom source | Doom source licence | `zandronum/docs/doomlic.txt` |
| Build engine code | Build licence, non-commercial | `zandronum/docs/BUILDLIC.TXT` |
| ZDoom, GZDoom | BSD style | notices in the source files |
| MAME OPL emulator | MAME licence, non-commercial | `zandronum/src/oplsynth/fmopl.cpp` |
| Other OPL emulators | LGPL 2.1 or later, see the files | `zandronum/src/oplsynth/` |
| Game Music Emu | LGPL 2.1 | `zandronum/game-music-emu/license.txt` |
| hqnx | LGPL 2.1 | `zandronum/src/gl/hqnx/license.txt` |
| GeoIP | LGPL, see the file | `zandronum/GeoIP/COPYING` |
| TiMidity | see the file | `zandronum/src/timidity/COPYING` |
| DUMB | DUMB licence | `zandronum/dumb/licence.txt` |
| RNNoise | BSD | `zandronum/rnnoise/COPYING` |
| SFMT | BSD | `zandronum/src/sfmt/LICENSE.txt` |
| bzip2 | BSD style | `zandronum/bzip2/LICENSE` |
| zlib, libjpeg 6b | zlib, IJG | `zandronum/zlib/README`, `zandronum/jpeg-6b/README` |
| LZMA SDK | public domain | `zandronum/lzma/lzma.txt` |

"Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman
Ken Silverman's official web site: "http://www.advsys.net/ken"
See the included license file "BUILDLIC.TXT" for license info.

## Added in this repository

| Part | Licence |
|---|---|
| `src/sound/oalsound.*`, `oaldef.h`, `oalload.h` (from ZDoom 2.8.1) | BSD, Chris Robinson, notice in `oalsound.cpp` |
| `src/sound/al.h`, `alc.h`, `efx.h` | headers of [OpenAL Soft](https://github.com/kcat/openal-soft) (LGPL 2 or later) |
| `src/sound/dr_wav.h`, `dr_flac.h`, `dr_mp3.h` ([dr_libs](https://github.com/mackron/dr_libs)) | public domain or MIT-0 |
| `src/sound/stb_vorbis.c` ([stb](https://github.com/nothings/stb)) | public domain or MIT |
| `sqlite/sqlite3*` (SQLite 3.36.0) | public domain |

## Linked into the Windows build, not in this repository

OpenSSL 3.0.15 (Apache 2.0), zstd 1.5.6 (BSD) and, as a separate DLL, OpenAL Soft 1.24.3 (LGPL 2 or later, unmodified).
