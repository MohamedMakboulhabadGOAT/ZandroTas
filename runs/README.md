# Runs

One input table per map, in the format described in [docs/INPUT_FORMAT.md](../docs/INPUT_FORMAT.md).
Use player slot 1 (connect first). DRAG and SPD31 also played from slot 2.

Times are in-game times from the unmodified movement code of Zandronum 3.3, replayed offline or
recorded on a local 3.3 server. They can move by a few hundredths with the connection. They are the
best runs found, not proven minimums, and most of them were not tried on a public server.

| Table | Map | Time | Notes |
|---|---|---|---|
| `adv01.csv` | ADV01 | 0:31.62 or 0:31.86 | depends on the random landing spot |
| `adv02.csv` | ADV02 | 0:31.89 to 0:33.2 | depends on the random room |
| `adv03.csv` | ADV03 | up to about 0:49.4 | depends on the random landing spots |
| `adv03_safe.csv` | ADV03 | 0:47.00 to 0:49.77 | safer routes over the lifts in stage 6 |
| `adv04.csv` | ADV04 | 0:30.80 to 0:31.48 | random landing spots, wind |
| `adv05.csv` | ADV05 | 0:42.89 | |
| `adv07.csv` | ADV07 | 0:36.57 | |
| `adv09.csv` | ADV09 | 0:58.77 | |
| `bass.csv` | BASS | 9.20 | |
| `drag.csv` | DRAG | 16.68 | |
| `hsm01.csv` | HSM01 | 13.43 | needs the high jump item from `jmce_assets` v1j |
| `hsm02.csv` | HSM02 | 14.09 | |
| `hsm03.csv` | HSM03 | 9.80 | |
| `hsm04.csv` | HSM04 | 12.06 | needs the high jump item from `jmce_assets` v1j |
| `hsm05.csv` | HSM05 | 4.60 | |
| `hsm06.csv` | HSM06 | 10.14 | |
| `hsm07.csv` | HSM07 | 5.86 | |
| `hsm08.csv` | HSM08 | 12.34 | |
| `hsm09.csv` | HSM09 | 6.97 | crouches, needs build 7 |
| `hsm10.csv` | HSM10 | 7.40 | |
| `hsm11.csv` | HSM11 | 7.51 | |
| `hsm12.csv` | HSM12 | 4.89 | |
| `hsm13.csv` | HSM13 | 4.40 | |
| `hsm14.csv` | HSM14 | 4.80 | |
| `hsm15.csv` | HSM15 | 6.37 | |
| `hsm16.csv` | HSM16 | 7.03 to 7.14 | depends on the ping; wind at the start, needs build 7 |
| `hsm17.csv` | HSM17 | 10.46 | |
| `hsm18.csv` | HSM18 | 4.26 | |
| `hsm19.csv` | HSM19 | 4.14 | crouches, needs build 7 |
| `hsm20.csv` | HSM20 | 10.91 | |
| `hsm21.csv` | HSM21 | 4.83 | crouches, needs build 7 |
| `hsm22.csv` | HSM22 | 5.69 | crouches, needs build 7 |
| `hsm23.csv` | HSM23 | 13.06 | |
| `hsm24.csv` | HSM24 | 14.57 | |
| `hyp01.csv` | HYP01 | 0:32.37 | |
| `hyp03.csv` | HYP03 | 28.37 | |
| `hyp04.csv` | HYP04 | 17.11 | smooth camera; the run-up happens before the timer starts |
| `jmx20.csv` | JMX20 | 1:44.71 to 1:44.80 | high jump route, about 15 to 60 ms ping only |
| `jmx20_safe.csv` | JMX20 | 1:52.86 | works up to about 160 ms ping |
| `jmx29.csv` | JMX29 | 3:19.25 to 3:19.45 | finished 3 of 8 server tests |
| `jmx29_safe.csv` | JMX29 | 3:21.17 to 3:21.37 | finished 5 of 6 server tests |
| `jparold1.csv` | JPAROLD1 | 1:36.98 | |
| `jpx01.csv` | JPX01 | 7.74 | |
| `jpxiisec.csv` | JPXIISEC | 12.89 | |
| `map00.csv` | MAP00 | 0:27.02 | no slack at the doors, so packet loss can break it |
| `map00_safe.csv` | MAP00 | 0:27.86 | tolerates each USE door a tic early or late |
| `map03.csv` | MAP03 | 0:22.02 | |
| `map04.csv` | MAP04 | 0:12.40 to 0:12.45 | shoots a window, needs build 5 or later |
| `map33.csv` | MAP33 | 0:34.77 | |
| `map43.csv` | MAP43 | 31.45 to 31.74 | random landing spots |
| `map63.csv` | MAP63 | 1:53.40 to 1:53.86 | random landing spots |
| `map63_safe.csv` | MAP63 | 1:53.51 to 1:53.98 | waits 2 tics more at the door and at the gate |
| `ncjsec.csv` | NCJSEC | 8.25 | |
| `rjm01.csv` | RJM01 | 4:02.91 | solo |
| `spd31.csv` | SPD31 | 1.02 | can show 1.00 or 1.05 with connection timing |

The HSM runs are for `hsm_mappack_v1.02.pk3`. Use client build 7 for them. Their times come from a local server with the
Linux client; they were not tried with the Windows client or on a public server.

The maps themselves are not included.
