# Changes from Zandronum 0bf8926534b3

This is build 7 of the TAS client.

## New in build 7
- The `use` column of a table accepts 4 for crouch. Tables without it play as before.
- The client waits up to 400 position updates instead of 70 for the player to reach the start position of a stage. Maps
  where wind moves the player during the freeze can need that.

## Playback
- `src/tas_playback.*` (new): loads a table (`tas_table`), plays it (`tas_run`, `tas_stop`), finds the offset to the
  server's clock, and picks the segment for the landing spot, map tic and freeze length.
- `src/g_game.cpp`, `src/cl_main.cpp`: call the playback when a command is built and when the server reports the position.
- `src/cl_commands.cpp`: commands that are sent again after a lost packet carry the view of their own tic, not the
  current one. While a table plays, movement is sent even if the client thinks the player is frozen.
- `src/cl_demo.cpp`: demos carry the version of the unmodified source, so that an unmodified build can play them.
  The TAS chat line stays in the demo.

## Sound
- `src/sound/oalsound.*` and related headers (new): ZDoom 2.8.1's OpenAL renderer, adapted. `src/sound/snd_decoder.cpp`
  (new) decodes FLAC, MP3, WAV and Ogg Vorbis.
- MIDI: `snd_mididevice -1` uses the Windows synth, or OPL emulation if there is no MIDI output.

## Fixes for MinGW and 64 bit
- `src/stats.h`: the `rdtsc` code was wrong on x64.
- `src/textures/multipatchtexture.cpp`: a replaced texture could be freed while another texture still used it (crash on SPD31).
- Small compile fixes in `game-music-emu`, `tools/lemon`, `upnpnat`, `src/network/srp.cpp`, `src/voicechat.*`, `src/win32` and `src/gl`.

## Build
- `tools/updaterevision`: reports the upstream revision when there is no Mercurial repository.
- `sqlite/`: SQLite 3.36.0 included.
