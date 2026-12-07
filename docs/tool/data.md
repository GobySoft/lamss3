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
