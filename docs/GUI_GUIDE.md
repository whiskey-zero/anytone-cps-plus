# GUI guide — Anytone CPS Plus

This guide covers the tools added on top of the upstream CPS. Load a codeplug first (or read one
from the radio) so the Tools actions have data to work on.

![Tools menu](screenshots/tools-menu.png)

All dialogs are non-destructive until **Apply** is pressed. Bulk edit, JSON import and catalog
import snapshot the current codeplug, apply changes in memory, re-run validation, and restore the
snapshot if the result would be invalid.

## Compare codeplugs…

Select a second `.atd` file to see field-level differences. Each row has a checkbox; the export
button writes only the selected changes. This is the quickest way to confirm what a tool changed,
and is used in the acceptance checks after every import.

## Validate codeplug…

Runs the rule engine and reports `Error`, `Warning` and `Info` rows. Errors abort a radio write
before the backup step. Duplicate channel names and duplicate talkgroup DMR IDs are informational
because they are valid in the real baseline. The full rule list is in `codeplug_validator.cpp`.

## Bulk edit…

![Bulk edit dialog](screenshots/bulk-edit.png)

Choose an object type (channels, talkgroups, zones, scan lists, roaming channels), then an
operation. Name operations are prefix, suffix and case-insensitive find/replace. Channels also
support color code, time slot and TX power; talkgroups support call type. The name filter limits
which objects are affected. The preview table shows the before/after value for every row, and the
summary counts the pending changes. Object type, operation, filter and values are remembered
between sessions (see [SETTINGS.md](SETTINGS.md)).

Note: DMR time slot 1 is stored as index `0`, slot 2 as index `1`; the dialog shows 1/2 and
converts internally.

## Export JSON… / Import JSON…

JSON is the lossless interchange format: it preserves every field and the numeric `id` of each
object. Import merges by `id` — existing ids are updated, new ids appended, and unrelated `.atd`
sections are left untouched. The schema and merge rules are in [JSON_SCHEMA.md](JSON_SCHEMA.md).

Tools → Export → Export All writes official-style CSV files (it was an empty stub upstream). CSV
is intentionally lossy for settings that the official format does not represent; use JSON when an
exact round-trip matters.

## Download nearby repeaters…

**Tools → Download nearby repeaters…** finds repeaters around you and adds them as digital channels.

1. On open, the dialog uses your saved coordinates or makes an approximate IP-based lookup
   (`ipapi.co`, with `ipinfo.io` as fallback). **Detect my location** forces a fresh lookup; you can
   also edit latitude/longitude manually. The detected city is only a label, so check the coordinates.
2. Choose **25 miles** or **50 miles**, then press **Find repeaters**. The app downloads RadioID's
   public `map.json` and filters it locally — no paid API key or 25-result preview cap is involved.
   Results are sorted nearest first and show distance and color code. Only frequencies the radio can
   tune (136–174 / 400–470 MHz) are listed.
3. Press **Import into codeplug**. It creates D-Digital channels for both slots, a
   **Nearby Repeaters** zone and matching **Nearby Repeaters** scan lists containing the same
   channels. Scan lists hold 50 channels each, so a large import may create
   **Nearby Repeaters 2**, **Nearby Repeaters 3**, and so on. Each imported channel is assigned to
   its scan list. The result is validated and rolls back automatically on error. Re-importing
   skips channels that already exist.

The location and last chosen radius are remembered. The downloaded map is cached as
`%USERPROFILE%\anytone-cps\radioid_map.json` and offered to the advanced dialog as its repeater
source. See [CATALOG_IMPORT.md](CATALOG_IMPORT.md) for details.

## Refresh contact names

**Tools → Refresh contact names** downloads the RadioID user database and updates the names of the
DMR IDs you already use, without filling the codeplug with thousands of contacts. It refreshes the
digital contacts already in the codeplug plus any IDs or callsigns in
`%USERPROFILE%\anytone-cps\contact_ids.txt` (one per line, `#` starts a comment). Everything else in
the download is ignored. The result is validated, with automatic rollback on error, and the menu
tooltip shows when it last succeeded.

Use this after adding the people you talk to (Digital Contact List) or listing their IDs/callsigns
in `contact_ids.txt`. The dialog below is for bulk imports, talkgroups and repeaters.

## Import talkgroups / repeaters…

![Catalog import dialog](screenshots/catalog-import.png)

1. Pick a local file or paste a URL and press **Fetch**. Supported sources are BrandMeister TG
   JSON, talkgroup CSV, RadioID users CSV, RadioID repeater JSON and repeater CSV. Fetching is
   opt-in; the CPS never needs network access to open or write a codeplug.
2. Select the source format (Auto detect works for the standard formats).
3. Set the generation options: channel name template, slots, color code, talkgroup channel RX/TX
   frequency and zone name. Leave TG RX frequency empty to create talkgroups without channels.
4. Press **Refresh preview**. Every row gets a checkbox — uncheck anything you do not want. The
   summary predicts how many talkgroups, contacts, channels and zone members will be created.
5. Press **Apply**. RadioID user rows become digital contacts only; talkgroups are keyed by DMR ID,
   generated channels by name/frequency/talkgroup slot. Re-running the same import skips existing
   channels instead of duplicating them.

Details, merge rules and the headless CLI are in [CATALOG_IMPORT.md](CATALOG_IMPORT.md). All dialog
options are remembered between sessions (see [SETTINGS.md](SETTINGS.md)).

## Radio write safety

1. **Read From Radio** first. When the read succeeds, the CPS immediately saves the radio's
   codeplug as a timestamped `.atd` plus `.sha256` in `%USERPROFILE%\anytone-cps\backups`.
   This happens before any edits, and requires no extra serial session.
2. Edit the codeplug, then **Write To Radio**. Validation runs first (errors abort). The write uses
   the backup from step 1 — it does **not** re-read the radio — and refuses to proceed if no
   successful Read From Radio has produced a backup.
3. After writing, the CPS shows a **Write Complete** box with the backup location. Read-back
   verification is optional: enable **Verify after write** in the read/write
   options dialog if you want a hashed comparison. It is off by default because the extra read can
   hang on some cables; when enabled, only the sections that were written are read back.

A validation error or a missing backup stops the write before it starts. If verification is enabled,
a mismatch is reported in the **Write Complete** box. These changes remove the extra programming
sessions that made some cables drop the connection. No real radio write is performed by the headless
tools; they only read or operate on local `.atd` files.
