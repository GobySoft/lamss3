# lamss data

*This page written by Claude*

`lamss data` puts recorded cruise logs in the public [`lamss-cruise-data`](https://lamss-cruise-data.s3.us-east-1.amazonaws.com/2016-02-icex16-mbat/README.md) bucket, so they can be replayed, and downloads them again.

## Downloading

*This section written by Claude*

```sh
lamss data list                                   # the cruises
lamss data list 2016-02-icex16-mbat               # its sessions: node, tier, start, length, size
lamss data fetch 2016-02-icex16-mbat 20160215T184419 20160215T174909 --decompress
```

- **list** reads each cruise's `manifest.yml`. The bucket refuses listing, so the cruises are those with rules in the source tree (`$LAMSS_ROOT`).
- **fetch** downloads the files of the sessions named (default: all), narrowed by `--node` and `--tier` (`raw` or `reference`), and prints their local paths. Each download must match its manifest entry's size and SHA-256, or it is discarded. `--decompress` also writes each file beside it without `.zst`, checked against the uncompressed SHA-256.
- **Cache:** files are downloaded once into `~/.cache/lamss/cruise-data` (or `$XDG_CACHE_HOME`), laid out as in the bucket. `$LAMSS_CRUISE_DATA_CACHE` moves it, and `$LAMSS_CRUISE_DATA_URL` replaces the bucket's address, for a mirror or a local copy (`file:///...`). The manifest is downloaded every time, since publishing can add to it; offline, the cached copy is used.

## Converting for replay

*This section written by Claude*

```sh
lamss data convert 2020-03-icex20 20200310T232646 20200310T232812
lamss data convert 2020-03-icex20 20200310T232646 --node sea_dragon --force
```

- **convert** turns each node's raw logs of the sessions named into one current-format `.goby` log (log version 3, every entry timed, today's types and groups), which `goby_playback` plays: `~/.cache/lamss/cruise-data/<cruise>/converted/<session>/<node>.goby`, with `<node>.json` beside it counting what went in, came out, was dropped or converted, and what failed. It fetches the raw files it needs like `fetch`, decompresses them into a temporary directory, and runs `lamss_log_convert` once per node with the session's datum and start from `manifest.yml`. A node that is already converted is left alone unless `--force`; `--node` narrows to some nodes. It prints each output's path.
- **Era:** the `convert: {era: ...}` line of the cruise's `scrub.yml` names the rules that read its logs: `2019-2020-hybrid` (MOOS beside Goby 3: ICEX 2020, MBAT 2019) or `2016-moos` (all MOOS: 2016 and older).
- **Inputs:** `.goby` logs of version 2 (2019, 2020) store no entry times, so each is read with its `goby_logger_<start>.txt`, which has one line per entry, in order, with the time it was logged; conversion stops if the two do not pair up (count, type, group or size). Version 3 logs carry their times. Files the installed `lamss_log_convert` cannot read yet (`lamss_log_convert --list-inputs`) are left out with a message.

### Rules

*This section written by Claude*

Each toolbox installs its rules for an era as `share/lamss/log_convert/<era>/<toolbox>.yml` (source: `<toolbox>/src/lib/log_convert/rules/<era>.yml`). `lamss_log_convert` reads every file of the era, `core.yml` first and then the others by name, and the first rule that matches an entry decides what happens to it:

```yaml
era: 2019-2020-hybrid
plugins: [liblamss_icex_log_convert.so]           # libraries whose converters these rules use
rules:
  - match: {group_regex: '^goby::health::.*'}     # scheme, type, type_regex, group, group_regex
    drop: true
  - match: {type_regex: '^lamss\.icex\.protobuf\.(.*)$'}
    type: 'lamss.icex.\1'                         # rename the type and/or the group; bytes unchanged
  - match: {scheme: MOOS, type: OLD_VIEW_POLYGON}
    convert: old_view_polygon_to_feature          # a converter a plugin registered
    args: {layer: Helm}
default: {goby: keep, moos: drop}                 # entries no rule matches
```

