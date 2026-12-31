# Build the Windows client

The Windows x64 client is cross-compiled on Linux with MinGW-w64. The script was tested on Ubuntu 24.04.

    sudo apt install build-essential cmake ninja-build mingw-w64 nasm python3 git curl \
                     libsdl1.2-dev libssl-dev libzstd-dev libopus-dev
    scripts/build-windows.sh

The result is `build/out/zandronum_tas.exe` and `build/out/OpenAL32.dll`. The script downloads zstd 1.5.6,
OpenSSL 3.0.15 and OpenAL Soft 1.24.3 from GitHub. `JOBS=4` limits the number of parallel jobs.

## Notes

- **Revision.** Zandronum takes its version from Mercurial, and a server refuses a client of another revision.
  This is a Git repository, so `tools/updaterevision` falls back to the upstream revision the source is based on
  (0bf8926534b3, shown as `3.3-alpha-r260925-2352M`). If you move the source to a newer Zandronum, change it there.
- **Sound.** FMOD isn't used. `-DNO_FMOD=1` in the compiler flags selects the OpenAL code. The CMake option
  `NO_SOUND=ON` only skips the search for FMOD, Opus and RNNoise.
- **objcopy.** The step after linking can fail in a cross build. The script accepts that if the exe exists.
- **SQLite.** `zandronum/sqlite` holds the SQLite 3.36.0 files that the build would otherwise download.
