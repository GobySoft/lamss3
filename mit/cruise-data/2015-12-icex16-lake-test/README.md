# ICEX16 lake test and simulations, December 2015

*This section written by Claude*

MOOS logs from preparation for ICEX 2016 (times UTC):

- **`macrura`:** 54 sessions from 13–17 December 2015 of a *simulated* Bluefin-21 `macrura` (vehicle, frontseat, GPS, bathymetry and CTD simulators in the launch list), used to rehearse missions against the topside.
- **`sikuliak`:** the topside community. The sessions of 6 and 14–16 December ran against the simulated vehicle. Those of 16–17 December (datum 47.65 N, 122.32 W) are the lake test: the ICEX tracking range of four hydrophones was set up on a lake and pinged from boats.
- **`reference/survey/20151217/`:** the 17 December lake test's tracking-system output: `T*.asc` travel times, `X*.TXY` fixes, the hydrophone survey (`.xyz`) and a summary of which transmitter was where in each run.

The `.alog` holds every published variable with its time since `LOGSTART`; `._moos` and `._bhv` are the mission files as launched.

## What was changed

`lamss data scrub` copied the files line by line and changed only:

- database user, host and password values and a commented-out passphrase, now `REDACTED`
- network addresses, now `192.0.2.1`
- host names in configuration, now `REDACTED`

`manifest.yml` lists every file with its size and SHA-256, both compressed and uncompressed, and counts the changes made by each rule. Files are compressed with `zstd --long=27`; decompress them with `zstd -d --long=27`.
