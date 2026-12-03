# Changelog

All notable changes to ShackBook are recorded here. Entries before the
rename below refer to the project under its former name, ShackLog, and
are left unedited as the historical record. The format follows
[Keep a Changelog](https://keepachangelog.com/), and the project uses
[semantic versioning](https://semver.org/). Releases are cut by pushing a
`vX.Y.Z` tag; CI then builds the Windows installer + zip, Linux AppImage, and
macOS DMG and attaches them to the GitHub release.

## [Unreleased]

## [0.12.1] - 2026-12-02

### Fixed
- **The Windows installer and zip now carry the Visual C++ runtime.** On a PC that had never
  had the runtime installed, ShackBook stopped at start with "VCRUNTIME140_1.dll was not
  found". The runtime DLLs are now installed next to ShackBook.exe; no admin rights needed.
- **Session Map and Grid Map follow a log switch.** With either map left open, File →
  Switch Operator / Log left it showing the log you had come from: on the Session Map,
  Previous and Next went on walking that log's sessions. Both now re-read the log as soon
  as the switch is made, and the Grid Map's band and mode filters go back to All.

## [0.12.0] - 2026-12-01

### Added
- **Propagation** (Tools → Propagation…): the space-weather numbers with an explanation,
  for operators who see "SFI 102, K 1" and want to know what to do about it.
  - Solar flux, K, A and the X-ray level, each with a word (moderate, quiet, minor storm)
    and a sentence saying what it means for HF today.
  - Every band from 160 m to 10 m is rated Good, Fair or Poor, by day and after dark, with
    a "best by day / best after dark" line. Flux sets the starting rating; K 4 or more and
    an M or X class flare mark it down, and the text says when they have.
  - A figure that is too old to act on is marked `(old)` and not used: a flare reading from
    two hours ago does not mark today's bands down.
  - It is a rule of thumb for the band as a whole, and the window says so. It does not know
    where the other station is, the hour, the season or your antenna.
  - The figures come from the NOAA Space Weather Prediction Center (no account needed) and
    are fetched every 15 minutes, only while the window is open.
  - When a fetch fails the window keeps the last figures and says why in a few words
    ("the server replied 503 Service Unavailable", "no answer from the server"). If no
    figures have arrived yet it says so.
  - A is worked out as the mean of the last eight 3-hour values, the 24 hours up to the
    latest K period. NOAA's file gives one 3-hour value per row, which is not the daily A.

### Fixed
- **macOS: ShackBook no longer mistakes an empty port for a running rigctld.** On a Mac a
  connection to a local port with nothing on it was reported as connected, so when ShackBook
  was set to run rigctld itself it adopted a server that was not there and never started
  one. **Test connection** said "rigctld closed the connection during the test" where it
  should have said nothing was listening. Found by running the tests on macOS for the first
  time. Windows and Linux were not affected.
- **macOS: the rig no longer shows as connected when rigctld is not running.** The same
  false "connected" reached the live rigctld link, which turned the rig indicator on for
  a moment at every retry and kept the retry delay from growing.

## [0.11.0] - 2026-11-28

### Added
- **Wanted Calls** (Tools → Wanted Calls…): name up to three callsigns and ShackBook watches
  every spot source for them (DX cluster, POTA, N1MM+/DXLog, WSPR). For a contest, where a
  spot scrolls out of sight before it can be clicked.
  - A match flashes the row in two colours for a minute, brings the window to the front, and
    can beep (off by default).
  - The sighting stays on the row, with its frequency, mode, age and spotter, after the spot
    itself has gone. A re-spot on another frequency replaces it.
  - **Tune** moves the radio to the held frequency, and sets the mode when the spot gave one.
  - `G0JKN` also matches `G0JKN/P` and `F/G0JKN`.
  - `*` stands for the part of a call you did not copy, anywhere in the entry: `VP8*` (starts
    with), `*JTP` (ends with), `*JTP*` (contains), `CA*TP` (gap in the middle). A pattern needs
    two real characters besides its stars; a shorter one is marked "too short" and matches nothing.
  - The calls are saved with the log.

### Fixed
- **POTA spots stayed listed for hours west of UTC.** The POTA feed gives each spot's time in UTC
  with no zone marker, and it was read as local time. In US Eastern a spot looked five hours
  newer than it was, so it stayed in the Spot Index about five and a half hours instead of 30
  minutes. Times with no zone marker are now taken as UTC.

## [0.10.0] - 2026-11-21

### Added
- **What working each spot would add to the log** (Spot Index, new **Need** column). Each spot
  is marked **ATNO**, **NEW BAND**, **NEW MODE**, **NEW SLOT** or `worked`, with the wanted ones
  in bold. A tooltip names the bands and modes the log already holds for that country.
  - Spots and log are matched through `cty.dat` from both sides, not through the stored country
    name, which is ambiguous (DXCC 291 appears as both "United States" and "Alaska" in a real log).
  - A call `cty.dat` cannot place, or a frequency on no amateur band, is left blank rather than
    guessed. A spot with no mode can be ATNO or NEW BAND but never NEW MODE.
  - Checked against a real 16,538-QSO log: 99.92% of its callsigns resolve.
  - (#43, #45)
- **WSPR spots from an AetherWSPR receiver on the radio**, a fourth spot source beside the DX
  cluster, POTA and N1MM+/DXLog.
  - ShackBook polls the agent's status page; the radio does the decoding, and no PC is involved.
  - WSPR spots are spot-panel only and never reach the logbook. They are beacon receptions, not
    QSOs, so they don't count toward DXCC, WAS or grids.
  - The first poll after connecting does not flood the panel with the agent's history.
  - Switch it on in **Settings → DX Cluster → WSPR (AetherWSPR on the radio)**: tick the box
    and enter the radio's address (port 48995, polled once a minute by default). (#42, #50)

### Changed
- **New app icon**: the G0JKN "signal ring" ShackBook mark, in every size from 16 to 256 px
  (the old icon was a single 674×659 image). Used for the program and the Windows installer.
  (#46)
- **macOS builds come from macos-15**; GitHub retired the macos-14 runners. The DMGs still
  support macOS 12 or later. (#47)

### Fixed
- **Moving off a spot no longer keeps the previous station's call and comment.** QSY to a
  frequency with no spot and the call and comment stayed in the entry fields, so a park
  reference or cluster note could be saved against an unrelated QSO. A small QSY around the same
  station still keeps them. (#41)

## [0.9.0] - 2026-10-05

### Added
- **CW keyer** (Settings → CW keyer, off by default). F1–F8 send CW messages over TCI
  (`cw_macros`) with `{CALL}`, `{MYCALL}`, `{RST}`, `{NR}`, `{EXCH}` and `{NAME}`, cut numbers
  (5NN, TT1), the radio's speed with −/+, and **Esc or STOP to stop**. The first ShackBook
  feature that can transmit, so it only ever sends on an explicit key or click (never on QSO
  save, a spot or a timer), only in a CW mode, and a new message replaces one still going out.
  If the radio doesn't key (e.g. a TCI server without a CW keyer, like AetherSDR's demo radio),
  the panel says so. Tested on air on a FLEX-6500 via AetherSDR. Contributed by Tony KX3H.
  (#32, #34)
- **QSO party entry layout** (Tools → QSO Party Layout). Picking a contest puts its exchange
  fields first in tab order and labels the exchange boxes for it (e.g. "←COUNTY"). Fields the
  contest doesn't use are dimmed and skipped by Tab, never hidden. A banner shows the layout is on
  and has **Exit layout**, which puts the form and your contest settings back exactly as they were.
  The layout survives a restart; once the party's dates are over the banner says so, but it never
  switches back by itself. While a party is running, ShackBook offers its layout and only switches
  if you say yes. Saving a QSO with a needed exchange field empty warns once; press Enter again
  to log it anyway. (#18)
- **N1MM+ / DXLog bandmap spots over UDP**, a third spot source beside the DX cluster and
  POTA (Settings → DX Cluster, off by default, port 12060). Spots carry the logger's contest
  state, shown in a new Status column of the Spot Index: dupes are greyed rather than hidden,
  needed multipliers are bold. A spot the logger removes is removed here too, for that band
  only. Receive-only. If the port is already held (often by SmartSDR CAT), ShackBook says so
  instead of sitting quietly. (#11)
- **"Test connection" for Hamlib rigctld radios** (Settings → TCI, when following the radio via
  rigctld). It asks rigctld for the radio's frequency and mode at the Host and Port as typed, and
  says what came back, e.g. "Connected to rigctld at 127.0.0.1:4532: IC-9700 reports
  435.645935 MHz, FM." When it can't, it names the broken link: nothing listening, no answer,
  rigctld silent, a serial-port error, a reply that doesn't make sense, or (the case that used to
  look like success) **rigctld up but the radio not answering**, which points at the baud rate and
  model. Read-only: it never keys or tunes the radio. (#15)

### Changed
- **Built with Qt 6.8.3** (was 6.8.0): three patch releases of Qt bug fixes, and the same Qt as
  AetherSDR. No change to the supported OS versions.

### Fixed
- **The TCI link no longer drops and reopens once a second after a reconnect.** A reconnect timer
  outlived the connection it was for, so after any reconnect (or saving Settings) the link
  churned indefinitely, making frequency, mode, TX state and the MQTT status flap and forgetting
  the measured TX power. Found and fixed by Tony KX3H. (#33)

## [0.8.0] - 2026-10-04

### Added
- **Double-click a spot to tune the radio to it** (`Tools → Show Spot Index…`). Deliberately
  narrow: receiver 0 / VFO 0 only, no split, and the only commands it can send are frequency and
  mode, so it can never key the transmitter. (#9, #10)
- **FreeDV and RADE spots tune to a data sideband**, the way the radio carries them, instead of
  being refused. `FREEDV`, `RADE`, `DIGITALVOICE` and `DV` are all recognised. (#12)
- **Pick the rig, port and baud for a Hamlib radio** instead of composing a `rigctld` command
  line: a searchable list of Hamlib's rigs, the serial ports actually present, and the baud
  rate, with a ready-to-paste command. (#13)
- **ShackBook starts `rigctld` itself when nothing is already serving**, and stops only a
  `rigctld` it started, so no terminal has to stay open and no other program's `rigctld` is
  killed. (#13)
- **Log the power the radio measured.** With TCI, a new QSO takes the peak forward power of the
  most recent transmission instead of the fixed default. Settings → Operator, on by default;
  the default still applies when there is no measurement. (#23, #26)
- **Shack status over MQTT for Home Assistant** (Settings → MQTT): online/offline, radio
  connected, frequency, mode and band, transmitting (an on-air light), and today's QSO count,
  published retained with Home Assistant discovery. The last QSO's details are published only
  if you switch that on. (#24, #27)
- **Intel Mac build.** Releases now include `ShackBook-<version>-macos-x86_64.dmg`
  alongside the Apple Silicon DMG. It runs on macOS 12 or later. CI checks each DMG's
  architecture and minimum macOS before packaging it. (#29)

### Changed
- **The Apple Silicon DMG now runs on macOS 12 or later.** It previously required
  macOS 14 because no minimum was set, which shut out M1/M2 Macs still on Monterey
  or Ventura. (#30)
- **The radio link is named by the source in use.** The header no longer says "TCI offline"
  when the radio is followed through Hamlib `rigctld`. (#14)
- **Unit tests now run in CI** on Linux and Windows for every push and pull request. (#22, #25)

### Fixed
- **Hamlib's own Windows installer is found.** It installs to a version-stamped folder
  (`C:\Program Files\hamlib-w64-<version>\`) and doesn't add itself to PATH, so ShackBook
  missed an ordinary install.
- **Hamlib data and reverse modes are logged.** Modes such as `FM-D` or `USB-D` (an IC-9700
  reporting `FM-D`, for example) used to produce a QSO with no MODE field at all. (#16)
- **A spot carrying only a logger's phone bucket (`PH`) tunes the right sideband.** The radio
  used to move frequency but stay in its old mode. (#17)
- **Home Assistant shows frequency in MHz**, not as 10,000,000.000 Hz; the MQTT topic still
  carries whole Hz. (#28)
- **Source files store plain LF line endings**, ending MSVC's "Mac file format detected"
  warning. (#19, #21)

## [0.7.0] - 2026-08-27

### Changed
- **Renamed from ShackLog to ShackBook.** A UK amateur radio logging program
  has used the name ShackLog since at least 2005, holds `shacklog.co.uk` and
  `shacklog.com`, and is listed on DXZone. Continuing under that name would
  have been confusing for operators and unfair to the people who had it
  first, so this project moved rather than compete for the name.
- **Your logbooks move with you.** On first run, an existing
  `…/G0JKN/ShackLog/` data directory is **copied** — not moved — to
  `…/G0JKN/ShackBook/`, and the app tells you it has done so. The originals
  are left untouched; delete them by hand once you are satisfied. If you have
  already started logging under the new name, nothing is overwritten.
- ADIF exports now carry `PROGRAMID: ShackBook` and Cabrillo exports
  `CREATED-BY: ShackBook`. Logs exported before the rename keep the old name,
  which is correct — that is what produced them.

### Added
- **Session Map** (`Maps → Session Map…`) — plots one operating session's QSOs
  with great-circle paths from your own grid, coloured by band. A session is
  derived: a gap of more than two hours starts a new one, which keeps an
  evening crossing midnight UTC in one piece. Says how many QSOs it could not
  place rather than dropping them silently.
- **QSO Party mode** (`Tools → QSO Party…`) — a worked/needed county table for
  state QSO parties, with the needed counties listed rather than merely
  counted, and a calendar of what is running now or coming up.
- **US county reference list** — 3235 counties from US Census 2020 FIPS data,
  bundled rather than fetched so it works at a field site with no internet.
  Includes Virginia's independent cities, Louisiana parishes, Alaska boroughs
  and census areas, and Puerto Rico municipios.
- **Contest definitions and calendar** — what a contest's exchange is, and
  when it runs. The calendar stores recurrence rules ("the second full weekend
  of August") and computes dates, so it stays correct in years nobody updates
  the file. Every bundled definition states whether its exchange has been
  confirmed against the sponsor's published rules; all currently read
  UNCONFIRMED.

## [0.6.0] - 2026-08-05

### Added
- **Find radios** (Tools → Find radios…, and a button in Settings → TCI) — ShackLog
  now looks for TCI servers instead of asking you to type a host and port. Pick one
  from the list and it connects.
  - Only servers that answer a real TCI handshake are offered. A port that merely
    accepts a connection is **not** a radio, and listing one would be worse than
    listing nothing — other software in a busy shack sits on the same ports.

- **Radios without TCI.** Icom, Yaesu, Kenwood and anything else
  [Hamlib](https://hamlib.github.io/) drives can now be followed, through its
  `rigctld` program. Choose it under **Settings → TCI → Follow radio via**; host,
  port and nickname all follow the choice, so switching back to TCI finds its own
  settings again.
  - Hamlib reports the **radio's own model** ("IC-9700"), where TCI reports the
    application name. So contacts made through a CAT radio are attributed correctly
    with no nickname needed — the ambiguity that made nicknames necessary for TCI
    simply does not arise.
  - Frequency and mode arrive on the same path as TCI, so everything downstream —
    band, dupe checking, logging — behaves identically whichever kind of radio is
    attached.
  - ⚠ **Hamlib is not included.** It is a separate project under a different licence,
    and if you run WSJT-X or fldigi you very likely have it already. ShackLog finds
    it automatically, says plainly when it cannot, and lets you point at it — see
    *Following a non-TCI radio* in the README.
  - ShackLog will **not** start `rigctld` for you. That program takes the serial port
    exclusively, and a second copy fighting the first is a classic cause of CAT
    dropping out mid-contest.

### Fixed
- **Switching logs did not reconnect the radio.** Radio settings live inside each log,
  so opening a different log could leave the previous log's connection in place — or
  none at all. Invisible while every log used the same TCI server; it stopped being
  true the moment a log could choose a CAT radio instead.
- The header kept the previous log's callsign after a switch.
- The connection indicator said "TCI" even when following a radio over CAT, which sent
  you to the wrong settings page to work out why a link was down. It now names
  whichever link is actually in use.

## [0.5.0] - 2026-08-05

### Added
- **Every QSO now records which radio made it.** With several radios in the
  shack, a finished log could not answer "which rig worked that station?" —
  the `station` column existed but was never written. ShackLog now takes the
  radio name from the TCI connection, shows it in the status bar while you
  work (`TCI: ✓ Hermes-Lite 2 @ 127.0.0.1:40001`), and stores it on each QSO.
  It exports as ADIF `MY_RIG` and reads back in, so it survives a round-trip.
  - **Radio nickname** (Settings → TCI) — TCI reports the *application*, not
    the radio, so AetherSDR answers "AetherSDR" whether a Hermes-Lite 2 or a
    FLEX-6700 is behind it. A nickname is the only thing that can tell two
    rigs on the same software apart, so it takes precedence over the
    announced name. It is remembered per host and port.
  - **A blank is better than a guess** — a QSO logged while TCI is
    disconnected records no radio at all, rather than inheriting whichever
    radio was connected last. Existing QSOs are left untouched.

- **The window title and About box now show the version**, and any build that
  is not an official release is marked `-dev` (e.g. `ShackLog — G0JKN —
  0.5.0-dev`). An installed copy and a freshly built one are otherwise
  indistinguishable on screen, which has cost real debugging time — a feature
  was once tested against a months-old installed binary and appeared broken.

### Changed
- The version is now taken from the build system in one place instead of being
  typed into a source file, where it had previously drifted several releases
  behind without anyone noticing.

## [0.4.1] - 2026-07-30

### Added
- **The logbook now protects itself.** A ham's log is the one file in the
  shack that cannot be remade, so ShackLog now treats it that way:
  - **Verified backups** — a compacted snapshot (`VACUUM INTO`, safe against a
    live database, unlike a file copy) written automatically at most weekly and
    **before every schema migration**, each one verified by reopening it and
    checking it before it counts. The newest five automatic and three
    pre-migration snapshots are kept in a `backups/` folder beside the log.
  - **Integrity check on open** — a fast page check every time, the full check
    only if that complains.
  - **Quarantine and restore** — a logbook that fails its integrity check has
    its damaged files moved aside (never deleted) and the newest verified
    backup restored in their place, with a dialog telling you exactly what
    happened and which QSOs might be missing. With no backup available,
    ShackLog keeps logging on the damaged file rather than locking you out
    mid-contest — but says so loudly.

### Fixed
- **Automatic backups could never have run**: several `PRAGMA` statements
  return a row, so the settings query in `open()` stayed active for the whole
  function and `VACUUM INTO` refused to run behind it ("SQL statements in
  progress"). Found by the new durability tests before any release shipped.

### Added (also new since 0.4.0)
- **Grid Map** (Maps → Grid Map) — a Maidenhead grid tracker: equirectangular
  world with the AA–RR field lattice, every 4-character square worked painted
  at its true location (dim green worked, bright green confirmed — LoTW or
  QSL card, the same rule the Awards panel uses), band/mode filters, hover
  details, live repaint as QSOs are logged. The continent backdrop is
  deliberately coarse hand-laid geometry in the Section Map spirit.
  Clicking a worked square filters the main log to it (via the ordinary
  filter box, so clearing works the usual way); clicking again clears.

### Fixed
- LoTW dialog window title rendered a literal `&&`.

## [0.4.0] - 2026-07-30

### Added
- **LoTW sign & upload + confirmations** (Tools → LoTW Upload) — exports the
  QSOs that have never been uploaded (or a chosen date range) and hands them
  to ARRL TrustedQSL (`tqsl`) for signing and upload; on success they are
  marked `LOTW_QSL_SENT=Y` with the upload date. tqsl is auto-detected and
  the certificate never leaves it. A second panel fetches your LoTW
  confirmations (website login, not the certificate passphrase) and applies
  them to the log as `LOTW_QSL_RCVD=Y`, which the Awards panel counts as
  confirmed. Brand-new LoTW users get a guided setup banner instead of an
  error when tqsl isn't installed yet.
  Schema v3 adds `LOTW_QSLSDATE`/`LOTW_QSLRDATE` (both round-trip through
  ADIF export/import). Older ShackLog builds cannot open a migrated log —
  update every machine that shares one.

### Fixed
- The startup operator chooser could open hidden behind other windows,
  making launches look broken (and once left an old installed copy driving
  the session unnoticed). It now stays on top and takes focus.
- **APRS Activity window** (Tools → APRS Activity) — connects to AetherSDR's
  KISS-over-TCP TNC (default `127.0.0.1:8001`), decodes the off-air AX.25/APRS
  traffic, and shows a live roster of heard stations with great-circle
  distance/bearing from `MY_GRIDSQUARE`, time-since-heard, APRS symbol, and a ✓
  against any call already in the log. Stale stations age out (default 1 h).
  A message row sends APRS text back out through AetherSDR. The decoder
  (`AprsDecode`) is a clean-room KISS/AX.25/APRS implementation with 23 unit
  tests (build with `-DSHACKLOG_TESTS=ON`); the socket client
  (`AprsKissClient`) auto-reconnects like the TCI client.
- **Server: live ARRL Field Day score** — `GET /api/score` returns a JSON
  breakdown (QSO points × power multiplier + bonus), classifying phone/CW/
  digital per FD rules; power multiplier and bonus are query params.
- **Server: N3FJP network mirror** — `N3fjpClient` connects to a remote N3FJP
  server and logs its QSOs into the local database.

### Changed
- **Unified ADIF parsing.** The server's WSJT-X UDP receiver used its own copy
  of the ADIF field parser; it now uses the shared `AdifReader` (same parser as
  File → Import ADIF). As a side benefit, WSJT-X ingest now gets band-from-freq
  derivation, the MODE:USB/LSB → SSB+SUBMODE fold, and QSL/LoTW/eQSL field
  handling it previously lacked. Verified end-to-end with a live FT8 datagram.

## [0.3.2] — 2026-06-12

### Added
- **Section map** (Maps menu) — a native, N3FJP-style ARRL/RAC section map.

## [0.3.1] — 2026-06-12

### Fixed
- Callsign-lookup XML parsing: QRZ/HamQTH responses were consumed whole by
  `readElementText()` on a container element, so the session id never parsed
  and login always "failed". Replaced with a leaf-text token walk.
- DX cluster duplicate-login ping-pong: two clients on one call-SSID kicked
  each other in a ~1 s reconnect storm. Reconnect backoff now only resets
  after sustained uptime, kicks are detected and surfaced to the operator,
  and a kicked client backs off to 30 s.

## [0.3.0] — 2026-06-12

### Added
- **Callsign lookup chain** — three-tier autofill of empty QSO fields at save:
  worked-before → offline cty.dat prefix resolver → online (QRZ / HamQTH /
  callook.info). Bundled `cty.dat` as a Qt resource; new Settings → Lookup tab.

## [0.2.0] — 2026-06-10

### Added
- **ADIF file import** (File → Import ADIF) — whole-file, single-transaction,
  deduplicated import via a shared byte-oriented ADIF reader. Proven on a real
  16k+ record HRD export.
- **Multi-operator logs** — one SQLite database per callsign, with a startup
  operator chooser and live *Switch Operator/Log*.
- **Awards panel** (Tools → Awards) — DXCC / WAS / WAC / WAZ / grids, worked vs
  confirmed, with chase lists.
- **"How far?"** button — opens a PSK Reporter map filtered to your callsign
  and current band.
- **Desktop WSJT-X ingest** — logs WSJT-X "Secondary UDP" QSOs straight into
  the open log (solo-operating mode).
- **Server (Field Day infrastructure)** — headless companion exposing an HTTP
  API (`/api/qsos`) and an N3FJP-compatible TCP endpoint, writing into the
  shared logbook with schema versioning, an audit trail, and soft-delete;
  ingests WSJT-X Secondary-UDP spots.

### Changed
- Cross-platform verified on Windows, Linux, and macOS. Build fixed on Qt 6.4
  (`QWebSocket::errorOccurred` is Qt 6.5+).

## [0.1.2] — 2026-05-08

### Added
- Initial release: SQLite-backed logbook, TCI WebSocket auto-fill of freq /
  band / mode, quick QSO entry with live duplicate check, filterable QSO
  table, full-fidelity QSO editor, ADIF 3.1.4 and Cabrillo 3.0 export, and a
  cross-platform GitHub Actions release workflow.

[Unreleased]: https://github.com/nigelfenton/shacklog/compare/v0.3.2...HEAD
[0.3.2]: https://github.com/nigelfenton/shacklog/releases/tag/v0.3.2
[0.3.1]: https://github.com/nigelfenton/shacklog/releases/tag/v0.3.1
[0.3.0]: https://github.com/nigelfenton/shacklog/releases/tag/v0.3.0
[0.2.0]: https://github.com/nigelfenton/shacklog/releases/tag/v0.2.0
[0.1.2]: https://github.com/nigelfenton/shacklog/releases/tag/v0.1.2
