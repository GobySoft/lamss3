# ICEX 2020, Beaufort Sea ice camp, 10–12 March 2020

*This section written by Claude*

Logs from the ICEX 2020 ice camp north of Prudhoe Bay (about 71.18 N, 142.41 W). The topside in the hydrohole hut (`sea_dragon`) tracked the Bluefin-21 AUV `macrura` acoustically from four buoys around the camp, predicted acoustic performance from an ocean model, and sent position corrections to the vehicle over the acoustic link. These are the six sessions that a 2020 IEEE/OES UComms paper on that system analysed (times UTC):

| Topside session | Other side | What it was |
|---|---|---|
| `20200310T173011`, `20200310T183215`, `20200310T204450`, `20200310T232646` | `macrura-emulator` `20200310T173014`, `20200310T183215`, `20200310T204506`, `20200310T232812` | A tracking buoy stood in for the vehicle: a second MOOS community named `macrura`, on a laptop at camp, drove that buoy's modem. Its position is the buoy's GPS. There is no vehicle navigation in these sessions |
| `20200311T184943` | `macrura` `20200311T183227` | The real vehicle under the ice, 3 h 53 min |
| `20200311T230306` | `macrura` `20200311T233013` | The real vehicle under the ice, 11 h, including untethered tracking |

The topside ran MOOS beside Goby 3. Each topside session in `raw/sea_dragon/` has:

- the MOOS log: `.alog`, plus `._moos` with the configuration
- the `.goby` log (Goby log version 2, with its protobuf descriptors embedded)
- `goby_logger_*.txt`, which gives the time each `.goby` entry was logged, since version 2 stores none
- the tracker's, optimizer's and buoy multiplexer's own logs, which also print their configuration

The vehicle ran MOOS only (`raw/macrura/`: `.alog`, `._moos`, `._bhv`). Its logs were sanitized before they left the camp: the raw array recordings were removed, but no MOOS variables.

`reference/` holds results to compare a replay against, not inputs:

- **`sea_dragon/<session>/`:** the HDF5 export of each `.goby` log (made after the cruise; its time fields are zero) and the paper's figures, as PDFs.
- **`macrura/20200311T183227/` and `macrura/20200311T233013/`:** the HydroMAN navigation filter's own text logs. `20200311T183227` also has the Bluefin frontseat's record of the 19:03 dive: a CSV export of the mission log, the frontseat's transcript of the backseat link (`Payload-*.txt`) and the tracking message definition the frontseat used.
- **`environment/ctd/`:** CTD casts (RBR `.rsk`), XCTD profiles and the script that built the ocean model's EOF coefficients.

The datum moved with the ice: use each session's own `._moos` (`LatOrigin`, `LongOrigin`) or `manifest.yml`.

## What was changed

`lamss data scrub` copied the text files line by line and changed only:

- database user, host and password values and a commented-out passphrase, now `REDACTED`
- network addresses, now `192.0.2.1`
- host names in configuration, now `REDACTED`
- user names in home-directory paths, now `user`

The `.goby`, `.h5`, PDF and `.rsk` files are copied unchanged (editing them would break them) and were scanned for the same things. Left out entirely:

- the cruise report, operator notes, screenshots and the handwritten environment log, which name people
- the GEOV database dump
- the Bluefin frontseat's binary logs and system files
- desktop screenshots

`manifest.yml` lists every file with its size and SHA-256, both compressed and uncompressed, and counts the changes made by each rule. Files are compressed with `zstd --long=27`; decompress them with `zstd -d --long=27`.
