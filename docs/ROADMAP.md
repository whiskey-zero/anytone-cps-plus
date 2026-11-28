# Roadmap — Anytone CPS Plus (D878UV II / FW 4.00)

Base: `xbenkozx/anytone-cps` (MIT), with extensive real-hardware fixes. Everything below is
additive; the existing USB read/write and `.atd` model stay untouched unless a test proves a need.

## Phase 0 — Baseline

- [x] Install Qt 6.12.0 MinGW / CMake / Ninja and Qt SerialPort — see `SETUP.md`.
- [x] Build the full GUI and all headless tools with Ninja.
- [x] Verify `codeplug-diff --self-test` passes.
- [x] Read the user's radio over USB; save `.atd` and boot/BK1/BK2 `.bin` dumps under
      `fixtures/baseline/` using `backup-tool backup COM10 fixtures/baseline usb`.
- [x] Verify `xml-roundtrip-test` passes on the real radio `.atd`.
- [x] Save an official-CPS codeplug and its CSV exports under `fixtures/baseline/`.
- [x] Make one controlled change in the official CPS; save `fixtures/modified/official-cps.rdt`.
- [x] Validate the diff engine with a one-change `.atd` pair: deleting the `Custom` zone
      produces exactly one reported difference:
      `Codeplug/ZoneList/Zone[50]` removed.
- [ ] Export All from the modified official-CPS codeplug into `fixtures/modified/csv/` so the
      official golden pair is complete.

Acceptance: a known-good golden pair exists for every later test.

## Phase 1 — Backups, diff, and write safety

- [x] Generic `.atd` XML diff engine + headless CLI (`codeplug-diff`, with `--self-test`).
- [x] Backup manager: dated `.atd` + boot/BK1/BK2 `.bin` snapshots with SHA-256 sidecars
      (`backup-tool backup|verify|roundtrip`).
- [x] Fixed D878UV II USB detection: bootloader reports `ID878UV`, normalized to `ID878UV2`.
- [x] Fixed DTR/RTS handling so the programming cable responds reliably on Windows.
- [x] Fixed `HotkeyKey.call_obj` XML load (`toUInt()`), so `0xffffffff` round-trips exactly.
- [x] Automatic backup before every radio write; abort the write if the backup fails.
- [x] Mandatory read-back verification after write (compares serialized codeplug XML).
- [x] GUI: "Compare codeplugs…" dialog showing field-level changes with checkboxes and
      selected-change export.
- [ ] Retention policy for old backups.

Acceptance: two codeplugs differing in one channel produce exactly one field change; a failed
backup prevents a write.

## Phase 2 — Validation and bulk edit

- [x] Rule engine (`codeplug_validator`, with `--self-test` in `validate-tool`): duplicate
      names/IDs, frequency and TX-offset range, 0-based DMR slot, talkgroup references,
      dangling zone/scan-list channel references, capacity limits, empty required fields.
      Severity is `Error` / `Warning` / `Info`; the real radio backup reports 0 errors and
      0 warnings (only informational duplicate-name / duplicate-DMR-id notes).
- [x] GUI "Validate codeplug…" action and mandatory pre-write validation report. Errors
      abort the write before the backup step; warnings/notes can be acknowledged.
- [x] GUI "Bulk edit…" dialog: prefix / suffix / find-and-replace on names, plus channel
      color code, timeslot, TX power and talkgroup call type, with a name filter and preview.
- [x] Bulk edits are transactional: XML snapshot, apply, re-validate, automatic rollback on
      error. A full multi-step undo stack is still out of scope.
- [ ] "Fix automatically" actions for unambiguous validation errors.
- [ ] Regenerate-channel-names and apply-template bulk operations.

Acceptance: the modified fixture set produces the expected warnings; no rule silently mutates data.

## Phase 3 — JSON / CSV interchange

- [x] Documented JSON schema (`docs/JSON_SCHEMA.md`) for channels, zones, talkgroups, scan
      lists and roaming channels.
- [x] JSON export preserves identity (`id` fields): `json-tool export` → `import` → `export`
      produces byte-identical JSON on the real radio backup.
- [x] JSON import chooses insert vs update by `id` and never touches unrelated `.atd` sections.
- [x] GUI "Export JSON…" / "Import JSON…" with pre-apply validation and rollback.
- [x] CSV export implemented (the upstream `save()`/`exportList()` were empty stubs):
      official-style headers for channels, zones, scan lists, talkgroups, contacts, radio IDs
      and roaming channels, plus an `.LST` index usable by Tools → Import → Import List.
- [x] Fixed CSV import bug: "PTT Prohibit" was written into `reverse` instead of
      `ptt_prohibit`.
- [ ] Full lossless CSV round-trip for settings sections (JSON remains the lossless format).

Acceptance: export → import → export produces byte-identical JSON; CSV files import without
error. Achieved; CSV remains intentionally lossy for settings not represented in the official
CPS CSV format.

## Phase 4 — Talkgroup / channel import

- [x] BrandMeister talkgroup directory: local JSON/CSV files or optional live fetch, plus a
      headless `catalog-import-tool fetch` command.
- [x] RadioID.net DMR user database import as digital contacts
      (`https://radioid.net/static/user.csv`).
- [x] Repeater import from RadioID.net JSON (`https://radioid.net/static/rptrs.json`) and CSV,
      with repeater↔radio TX/RX perspective translation and CTCSS tone mapping.
- [x] Generate digital channels/zones from selected talkgroups with configurable name template,
      slot mapping (both / slot 1 / slot 2), color code and RX/TX frequency.
- [x] GUI preview with per-row checkboxes; apply is validated and rolled back on error.
- [x] Fixed upstream `Memory::init()` not allocating the fixed digital-contact array.

Acceptance: importing a curated TG list creates the expected channels and zone members with no
duplicate IDs; a second import updates in place. Verified: first import adds 2 talkgroups +
4 channels + 1 zone; the identical second import produces **no differences**. See
`docs/CATALOG_IMPORT.md`.

## Phase 5 — Polish

- [x] Settings persistence for new dialogs. Bulk-edit and catalog-import options are saved in
      `settings.ini` and restored on startup; stale local file paths are ignored.
      See `docs/SETTINGS.md`. Verified by `settings-test --self-test` (no real configuration is
      modified by that test).
- [x] Documentation and screenshots: `docs/GUI_GUIDE.md` with captured dialog images under
      `docs/screenshots/`, plus `docs/SETTINGS.md`, `docs/CATALOG_IMPORT.md` and an updated README.
- [ ] Optional: emulator-based regression harness for every write path (deferred by user choice;
      no emulator work in this phase).