- A regular expression must match the whole type or group; `\1`.. in a rename take its groups. `scheme` is `PROTOBUF`, `DCCL`, `CSTR`, `MOOS` or `any`; `keep: true` stops later rules from matching.
- A type that is renamed, or kept while a loaded library defines it today, is checked once against the recording's own descriptor: when the recorded bytes would not parse the same (a field gone, or with another type or label), conversion stops and lists the differences. Goby's health messages are why `core.yml` drops them: their `thread_id` changed type after 2020.
- The output holds the descriptor of every protobuf type in it, today's where a loaded library defines the type and the recording's otherwise. Recorded descriptor files that clash with today's (the summary's `descriptor_conflicts` and `descriptors_left_out`) are left out, so every reader can load the rest.

Run `lamss_log_convert --help` for its own options (`--rules-dir` for rules outside the install, `--plugin` and `$LAMSS_LOG_CONVERT_PLUGINS` for more converter or type libraries).

### MOOS logs

*This section written by Claude*

- **`.alog` input:** each record is an entry of scheme `MOOS` whose type is the variable and whose group is the client that posted it, so `group_regex: '^goby::moos::Translator::.*$'` matches what a 2019–2020 gateway posted. Values keep their newlines and binary bytes; a value is a double when pLogger padded it as one. Records are put in time order (pLogger writes them as they arrive). The `._moos` beside the alog must have the session's `LatOrigin` and `LongOrigin`, or conversion stops.
- **Carried variables:** `convert: moos_variable` writes a MOOS variable as `lamss.core.MOOSVariable` on `lamss::replay::moos`, or on the group its `args: {group: ...}` names. In replay, `liblamss_replay_moos_gateway_plugin.so` in the gateway posts those on `lamss::replay::moos` and its subgroups to the MOOSDB, under their own key, with the recorded client as the source aux. The lamss gateway translators ignore its posts, so carry only what a replay's MOOS apps read, not what the gateway would publish to Goby a second time. A subgroup per app (`::hydroman`, `::sonar`) lets a replay that runs the app again withhold the recorded values.

## Publishing

Publishing is three steps, and the originals are only read:

```sh
lamss data scrub <originals> <staging> --rules mit/cruise-data/2016-02-icex16-mbat/scrub.yml
lamss data verify <staging>/2016-02-icex16-mbat --rules <same> --originals <originals>
lamss data publish <staging>/2016-02-icex16-mbat --rules <same> --originals <originals> --profile <aws profile>
```

- **Rules:** each cruise has a directory, `<toolbox>/cruise-data/<cruise>/`, holding `scrub.yml` and the `README.md` that goes in the bucket beside the data. `scrub.yml` lists sessions; each names its node, its tier (`raw`, the default, for replay inputs; `reference` for results to compare against), a source directory and globs relative to it (they may reach into subdirectories; names are flattened into `<tier>/<node>/<session>/`). `binary` lists globs of files that are copied unchanged, because editing them would break them (`.goby`, `.h5`, PDF); they are still scanned. `redact` adds patterns, and `verify: allow:` regular expressions whose matches the address scan ignores.
- **scrub** copies each text file line by line into `<staging>/<cruise>/<tier>/<node>/<session>/<file>.zst` and writes `manifest.yml`, which lists each file's size and SHA-256 and counts what each rule changed. It replaces credential values (passwords, passphrases, database users and hosts) and host names in configuration with `REDACTED`, network addresses with `192.0.2.1`, home directories with `/home/user` (or `C:\\Users\\user`) and e-mail addresses with `user@example.com`. Modem firmware versions (`$CAREV`) look like addresses and are kept. A cruise can add its own `redact` patterns.
- **verify** scans every line again with separate, stricter patterns, so a gap in one set is caught by the other. With `--originals` it also searches for every credential value found in the original configuration files, and with `--literals <file>` for strings you list (keep that file out of the repository). It prints file, line and rule, never the matched text. `--rules` also checks every file against the manifest.
- **publish** runs verify and uploads only when it finds nothing. A file already in the bucket with the same SHA-256 is skipped; one with different contents stops the upload, because files under `raw/` are never replaced. `README.md` and `manifest.yml` go last.

Files are compressed with `zstd --long=27`, so decompress them with `zstd -d --long=27`.
