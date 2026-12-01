# GEOV

*This document written by Claude*

How lamss3 keeps feeding [GEOV](https://github.com/GobySoft/geov), the Google Earth Ocean Viewer, and what has to change in GEOV, Goby3 and lamss3 for that. The earlier plans said "GEOV is still used" and "`iMOOS2SQL` is replaced by `goby_geov_interface`" ([01](01-source-inventory.md), [09](09-toolboxes.md#core)) without reading GEOV; this plan checks both against the code and a test install.

Marks used below: **[tested]** was run in this session (see [Test install](#test-install)), **[code]** was read in the source, **[inferred]** is neither.

## What GEOV is today

GEOV (GobySoft/geov, HEAD `10a906c`, 2025-03-10) is a PHP web application over a MySQL database that serves KML network links to Google Earth.

| Part | What | Notes |
|---|---|---|
| Web application | 51 PHP files, about 12,000 lines, at `/geov` under the web root | `mysqli` throughout (ported to PHP 7 in "v1.0", 2018); credentials hard-coded in `connections/mysql.php` **[code]** |
| Database | `sql/1.0.sql`: `geov_core` (vehicles, positions, users, profiles, connections) and one database per module: `geov_moos_cp`, `_ctd`, `_depth`, `_mseas`, `_nafcon_target`, `_opgrid` | MyISAM, latin1/utf8; seeds 444 vehicles (mostly AIS), the module list and default vehicle images **[code]** |
| Modules | `core` (vehicles and tracks), `moos_opgrid` (op box, x/y grid, view point/polygon/circle), `moos_nafcon_target` (contacts and tracks), `moos_ctd`, `moos_cp`, `moos_mseas` (ocean-model overlays) | each has a `ge_viewer.php` that Google Earth polls every 1 to 30 s **[code]** |
| Installer | `scripts/geov_mirror` | interactive, run as root; installs Apache, PHP and `mysql-server`, resets the MySQL root password through `mysqld_safe --skip-grant-tables`, creates a database user with a fixed password, then downloads a data dump from gobysoft.org **[code]** |
| Feeders | `c++/src/iMOOS2SQL` (Goby 2-era MOOS app), `import_alog.php` (MOOS `.alog` import from a path on the server), `standalone/em3000.php` (sonar bathymetry to KML, offline) | the lamss copy of `iMOOS2SQL` is the same app ported to Goby 3's `GobyMOOSApp` **[code]** |

**How it is viewed.** An operator opens `http://<server>/geov/` in a browser, creates a user and a *profile* (realtime, playback or history; which vehicles, colours, track length, modules) and binds it to the IP address of the machine that runs Google Earth. Google Earth Pro (desktop) opens `geov_core_*.kml` from `dl_kml.php`, a network link to `networklinks.php`, which links each active module's `ge_viewer.php`; the server picks the profile by the client's address. Google Earth Pro desktop is the only client the README names; whether Google Earth on the web still refreshes network links is **[inferred]** not to be the case and was not checked.

### Google Earth Pro after June 2027

Google ends downloads of Google Earth Pro for desktop on 25 June 2027 ([Google Earth Help](https://support.google.com/earth/answer/168344?hl=en)); installed copies keep working, Google told [Android Authority](https://www.androidauthority.com/google-earth-pro-desktop-sunset-3685256/), and [TechRadar](https://www.techradar.com/computing/the-impact-to-thousands-of-companies-across-industries-will-be-huge-google-earth-pro-for-desktop-is-being-discontinued-and-some-users-are-furious) reports the same. That installed copies get no further updates is reported by third parties only. Google points users to Google Earth on the web and mobile.

For GEOV this means **[inferred]**:

- Google Earth Pro is GEOV's only documented client, and GEOV depends on what only the desktop app is known to do: KML network links that refresh every 1 to 30 s, fetched directly from a server on the ship LAN, with the server telling users apart by the client's IP address.
- Existing installs keep working after the date, but a new or rebuilt operator machine cannot get the app from Google. Keeping GEOV usable past 2027 means archiving the Linux, Windows and macOS installers now, accepting an unpatched desktop app, and on Apple silicon the end of Rosetta when Apple drops it, since there is no native build.
- Whether Google Earth on the web refreshes network links, and whether it can reach a server that is only on the ship LAN, was not checked; both are needed for GEOV's live view. If not, GEOV has no supported client after 2027.
- This weighs on the options below: the Docker image (S) keeps GEOV easy to run while it is still used, but the M-sized GEOV work (package, installer, hardening) is not worth starting, and Liaison's map, option (c), is the path that outlives Google Earth Pro.

### On current Ubuntu

| | 24.04 | 26.04 |
|---|---|---|
| PHP | 8.3.6 | 8.5.4 |
| Database | MariaDB 10.11.7 | MySQL 8.4.8 (`caching_sha2_password`) |
| Schema import (`sql/1.0.sql`) | works **[tested]** | works **[tested]** |
| All pages and module viewers return 200 | yes **[tested]** | yes **[tested]** |
| Log in, create profile, bind IP, save (web form) | works; PHP warnings only (undefined array keys) **[tested]** | same **[tested]** |
| Position from `goby_geov_interface` shown in `modules/core/ge_viewer.php` KML | only with strict SQL mode turned off **[tested]** | same **[tested]** |
| `goby_geov_interface` packaged (`goby3-apps`) | yes, `libmysqlclient21` | yes, `libmysqlclient24` (also 22.04) |

What breaks or is risky:

1. **Strict SQL mode.** Both MariaDB and MySQL default to `STRICT_TRANS_TABLES`. A feeder's `REPLACE INTO core_vehicle` omits `vehicle_owner`, which is `NOT NULL` without a default, so registering a new vehicle fails with error 1364; `goby_geov_interface` then writes every position with vehicle id 0 and the vehicle never appears **[tested]**. Vehicles already in `core_vehicle` are unaffected. Workaround: `sql_mode = NO_ENGINE_SUBSTITUTION` on the server.
2. **The installer does not fit 24.04/26.04.** It changes the root password and uses `mysql_native_password`, which MySQL 8.4 no longer enables by default, and its data comes from a gobysoft.org URL this session could not reach **[inferred; not run]**. The schema in `sql/` installs fine by hand **[tested]**, and a Docker image replaces the installer ([Running GEOV in Docker](#running-geov-in-docker)).
3. **Default credentials in a public repository.** The web application's database user and password, and the root password the installer sets, are fixed strings in `connections/mysql.php` and `scripts/geov_mirror`. Any server installed this way has well-known credentials **[code]**.
4. **Network assumptions.** KML links are built from `SERVER_ADDR` and the fixed path `/geov/`; profiles are keyed on the client's IPv4 address (`char(15)`). A container with published ports, a reverse proxy, NAT or IPv6 breaks the links or merges users **[code]**.
5. **Web security.** Request parameters are concatenated into SQL (about 100 uses of `$_GET`/`$_POST`), `mysql_dump.php` returns the database to anyone, `phpinfo.php` is exposed and `import_alog.php` reads any path on the server **[code]**. Acceptable on an isolated ship LAN, not on the internet.
6. **No retention.** `core_data` grows forever (MyISAM; the seed's auto-increment is past 3.3 million) **[code]**.

## How data gets into GEOV

```mermaid
flowchart LR
  subgraph old [old LAMSS topside]
    nr1[NODE_REPORT<br/>OP_BOX, VIEW_*<br/>TRACK_REPORT_IN, ...] --> mdb1[(MOOSDB)] --> i2s[iMOOS2SQL]
  end
  subgraph new [lamss3 topside]
    pnr[pNodeReporter<br/>+ reports over acomms] --> mdb2[(MOOSDB)] --> gw[lamss_goby_moos_gateway<br/>+ lamss plugin]
    gw -- "goby::middleware::frontseat::node_status<br/>NodeStatus" --> gyd[gobyd]
    gyd --> ggi[goby_geov_interface<br/>geov component]
    gyd --> lia[goby_liaison map tab<br/>viewer component]
  end
  subgraph srv [GEOV server]
    db[(MySQL / MariaDB<br/>geov_core, geov_moos_*)] --> php[PHP: networklinks.php,<br/>ge_viewer.php]
  end
  i2s -- "core_vehicle, core_data,<br/>module *_data" --> db
  ggi -- "core_vehicle, core_data" --> db
  php -- "KML network links<br/>(HTTP poll, 1-30 s)" --> ge[Google Earth Pro]
  web[browser: profile manager] --> php
```

A feeder writes three kinds of rows:

- `geov_core.core_vehicle`: looked up by lower-case name and type; if absent, inserted with id `MAX(vehicle_id)+1` among ids below 10^8.
- `geov_core.core_data`: one row per position: vehicle id, user id, time, lat, lon, heading, speed, depth.
- `geov_<module>.<module>_data`: `(data_time, data_userid, data_variable, data_value)`, a MOOS variable name and its string value, read by that module's `ge_viewer.php`.

The user id is 0 for real data. In simulation mode the feeder looks up the profile bound to its own IP address (as the database server sees it) and writes that user's id, so simulated vehicles appear only in that profile.

### iMOOS2SQL and goby_geov_interface

| | `iMOOS2SQL` (lamss, `src/moos/iMOOS2SQL`) | `goby_geov_interface` (Goby3 `src/apps/zeromq/geov`) |
|---|---|---|
| Input | MOOS: `NODE_REPORT` (`status_var`) and any echoed variables | Goby3 interprocess: `goby::middleware::frontseat::node_status` (`NodeStatus`) |
| Vehicle key | MMSI, or name + type; takes `LOA`, `BEAM` from the report | name + `VehicleType` name, both lower-cased; no LOA/beam |
| Position | lat/lon, or x/y through the datum | `global_fix` lat/lon only |
| Rate limit | 1 s per vehicle | `position_report_interval` (default 1 s) |
| Module tables (`aux_db` echo) | yes: any MOOS variable into any module database | **no** |
| Reconnect | `MYSQL_OPT_RECONNECT` | the same; deprecated, prints a warning at start **[tested]** |
| Credentials | `mysql_host`, `mysql_user`, `mysql_password` in the config | the same, all plain config fields; also accepted on the command line **[tested]** |
| Status | attic | packaged on 22.04, 24.04 and 26.04 |

Code problems in `goby_geov_interface` **[code]**: the strict-mode failure above (it never writes `vehicle_owner`) and then caches id 0 for that vehicle until restart **[tested]**; `MAX(vehicle_id)+1` on an empty `core_vehicle` returns NULL, which is copied into a `std::string` (undefined behaviour); a failed connection logs `cfg().DebugString()`, and Goby3 logs the whole configuration at `DEBUG2`, both including the password; the Unix socket path is fixed to `/var/run/mysqld/mysqld.sock`.

### Field mapping

The lamss3 source of `NodeStatus` on a topside is the gateway plugin: every `NODE_REPORT` on the topside MOOSDB (its own `pNodeReporter` and vehicle reports received over acomms) becomes a `lamss.core.LegacyNodeReport` and, when it has a finite lat/lon, a `NodeStatus` on `goby::middleware::frontseat::node_status`. This is on the M1 branches (commits `54d7148`, `d185d5a`), not yet on `main`; goby_liaison's map tab reads the same group.

| `core_data` / `core_vehicle` column | `NodeStatus` (Goby3) | `LegacyNodeReport` / `NODE_REPORT` key |
|---|---|---|
| `vehicle_name` | `name`, lower-cased | `NAME` |
| `vehicle_type` | `VehicleType_Name(type)`, lower-cased: `auv`, `usv`, `ship`, ...; `unknown` when unset | `TYPE`, upper-cased and parsed as a `VehicleType`; a type that is not a `VehicleType` name, such as `KAYAK`, leaves it unset |
| `vehicle_owner`, `vehicle_loa`, `vehicle_beam` | not written | not carried |
| `data_vehicleid` | from the lookup above | |
| `data_time` | `time`, unwarped to UTC (needs the cruise's warp in `app.simulation`) | `TIME` or `UTC_TIME` |
| `data_lat`, `data_long` | `global_fix.lat`, `global_fix.lon` | `LAT`, `LON` |
| `data_heading` | `pose.heading` (degrees) | `HDG` |
| `data_speed` | `speed.over_ground` (m/s) | `SPD` |
| `data_depth` | `global_fix.depth` (m) | `DEPTH`, or pNodeReporter's `DEP` |
| `data_quality` | not written (default 10) | |
| `data_userid` | 0, or the simulation user | |

`core_vehicle_default` seeds images for types `auv`, `ship` and `kayak`; any other type, including `usv`, gets the default icon until set in `vehicle.php`.

### What iMOOS2SQL fed besides positions

The old topside plug (`missions-lamss/topside/topside_plugs/iMOOS2SQL.plug`, also in the expanded mbat topside configuration) echoed:

| Module database | MOOS variables | Shows | Producer in lamss3 (M1 branches) |
|---|---|---|---|
| `geov_moos_opgrid` | `LAT_ORIGIN`, `LONG_ORIGIN`, `OP_BOX`, `OLD_VIEW_POINT`, `OLD_VIEW_POLYGON`, `VIEW_CIRCLE` | op box, x/y grid on the datum, view geometry | `OP_BOX`: mission manager initializer (vehicle side); `OLD_VIEW_POINT`: `pViewMessage`; `OLD_VIEW_POLYGON`: gateway plugin. This answers the open question in the `pViewMessage` page: the `OLD_VIEW_*` variables are for GEOV |
| `geov_moos_nafcon_target` | `NAFCON_MESSAGES`, `ACTIVE_CONTACTS`, `CONTACT_MESSAGE`, `TRACK_REPORT_IN` | contacts and tracks | `TRACK_REPORT_IN`: sonar's `lamss_track` acomms message |
| `geov_moos_mseas` | `MSEAS_DISPLAY_TXT_FILE_PATH` (with `mseas_display`) | MSEAS ocean-model overlay | none |

`moos_ctd` was fed by a separate MATLAB process (`ctd_geov`). `goby_geov_interface` feeds none of the module databases. The op box can instead be typed into the opgrid module's profile (`profile_opbox`) in the web page.

## Options

| | (a) Feed GEOV as it is | (b) Modernise GEOV upstream | (c) Use Liaison / OpenCPN instead |
|---|---|---|---|
| What | `geov` mission component runs `goby_geov_interface` against a GEOV server set up by hand | (a), plus GEOV gets a schema fix, configuration from the environment, a Docker image, CI and hardening | goby_liaison's map tab (already configured by the `viewer` component on the M1 branches) and `goby_opencpn_interface` |
| lamss3 cost | S | S | none beyond the viewer |
| Upstream cost | S (Goby3 fixes) | M to L (GEOV) | none; a KML export from Liaison would be new Goby3 work |
| Server | Apache + PHP + MySQL/MariaDB with credentials | the same, as a Docker image run with `docker compose` | none |

What GEOV still offers that (c) does not: Google Earth's imagery and 3D globe (with its offline cache), per-user profiles shared by several machines on the ship LAN, a server-side history of every position with playback, `.alog` import, the module overlays (op grid, contacts and tracks, ocean models) and vehicle icons scaled to length and beam. What (c) offers: no database, web server or credentials, part of the mission, a browser instead of a desktop client, online chart and bathymetry layers (OSM, GEBCO, Esri, NOAA charts, OpenSeaMap), S-57 ENC overlays, and code that is maintained. The map tab is in the packaged `goby3-gui` (3.6.1+60 and later; `ProtobufMapConfig` in `liaison_config.proto`), not in the 3.6.1 source tag.

**Recommendation: (a) now, with the part of (b) that removes known breakage and makes the server easy to stand up: GEOV's own Docker image, run with `docker compose`, is the default way to run a GEOV server ([below](#running-geov-in-docker)); decide on the rest after M2.** GEOV stays an external service that lamss3 feeds but does not install or ship; lamss3's docs point at GEOV's compose file. The upstream fixes worth doing regardless are the Goby3 credential and strict-mode fixes, GEOV's schema default, configuration from the environment and the image (all S). A Debian package, a host installer and the security hardening (M) are worth it only if GEOV is still wanted once operators have used the Liaison map on a cruise.

| Decided by this plan (change here if you disagree) | Open for the owner |
|---|---|
| lamss3 feeds GEOV only through `goby_geov_interface`; `iMOOS2SQL` stays in the attic | Is GEOV wanted beyond the mbat cruise, or is the Liaison map enough after M2? |
| The feed is a separate, optional `geov` component in `gui`, not part of `viewer` | Are the module overlays (op box, contacts and tracks) needed in GEOV, or only vehicle positions? |
| No credential is ever a mission parameter or in any rendered file | Who looks after the GEOV server on the ship (image updates, the database volume)? |
| GEOV is not installed by `lamss setup`/`init.sh` and not in any `dependencies.yml` | Does the GEOV server run on the topside machine (the compose file's default) or another machine on the ship LAN? |
| The default GEOV server is GEOV's Docker image with MariaDB, run by `docker compose` with host networking; a hand install from `sql/` remains possible but is not the documented path | |
| Strict SQL mode is fixed in the feeder (Goby3) and the schema (GEOV); until then the Docker image relaxes it, so users need not | |

## Running GEOV in Docker

*This section written by Claude*

The default way to run a GEOV server is GEOV's own Docker image and a compose file (V8 with V2), on the topside or another Linux machine on the ship LAN:

```sh
# once: a database user and password, in the same file the geov component reads
install -m 600 /dev/null ~/.config/lamss/geov.env
printf 'GOBY_GEOV_MYSQL_USER=geov\nGOBY_GEOV_MYSQL_PASSWORD=%s\n' "$(openssl rand -hex 16)" > ~/.config/lamss/geov.env
docker compose --env-file ~/.config/lamss/geov.env up -d     # in GEOV's docker/ directory
# then http://<server>:8080/geov/ in a browser, and Google Earth Pro on the KML from dl_kml.php
```

- **Two containers**: `web` (Ubuntu 24.04, Apache, PHP 8.3, GEOV copied to `/geov`) and `db` (`mariadb:10.11`). On its first start `db` loads `sql/1.0.sql` and creates the database user from the env file, with access to the `geov_*` databases only; its root password is random and never shown. The data lives in the `geov-db` volume, so it survives image updates and `docker compose down` (but not `down -v`).
- **Host networking** for both. GEOV builds every KML link from the address and port the client connected to (`SERVER_ADDR`, `SERVER_PORT`), and binds profiles to the client's IP address, so it must see real addresses; published ports behind Docker's NAT would break both **[code]**. This needs a Linux host: Docker Desktop on macOS or Windows does not give containers the host's network **[inferred]**. Apache listens on `GEOV_HTTP_PORT` (8080 by default, away from Liaison and MOOS), and MariaDB on `127.0.0.1:3306` only; a feeder on another machine needs `--bind-address` changed in the compose file and the LAN firewall to allow it.
- **Configuration from the environment**: the image replaces `connections/mysql.php` with one that reads `GEOV_DB_HOST`, `GEOV_DB_PORT`, `GEOV_DB_USER` and `GEOV_DB_PASSWORD` (V2), so no credential is in the image or the repository. The compose file maps them from the env file's `GOBY_GEOV_MYSQL_*`, the names the `geov` component already uses (see [Credentials](#credentials)).
- **Strict SQL mode**: MariaDB runs with `--sql-mode=NO_ENGINE_SUBSTITUTION` until G1 or V1 is released.
- **Less exposed**: `phpinfo.php` and `mysql_dump.php` are left out of the image. The rest of V6 still applies: keep the server on the ship LAN.
- **Not changed**: GEOV's PHP, schema and client. The image does not make Google Earth Pro available after its download end.

Tested in this session **[tested]**: the image built from GEOV `10a906c`; MariaDB loaded the schema and created the user; every page returned 200, `phpinfo.php` and `mysql_dump.php` 404; `dl_kml.php` linked `http://127.0.0.1:8080/geov/networklinks.php`; the core viewer queried the database (its "no profile is active for this ip address" reply); and the packaged `goby_geov_interface` (3.7.0+2) on the host, fed one `NodeStatus` through `gobyd`, registered a new vehicle and wrote its position (no strict-mode failure). Not tested: Google Earth itself, a feeder on another machine, an image update over an existing volume.

The prototype's files, for V8 (GEOV's `docker/` directory):

<details><summary><code>docker/Dockerfile</code>, <code>docker/mysql.php</code>, <code>docker/entrypoint.sh</code></summary>

```dockerfile
FROM ubuntu:24.04
RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends apache2 libapache2-mod-php php-mysql \
 && rm -rf /var/lib/apt/lists/*
COPY . /var/www/html/geov
# credentials come from the environment, not from the repository
COPY docker/mysql.php /var/www/html/geov/connections/mysql.php
RUN rm -rf /var/www/html/geov/docker /var/www/html/geov/phpinfo.php /var/www/html/geov/mysql_dump.php
COPY --chmod=755 docker/entrypoint.sh /usr/local/bin/geov-entrypoint
ENV GEOV_HTTP_PORT=8080 GEOV_DB_HOST=127.0.0.1 GEOV_DB_PORT=3306
ENTRYPOINT ["geov-entrypoint"]
```

```php
<?php
	$hostname = getenv("GEOV_DB_HOST");
	$database_core = "geov_core";
	$username = getenv("GEOV_DB_USER");
	$password = getenv("GEOV_DB_PASSWORD");
	$connection = mysqli_connect($hostname, $username, $password, "", (int) getenv("GEOV_DB_PORT")) or trigger_error(mysqli_error($connection),E_USER_ERROR);

mysqli_select_db($connection, $database_core) or die(mysqli_error($connection));

?>
```

```sh
#!/bin/sh
set -e
: "${GEOV_DB_USER:?}" "${GEOV_DB_PASSWORD:?}"
sed -i "s/^Listen .*/Listen ${GEOV_HTTP_PORT}/" /etc/apache2/ports.conf
# Apache hands its environment to PHP only through PassEnv
printf 'PassEnv GEOV_DB_HOST GEOV_DB_PORT GEOV_DB_USER GEOV_DB_PASSWORD\n' > /etc/apache2/conf-enabled/geov-env.conf
exec apache2ctl -D FOREGROUND
```

</details>

<details><summary><code>docker/compose.yaml</code>, <code>docker/initdb/02-geov-user.sh</code></summary>

```yaml
# docker compose --env-file ~/.config/lamss/geov.env up -d
# host networking: GEOV builds KML links from the server address and binds profiles to client IP addresses
name: geov
services:
  db:
    image: mariadb:10.11
    network_mode: host
    restart: unless-stopped
    command: ["--sql-mode=NO_ENGINE_SUBSTITUTION", "--bind-address=127.0.0.1", "--port=${GEOV_DB_PORT:-3306}"]
    environment:
      MARIADB_RANDOM_ROOT_PASSWORD: "1"
      GOBY_GEOV_MYSQL_USER: ${GOBY_GEOV_MYSQL_USER:?}
      GOBY_GEOV_MYSQL_PASSWORD: ${GOBY_GEOV_MYSQL_PASSWORD:?}
    volumes:
      - geov-db:/var/lib/mysql
      - ../sql/1.0.sql:/docker-entrypoint-initdb.d/01-geov-schema.sql:ro
      - ./initdb/02-geov-user.sh:/docker-entrypoint-initdb.d/02-geov-user.sh:ro
  web:
    build: {context: .., dockerfile: docker/Dockerfile}
    image: ghcr.io/gobysoft/geov
    network_mode: host
    restart: unless-stopped
    depends_on: [db]
    environment:
      GEOV_HTTP_PORT: ${GEOV_HTTP_PORT:-8080}
      GEOV_DB_PORT: ${GEOV_DB_PORT:-3306}
      GEOV_DB_USER: ${GOBY_GEOV_MYSQL_USER:?}
      GEOV_DB_PASSWORD: ${GOBY_GEOV_MYSQL_PASSWORD:?}
volumes:
  geov-db:
```

```sh
#!/bin/sh
mariadb -uroot -p"$MARIADB_ROOT_PASSWORD" <<SQL
CREATE USER IF NOT EXISTS '${GOBY_GEOV_MYSQL_USER}'@'%' IDENTIFIED BY '${GOBY_GEOV_MYSQL_PASSWORD}';
GRANT ALL ON \`geov\_%\`.* TO '${GOBY_GEOV_MYSQL_USER}'@'%';
SQL
```

</details>

## Work items

Sizes: S up to two days, M up to two weeks, L more. **mbat** marks a prerequisite for using GEOV on the mbat cruise.

```mermaid
flowchart LR
  n0[lamss3: NodeStatus from<br/>gateway on main] --> l1[L1 geov component]
  g2[G2 Goby3: password from env,<br/>not logged] --> l2[L2 credentials]
  l1 --> l2 --> l3[L3 tests] --> l4[L4 docs]
  g1[G1 Goby3: owner field,<br/>empty table] --> use((mbat with GEOV))
  v1[V1 GEOV: schema default] --> use
  l2 --> use
  v2[V2 GEOV: config from env] --> v8[V8 GEOV: Docker image] --> use
  v8 --> v4[V4 CI, image publish]
  v2 -.-> v3[V3 host installer] -.-> v5[V5 package]
```

### lamss3

| # | Item | Size | mbat |
|---|---|---|---|
| L0 | Merge the gateway plugin's `NodeStatus` publication (M1 branches) to `main` | S | yes |
| L1 | `gui/missions/component/geov/`: `Geov` component, process `goby_geov_interface geov.pb.cfg`, template `geov.pb.cfg.j2` (`app.pb.cfg.j2` include for warp and interprocess; `mysql_host`, `mysql_port`, `mysql_core_db_name`, `position_report_interval`, `simulation` params, `simulation` defaulting to true in `sim` mode); `optional("geov")` on `Topside`, off unless the cruise or `--set` turns it on; health on | S | yes |
| L2 | Credentials as below; the component raises `MissionError` at launch when they are missing | S | yes |
| L3 | Tests: a render test (component off by default; no password in `context.yaml`, `mission.yaml`, `supervisord.conf` or `geov.pb.cfg`); an integration test in CI with a MariaDB service container loaded from GEOV's `sql/1.0.sql`, publishing a `NodeStatus` (`goby zeromq publish` or `lamss mission test`) and asserting a `core_data` row. A mocked database is not useful: the SQL is inside the Goby3 binary | S | no |
| L4 | Docs: the component's page, an operator page "Using GEOV" (server setup pointing at GEOV's README, `sql_mode` until G1/V1 are released, credentials file, Google Earth Pro, binding a profile), and this plan's corrections in [01](01-source-inventory.md) and [09](09-toolboxes.md) | S | no |
| L5 | Module feeds, if the owner wants them and G4 is not done upstream: a small Goby3 app in `gui` writing `OP_BOX`, `OLD_VIEW_*` and `TRACK_REPORT_IN` rows to the opgrid and nafcon_target tables | M | no |

### Goby3 (`goby_geov_interface`)

| # | Item | Size | mbat |
|---|---|---|---|
| G1 | Write `vehicle_owner` (new optional `vehicle_owner` field, default `""`) so registration works under strict SQL mode; handle a NULL `MAX(vehicle_id)`; do not cache id 0 after a failed insert | S | yes, unless the server's `sql_mode` is relaxed or V1 is installed |
| G2 | `(goby.field).cfg.env` on `mysql_user` and `mysql_password` (`GOBY_GEOV_MYSQL_USER`, `GOBY_GEOV_MYSQL_PASSWORD`); make `mysql_password` optional in the proto so it can come from the environment; redact it from the connect-failure message | S | no (the interim below works) |
| G3 | Replace `MYSQL_OPT_RECONNECT` with an explicit ping and reconnect; optional TLS (`ssl_mode`, CA file) for a server off the topside machine | S | no |
| G4 | Optional module feeds: repeated `{group, type, field → module database, variable}` entries so module tables can be fed from Goby3 groups (replaces `aux_db`) | M | no |

### GEOV

| # | Item | Size | mbat |
|---|---|---|---|
| V1 | Schema: `DEFAULT ''` for `vehicle_owner` (and any other `NOT NULL` column feeders omit), shipped as `sql/1.1.sql` plus a migration; document `sql_mode` | S | yes, unless G1 or a relaxed `sql_mode` |
| V2 | Read database settings from the environment (or a file outside the web root, `/etc/geov/config.php`); remove the fixed user and passwords from the repository | S | yes, for V8 |
| V3 | Non-interactive host installer for 24.04 and 26.04, only for a site that cannot run Docker: MariaDB or MySQL 8.4, schema from `sql/` (no network dump), random database password written to V2's file, no root password change, an Apache config snippet | M | no |
| V4 | CI (GitHub Actions): `php -l` on 8.3 and 8.5, MariaDB and MySQL services, schema import, a smoke test (pages return 200, a `core_data` row appears in `ge_viewer.php`'s KML), like [the test below](#test-install); build V8's image, run its compose file in the job and publish the image on tags | S | no |
| V5 | A `geov` Debian package in the GobySoft repository (files in `/usr/share/geov`, Apache config, `dbconfig-common` for the database and user), only for a site that cannot run Docker | M | no |
| V6 | Hardening, only if GEOV is reachable beyond the ship LAN: prepared statements for request parameters; remove or protect `mysql_dump.php`, `phpinfo.php` and the path input of `import_alog.php`; links from `HTTP_HOST`; IPv6-sized `connected_ip` | M | no |
| V7 | Retention: a cleanup of old `core_data` rows (configurable age) | S | no |
| V8 | Docker image and compose file in GEOV's `docker/` ([below](#running-geov-in-docker)); image published as `ghcr.io/gobysoft/geov` by V4 | S | yes |

**Minimum for mbat**: L0, L1, L2, V2 and V8 (the image's MariaDB runs with `sql_mode` relaxed until G1 or V1 is released); a Linux machine on the ship LAN with Docker for the GEOV server; and Google Earth Pro on the operator machines, installed while it can still be downloaded ([above](#google-earth-pro-after-june-2027)).

## Credentials

GEOV's database user and password must never be committed, never be a mission parameter (parameters are written to `mission.yaml` and `context.yaml`) and never be in `Process.environment` (written to `supervisord.conf`).

- The operator keeps them in a file outside any repository, `~/.config/lamss/geov.env` (mode 0600), with `GOBY_GEOV_MYSQL_USER=...` and `GOBY_GEOV_MYSQL_PASSWORD=...`, and sources it in the shell that runs `lamss mission sim|run` (or the system unit that does). supervisord passes its environment to every program.
- The same file is the Docker setup's `--env-file`: the database container creates that user on its first start, and the web container reads it from the environment ([Running GEOV in Docker](#running-geov-in-docker)). The database root password is random and never stored.
- With G2, `goby_geov_interface` reads both from the environment and the rendered `geov.pb.cfg` has no credential at all.
- Until G2 is released, the component's command is `sh -c 'exec goby_geov_interface geov.pb.cfg --mysql_user="$GOBY_GEOV_MYSQL_USER" --mysql_password="$GOBY_GEOV_MYSQL_PASSWORD"'`. The rendered files contain only the variable names; the value is visible in the process's command line to local users, which is acceptable on a single-operator topside.
- The component pins the interface's verbosity at `DEBUG1` or below, since Goby3 logs the whole configuration at `DEBUG2`.
- The old configurations hold a database host, user and password in plain text (`missions-lamss/topside/topside_plugs/iMOOS2SQL.plug`, `missions-lamss/topside/all.def`, and the generated mbat topside configuration); none of them are carried into lamss3, and those credentials should be treated as known and changed on any server that still uses them.

## Test install

Run in this session on Ubuntu 24.04 and 26.04 root filesystems built with `debootstrap` (Docker Hub was rate-limited) and imported into Docker, from Ubuntu's own packages: Apache, `libapache2-mod-php`, `php-mysql`, and MariaDB (24.04) or MySQL (26.04). GEOV `10a906c` was copied to `/var/www/html/geov`, `sql/1.0.sql` imported, and a database user created for the web application. On the host, `gobyd` and the packaged `goby_geov_interface` (3.6.1+60) connected over TCP with a separate test user; `goby zeromq publish` sent `NodeStatus` messages on `goby::middleware::frontseat::node_status`. Then: every page and module viewer was fetched; a user and a profile were created and bound through the profile manager's forms; the profile's vehicle row was set to visible; `modules/core/ge_viewer.php` was fetched and checked for the vehicle's placemark and coordinates. Not tested: Google Earth itself, playback and history modes, the module viewers with data, `import_alog.php`, the installer.
