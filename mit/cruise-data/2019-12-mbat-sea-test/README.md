# ICEX20 rehearsal, Massachusetts Bay, December 2019

*This section written by Claude*

Logs from a sea test of the LAMSS backseat on the Bluefin-21 AUV `macrura` in Massachusetts Bay, run as a rehearsal for ICEX 2020: the missions were generated from the ICEX 2020 configuration, and the topside on the support ship (`resolution`, modem 1) ran the ICEX acoustic tracker. Every session on the original drive is here:

- 6 December: bench sessions, frontseat in the loop
- 9 December: bench sessions
- 11 December: the first two dives, near 42.35 N, 70.83 W
- 12 December: dockside sessions, some with the vehicle clock wrongly set to 2029, then four dives near 42.43 N, 70.86 W in about 30 m of water

Topside logs exist for 11 and 12 December only. The four dives of 12 December, and the topside sessions that cover them (times UTC):

| Vehicle session | Dive | Topside session |
|---|---|---|
| `20191212T164755` | 93 min, 72 submerged, to 11 m: loiter, six lawnmower legs, return | `20191212T154150`, `20191212T180510` |
| `20191212T183234` | 23 min, to 16 m: loiter, return | `20191212T180510`, `20191212T184059` |
| `20191212T192959` | 73 min, to 16 m, towed array and beamformer running: loiter, an abort, return, loiter, zig-zag; bearing tracks and contact reports | `20191212T193328` |
| `20191212T204553` | 29 min, to 16 m, array running: six zig-zags | `20191212T193328` |

The vehicle ran MOOS only: its `.alog` has every published variable, and `._moos` and `._bhv` are the mission files as launched. The topside was MOOS beside Goby 3: each session has a MOOS log and a `.goby` log (Goby log version 2, with its protobuf descriptors embedded). Version 2 has no per-entry time, so `goby_logger_*.txt` is included: it has one line per `.goby` entry with the time it was logged. `lamss_icex_tracker_*.txt` is the tracker's own log, which holds the acoustic travel times. The datum changed during the test, so use each session's own `._moos` or `manifest.yml`. `reference/macrura/<session>/` holds HydroMAN's filter logs (JSON) for the sessions that ran it.

## What was changed

`lamss data scrub` copied the text files line by line and changed only:

- database user, host and password values and a commented-out passphrase, now `REDACTED`
- network addresses, now `192.0.2.1`
- host names in configuration, now `REDACTED`

The `.goby` files are copied unchanged (editing them would break them) and were scanned for the same things. `manifest.yml` lists every file with its size and SHA-256, both compressed and uncompressed, and counts the changes made by each rule. Files are compressed with `zstd --long=27`; decompress them with `zstd -d --long=27`.
