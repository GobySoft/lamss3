# lamss data

*This page written by Claude*

`lamss data` puts recorded cruise logs in the public [`lamss-cruise-data`](https://lamss-cruise-data.s3.us-east-1.amazonaws.com/2016-02-icex16-mbat/README.md) bucket, so they can be replayed. Publishing is three steps, and the originals are only read:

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
