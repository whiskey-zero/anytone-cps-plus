# Talkgroup / repeater / contact import (Phase 4)

Implemented by `desktop/src/catalog_import.cpp` and exposed in the GUI as
**Tools → Import talkgroups / repeaters…**. All sources are local files; fetching is an explicit
opt-in button, so the CPS never requires network access to open or write a codeplug.

For the common case of finding local repeaters, **Tools → Download nearby repeaters…** downloads
RadioID's public coordinate map, filters it to 25 or 50 miles around your approximate IP location,
and imports the result as digital channels. See [Nearby repeaters](#nearby-repeaters) below.

For the common case of keeping a small set of contact names current,
**Tools → Refresh contact names** does the whole job in one step. It downloads `users_url` and
refreshes names **only** for DMR IDs that are already in the codeplug's digital contact list, plus
IDs/callsigns listed in `%USERPROFILE%\anytone-cps\contact_ids.txt` (one per line, `#` comments).
Users outside that set are ignored — the whole RadioID database is never added as contacts. The
result is validated with automatic rollback on error, and the CSV is cached as
`%USERPROFILE%\anytone-cps\radioid_users.csv` so the advanced dialog can reuse it.

Use the advanced dialog when you actually want to bulk-import a list. Its **Contacts** section still
imports every row of a selected RadioID CSV as a digital contact.

## Sources

| Source | Default URL | Parser |
|---|---|---|
| BrandMeister talkgroups | `https://api.brandmeister.network/v2/talkgroup/` | JSON object `{ "1": "Local", ... }` |
| Talkgroup CSV | local file | headers `DMR ID` / `TG ID` / `Radio ID`, `Name`, `Call Type`, `Callsign` |
| RadioID users | `https://radioid.net/static/user.csv` | `RADIO_ID,CALLSIGN,FIRST_NAME,LAST_NAME,CITY,STATE,COUNTRY` |
| RadioID repeaters | `https://radioid.net/static/rptrs.json` | `rptrs[]` with `frequency`, `offset`, `color_code`, `ts_linked` |
| RadioID repeater map | `https://radioid.net/static/map.json` | `markers[]`, same fields plus string `lat` / `lng` |
| Repeater CSV | local file | `Callsign`, `RX Frequency`, `TX Frequency` (or `Offset`), `Color Code`, `CTCSS`, `City`, `State` |

The JSON parser accepts either `rptrs[]` or `markers[]` and stores coordinates when present.
In the advanced dialog, fetched data is saved to a local file first, then parsed from that file.
Nothing is applied until **Refresh preview** has been pressed and the Apply button is clicked.

## Nearby repeaters

`NearbyRepeaters::currentLocation()` uses the saved coordinates if present; otherwise it asks
`https://ipapi.co/json/` for an approximate city-level location and falls back to
`https://ipinfo.io/json`. The result is cached in settings, and the dialog always allows manual
latitude/longitude edits. IP geolocation is approximate — verify the coordinates before importing.

`NearbyRepeaters::find()` downloads `map_url` (`map.json`, ~6.6 MB), parses `markers[]`, computes
great-circle distances, keeps entries inside the selected radius, and sorts nearest first. This is a
local filter, so **50 miles works without a paid RadioID subscription or API token** and is not
limited to the 25 results of RadioID's "nearby" preview. Records without coordinates are skipped,
as are frequencies outside 136–174 / 400–470 MHz; those cannot be written to the supported radios.

The import uses the same `CatalogImport::apply()` path as the advanced dialog, with a
**Nearby Repeaters** zone, both time slots, validation and automatic rollback. It also enables the
optional `create_scanlist` / `scanlist_name` import settings, creating scan lists with the same
members as the zone and assigning those channels to them. Each scan-list record holds 50 channels,
so larger imports create **Nearby Repeaters 2**, **Nearby Repeaters 3**, etc. Re-running it skips
channels that already exist and clears stale numbered lists. The map download is cached as
`%USERPROFILE%\anytone-cps\radioid_map.json` and set as the advanced dialog's repeater source.

## Identity and merge rules

- Talkgroups are keyed by **DMR ID**. An existing ID is updated in name/call type; a new ID is
  placed in the first free talkgroup slot.
- RadioID user rows become **digital contacts only** (keyed by radio ID) — they never create
  talkgroups or channels, even when a TG channel frequency is configured.
- Generated channels are keyed by `name | RX frequency | talkgroup slot`. Re-running the same
  import skips existing channels instead of duplicating them.
- Repeater CSV frequencies are assumed to describe the repeater: its TX (output) is the radio's
  RX. Uncheck “CSV frequencies describe the repeater” if the file is already radio-centric.
  RadioID JSON `offset` is added to the repeater output to obtain the radio TX frequency.
- All generated channels are D-Digital; color code and slot mapping come from the options.
- The target zone is reused by name, or created in the first free zone slot.
- Apply snapshots the whole codeplug, validates the result, and restores the snapshot if any
  validation error appears.

## Channel name template

`{name}` (TG name or repeater callsign), `{id}` (DMR ID), `{slot}` (1 or 2), `{callsign}`,
`{location}`. The default is `{name} S{slot}`.

## Headless CLI

```
catalog-import-tool --self-test
catalog-import-tool fetch <url> <outfile>
catalog-import-tool <base.atd> <out.atd> \
    --tg <file> [--tg-format auto|bm|csv|radioid] \
    [--repeater <file> [--repeater-format auto|json|csv]] \
    [--contacts] [--rx MHZ] [--tx MHZ] [--template T] [--slots both|1|2] \
    [--cc 0..15] [--zone NAME] [--no-channels] [--no-zone] [--no-update] [--no-swap]
```

The tool loads the `.atd` into the shared in-memory model, prints the predicted plan, applies it,
validates the result, and only then writes the output file. A failed validation produces no
output.

## Verified behaviour

- Self-test covers all parsers, repeater perspective translation, channel/zone generation and
  second-import idempotency.
- Against the real radio baseline, importing two curated TGs produced 2 talkgroups, 4 channels
  and 1 zone; re-running the import produced **no differences** under `codeplug-diff`.
- Digital-contact import produced exactly the two expected contacts and passed validation and XML
  round-trip.
