# Input table format

Plain CSV, one file per map. Load it with `tas_table <file>` and start it with `tas_run`.
A tic is 1/35 s.

## Input lines
    run_tic,time_s,map_tic,forward,side,yaw,jump,x,y,z,speed_xy,speed_z,on_ground,jump_cooldown,speed_factor,view_angle,use

`view_angle` and `use` may be missing. Without `view_angle`, the client looks at 45 degrees (the DRAG run).

- Read by the client: run_tic, forward, side (-50..50), jump (0/1), x, y (position BEFORE the line's inputs, 3 decimals),
  view_angle (absolute degrees, rounded to 1/65536 turn), use (bit mask: 1 USE, 2 fire, 4 crouch; add them to combine, 0 for none). The rest is information for people.
- USE fires on the press only (engine: usedown). Release it for a line before pressing again.
- Crouch (needs build 7) is held as long as the bit is set. Going down takes 6 tics and standing up 6 more, also in the air. If a line has both
  jump and crouch, the game jumps. Build 6 and older ignore the crouch bit, so a table that uses it goes off course there.
- |side| > 40 (SR50) locks the angle on client and server: keep view_angle constant over those lines. The line that sets a new angle
  must itself have |side| <= 40.

## Segments: one per landing spot
A segment line goes before its input lines. run_tic restarts at 1 in every segment.

    segment,<stage>,<map_tic>,<name>[,<freeze>[,<land_x>,<land_y>]]

- stage: 1 for the start, 2 after the first freezing teleport, and so on. A file without segment lines is one stage-1 segment.
- map_tic: server map tic on which the segment's first line is applied (107 for the start). Use -1 if nothing in the stage depends on time.
  Only maps with moving floors need it: give several segments with the same start and different map_tic, and the nearest is played.
- name: shown in the console, no commas.
- freeze (optional): number of commands the server ignored after the teleport in the search (18 at zero ping, up to about 24). Give it if the state
  at line 1 depends on it (air landings, wind), with one segment per value. The client picks the closest freeze, then the closest map_tic.
- land_x,land_y (optional): only if wind moves the frozen player. Then line 1's x,y is the position after the freeze, and this is the teleport's spot.
- `segment,<stage>,<phase>/<period>,<name>` (after a teleport only): the client doesn't start at once but waits, standing still, for the next map tic
  that equals phase modulo period, at least 2 tics after the freeze must be over (measured at the last teleport). Meant for lifts with a fixed cycle:
  one segment per spot is enough, and no opening is needed because the start tic is known. The spot must be on the ground without wind.
- x,y of a segment's line 1 is the landing spot. The client compares it with the position the server reports.

## Teleports that freeze (Teleport, Teleport_NoFog with useang)
- The last line of a segment is the one whose move crosses the teleporter.
- Line 1 of the next segment is the first line the server doesn't ignore, 19 commands after the teleport at zero ping. The server freezes for
  18 + ping*35/1000 commands (SERVER_AdjustPlayersReactiontime). The client handles the offset, so don't put frozen tics in the table.
- The teleport tic itself already sets vz = -1 without moving, so after a freeze of f commands a falling player has dropped f(f+1)/2 and vz = -(f+1).
- If you land in the air, the height at the end of the freeze depends on the ping. Make sure the segment works for freezes of 18 to 24 tics.
- Teleports that don't freeze stay inside a segment.

## Opening of every segment
The client sends line 1's view_angle with zero movement for 3 commands first, so an SR50 opening at any angle works.
The client doesn't know in advance which command is the first unfrozen one. It holds line 1's inputs until the server reports movement.
So the first lines of each segment must have identical forward, side, jump, use and view_angle: at least RTT/28.6 ms + 2 lines.
8 lines cover about 170 ms, 12 lines about 285 ms. All segments with the same start position must share the same opening inputs.

yaw must be an integer (1/65536 turn), or the line is skipped.

## Packet loss (measured on a local 3.3 server)
After a lost packet the server runs your commands one tic late, for up to about 35 tics or until the next loss, then plays two in one tic.
Two losses in a row make it two tics. Everything that moves by itself (lifts, waggles, doors, torches on a script) is then ahead of the table.
So leave 2 or 3 tics of slack at doors, and check the route with the moving parts both early and late.
A route must not lean on a moving object: it can pass the late check and still fail when the object is early. Best is no contact at all.
