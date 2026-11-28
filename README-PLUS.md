# Anytone CPS Plus

This folder is a working fork of `xbenkozx/anytone-cps` (MIT) extended for the
**AT-D878UV II, firmware 4.00** with: codeplug diff, backups and write safety,
validation and bulk edit, JSON/CSV interchange, and talkgroup/channel import.

- `docs/SETUP.md` — toolchain and build instructions (Qt 6.12.0 / MinGW 13.1).
- `docs/ROADMAP.md` — phases, acceptance criteria, and current status.
- `fixtures/README.md` — where to put the radio/CPS sample files.
- `desktop/src/codeplug_diff.cpp` — field-level `.atd` diff engine.
- `tests/codeplug_diff_tool.cpp` — headless diff CLI with `--self-test`.
- `desktop/src/backup_manager.cpp` — pre-write backup and read-back verification.
- `tests/backup_tool.cpp` — `backup`, `verify`, `snapshot`, and `roundtrip` CLI commands.
- `desktop/src/codeplug_validator.cpp` — validation rules with severity.
- `tests/validate_tool.cpp` — headless validator CLI with `--self-test`.
- `desktop/src/ui/bulk_edit_dialog.cpp` — transactional bulk edit dialog.
- `desktop/src/codeplug_json.cpp` — lossless JSON export / id-based merge.
- `tests/codeplug_json_tool.cpp` — `json-tool export|import|--self-test`.
- `desktop/src/csv_export.cpp` — official-style CSV export (the upstream stub is now implemented).
- `tests/csv_export_tool.cpp` — headless CSV export with optional `--roundtrip` check.
- `docs/JSON_SCHEMA.md` — JSON format, identity rules and merge behaviour.
- `docs/GUI_GUIDE.md` — walkthrough of the added Tools actions, with screenshots.
- `docs/SETTINGS.md` — what the dialogs remember and where it is stored.
- `desktop/src/catalog_import.cpp` — talkgroup / contact / repeater catalog engine.
- `tests/catalog_import_tool.cpp` — headless parser, preview and import CLI.
- `docs/CATALOG_IMPORT.md` — catalog sources, merge rules and CLI options.
- `tests/offset_symmetry_test.cpp` — headless decode → encode → decode → encode auditor that
  catches settings decoded from one offset but written to another.

Build and run the first check:

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
```

This configures, builds the GUI and tools, and runs `codeplug-diff --self-test`.
The GUI ends up at `build\desktop\anytone-cps.exe`. See `docs/SETUP.md` for details.

To make a shareable package for coworkers (Windows 10/11, 64-bit; no Qt install required):

```powershell
powershell -ExecutionPolicy Bypass -File .\package.ps1
```

This produces `dist\AnytoneCPS-Plus-<version>-portable.zip` (~41 MB) and the unpacked
`dist\AnytoneCPS-Plus-<version>-portable\` folder. Both contain the GUI, all Qt/MinGW runtime DLLs
and plugins, a launcher, `START_HERE.md`, licensing notices and the GUI docs with screenshots.
The package was verified to launch with no Qt paths in `PATH` and to reach the live talkgroup
endpoint over HTTPS. Keep the ZIP for distribution; `dist/` and `build-release/` are gitignored.

To hand out a proper installer to coworkers (no admin rights needed to install or run):

```powershell
winget install --id JRSoftware.InnoSetup      # one-time build-tool install
powershell -ExecutionPolicy Bypass -File .\build-installer.ps1
```

This builds the portable package if needed, then produces
`dist\AnytoneCPSPlus-<version>-setup.exe`. It installs per-user under
`%LOCALAPPDATA%\Programs\Anytone CPS Plus`, adds Start Menu and optional desktop shortcuts, and
includes an uninstaller. For unattended deployment: `setup.exe /VERYSILENT /NORESTART`.

Read-only radio commands (COM10 in this setup):

```powershell
$env:PATH = 'C:\Qt\6.12.0\mingw_64\bin;' + $env:PATH
build\tests\backup-tool.exe backup COM10 fixtures\baseline usb
build\tests\backup-tool.exe verify COM10 fixtures\baseline\backup-*.atd
build\tests\backup-tool.exe roundtrip fixtures\baseline\backup-*.atd
build\tests\codeplug-diff.exe old.atd new.atd
build\tests\validate-tool.exe --self-test
build\tests\validate-tool.exe fixtures\baseline\backup-*.atd
build\tests\json-tool.exe --self-test
build\tests\json-tool.exe export fixtures\baseline\backup-*.atd codeplug.json
build\tests\csv-export-tool.exe fixtures\baseline\backup-*.atd csv-out
build\tests\catalog-import-tool.exe --self-test
build\tests\catalog-import-tool.exe fetch https://api.brandmeister.network/v2/talkgroup/ bm.json
build\tests\catalog-import-tool.exe fixtures\baseline\backup-*.atd imported.atd --tg bm.json --rx 440 --tx 445 --zone "DMR TG"
build\tests\settings-test.exe
build\tests\offset-symmetry-test.exe 12
```

GUI additions under **Tools**:

- **Compare codeplugs…** — field-level diff with checkboxes and selected-change export.
- **Validate codeplug…** — rule report with severities.
- **Bulk edit…** — previewed name/scalar edits with automatic rollback on validation error.
- **Export JSON… / Import JSON…** — lossless interchange; import validates before applying.
- **Refresh contact names** — one-click RadioID lookup that updates only the DMR IDs already in the
  codeplug (or in `contact_ids.txt`), with validation and automatic rollback.
- **Download nearby repeaters…** — 25 or 50 mile search around your approximate IP location (or
  editable coordinates), with a nearest-first preview and validated import that creates a matching
  zone and scan lists.
- **Import talkgroups / repeaters…** — local CSV/JSON or optional live fetch, per-row preview,
  generated channels/zone, validated apply with rollback.

Bulk edit and catalog import remember their options in `settings.ini` between sessions; see
`docs/SETTINGS.md`. Screenshots and step-by-step instructions are in `docs/GUI_GUIDE.md`.

Tools → Export → Export All now writes CSV files (it was an empty stub upstream). JSON is the
lossless interchange format; the official-style CSVs cover the main lists only.

Every radio write runs validation first (errors abort) and uses the backup captured by the preceding
**Read From Radio**. The backup is written to `%USERPROFILE%\anytone-cps\backups` when the read
succeeds, before any edits, so no second serial session is needed at write time. A write is refused
until a successful Read From Radio has produced a backup. Post-write read-back verification is opt-in (`user/verify_after_write`, default
off) because the extra read can hang some cables; when enabled it compares only the sections that
were written.
