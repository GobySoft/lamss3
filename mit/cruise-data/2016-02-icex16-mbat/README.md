# ICEX16 shakedown, Massachusetts Bay, 15 February 2016

*This section written by Claude*

MOOS logs from an in-water test of the LAMSS backseat on the Bluefin-21 AUV `macrura` before ICEX 2016, near 42.42 N, 70.87 W. The vehicle (`macrura`) and the topside community on the support boat (`sikuliak`, modem 1) logged one session each that overlap:

- `macrura` 18:44:19 UTC, 128 minutes: 21 deploys (loiter at one depth, loiter yo-yo 8–15 m, return, zig-zag) to 15.5 m, about 400 acoustic receptions, towed array attached. It ends in an abort.
- `sikuliak` 17:49:09 UTC, 232 minutes: status reports and deploy commands over the acoustic link, and the boat's GPS.

These sessions predate Goby 3. Every process was a MOOS app, so the record is the MOOS log alone: the `.alog` holds every published variable with its time since `LOGSTART`; `._moos` and `._bhv` are the mission files as launched. There is no beamformer output in this session.

## What was changed

`lamss data scrub` copied the files line by line and changed only:

- database user, host and password values and a commented-out passphrase, now `REDACTED`
- network addresses, now `192.0.2.1`
- host names in configuration, now `REDACTED`

`manifest.yml` lists every file with its size and SHA-256, both compressed and uncompressed, and counts the changes made by each rule. Files are compressed with `zstd --long=27`; decompress them with `zstd -d --long=27`.
