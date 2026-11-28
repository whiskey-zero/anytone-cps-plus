# Changelog

Changes of the `mabalew/anytone-cps` fork since `0.0.1` (alpha 9, 2026-02-02). Entries say what was
verified and how; the long description of the July work is in [readme.md](readme.md).

**Version numbers.** A new feature visible to the user raises the minor number and resets the patch
number; every fix raises the patch number. Documentation, tests and developer tools do not change
the version. The versions between `0.0.2` and `0.10.3` were assigned afterwards from the commit
history (one version per change, in the order the changes were made) and were never released under
these numbers: `0.0.1` is the last released version and `0.11.0` is the next one. The current
version is stored in the file `VERSION`; the build checks that the first heading below matches it,
and the About window shows the version and this changelog.

## [0.15.4] - 2026-11-27

### Added
- `PROVENANCE.md` records the qdmr/dmrconfig provenance review, the contamination log and the
  clean-root history rewrite that removed the old qdmr-derived commits from this repository.

### Fixed
- The D878UVII default boot channel was read and written at D868UV offsets (`0x2500000+0xca..0xce`).
  It is back at the D878UVII offsets (`0xd7..0xdb`), matching the codeplug structure used by this
  project and the original upstream implementation. `poweron-display-test` now asserts those bytes.
- The prefabricated-SMS reader was reverted to this project's own linked-list index traversal and the
  disabled writer no longer contains an unused qdmr-derived implementation. No SMS data is written
  by an "Other Data" write.

## [0.15.3] - 2026-11-26

### Added
- `offset-symmetry-test` is a headless auditor for decode/encode offset mismatches. It decodes a
  synthetic radio image, encodes it, decodes that image again, and requires the two encoded images
  to be byte-identical. It is wired into `build.ps1` alongside the existing regression tests.

### Fixed
- Tone 2 settings were encoded at the wrong offsets for auto reset time and side tone, and the
  encode/decode item buffers were swapped on write. Encoded names are now written as padded ASCII
  instead of being hex-decoded from the name text.
- Hidden-zone bits were lost for zones that were absent from the enabled-zone set list. The hide
  bitmap is now decoded for every zone.
- Roaming-zone channel lists were appended to on every read instead of replaced, which could retain
  stale members. D890UV AM zones had no encoder and wrote an empty block; their member lists,
  A-channel indices and scan bitmaps are now encoded at the offsets the decoder reads.

## [0.15.2] - 2026-11-23

### Added
- The nearby-repeater import now creates **Nearby Repeaters** scan lists with the same channels as
  the generated zone and assigns each imported channel to one, so the new repeaters can be scanned
  without manual setup. Hardware scan lists hold 50 channels, so large imports create numbered
  lists (`Nearby Repeaters 2`, …) instead of dropping channels. Validation and rollback cover them
  as well. Added coverage in `nearby-repeaters-test`.

## [0.15.1] - 2026-11-23

### Fixed
- The D878UV II encoder wrote **Volume Bar** to `0x2501400+0x47`, but the radio stores it at
  `0x2500000+0x47`. A read-modify-write cycle therefore cleared the setting and made the volume
  display disappear. The encoder now writes the same block the decoder reads. Added
  `optional-offsets-test` to guard the round trip on D878UV II and D890UV.

## [0.15.0] - 2026-11-23

### Added
- **Tools → Download nearby repeaters…** finds DMR repeaters within 25 or 50 miles of an
  approximate IP-derived location and imports them as digital channels in a `Nearby Repeaters` zone.
  Coordinates are editable, the location and radius are remembered, and the result is validated
  with automatic rollback. RadioID's public `map.json` is filtered locally, so the 50-mile search
  works without a paid subscription/API token and is not capped at 25 preview results. Only
  136–174 / 400–470 MHz repeaters are imported, because other bands would fail validation. New
  settings are documented in `docs/SETTINGS.md`.
- `nearby-repeaters-test` covers great-circle distance, `map.json` markers parsing, 25/50-mile
  filtering, nearest-first ordering and skipping records without coordinates or outside the
  supported bands. Verified against the live map: 31 supported-band repeaters within 25 miles and
  48 within 50 miles of Kansas City; a headless import of three real nearby repeaters produced six
  channels plus the zone and passed validation.

## [0.14.1] - 2026-11-22

### Fixed
- The D878UV II encoder wrote the Power-on Password Char at `0x2500600+0x10`, overwriting the first
  eight bytes of Power-on Display line 2. With an empty password this made the second line blank on
  the radio even though it was stored in the codeplug. The password now goes at `0x20`, matching the
  decoder and the D890UV encoder. Added `poweron-display-test` to guard both lines.

## [0.14.0] - 2026-11-22

### Added
- **Tools → Refresh contact names** downloads the RadioID user database and refreshes names only
  for DMR IDs already in the codeplug's digital contact list or listed in
  `%USERPROFILE%\anytone-cps\contact_ids.txt`. Other users are ignored, so the radio is not filled
  with tens of thousands of private-call entries. Validation runs with automatic rollback on error,
  the CSV is cached for the advanced import dialog, and the menu tooltip shows the last successful
  refresh.

### Fixed
- The **Import talkgroups, contacts and repeaters** dialog is now 820x620 with a scroll area for the
  source/option forms; **Refresh preview**, the preview table and the buttons stay visible without
  resizing the window.
- Catalog import slot allocation rebuilt the entire slot vector (up to 500,000 entries) for every
  inserted talkgroup, contact, channel or zone. It now advances a cursor over reserved slots.
  Verified: importing the live 17 MB RadioID user CSV (50,000 contacts) into the baseline codeplug
  completes in ~2 s instead of stalling for minutes.

## [0.13.0] - 2026-11-22

### Added
- A per-user Windows installer: `build-installer.ps1` compiles `installer/AnytoneCPSPlus.iss` with
  Inno Setup 6 into `dist\AnytoneCPSPlus-<version>-setup.exe`. It installs under
  `%LOCALAPPDATA%\Programs\Anytone CPS Plus`, needs no administrator rights, adds Start Menu and
  optional desktop shortcuts, and registers a proper uninstaller. Silent install is supported with
  `/VERYSILENT /NORESTART`. Verified: silent install, installed GUI launch with an empty PATH,
  re-install/upgrade, Start Menu shortcuts, and uninstall (files, shortcuts and registry key removed).
- The installer and portable package now write backups to `%USERPROFILE%\anytone-cps\backups`
  instead of a folder next to the executable.

## [0.12.5] - 2026-11-22

### Fixed
- The **Optional Settings** dialog (opened from the left-side tree) was designed at 999x692 and,
  on scaled/smaller displays, its OK and Cancel buttons were pushed below the visible screen.
  It now clamps its initial geometry to the available screen area, has a lower enforced minimum
  size so the clamp takes effect, and has a resize grip. Verified at runtime: the dialog fits the
  screen (1498x984 within a 1920x1008 working area) with both buttons visible.

## [0.12.4] - 2026-11-22

### Fixed
- The read/write options dialog was made taller to fit the new verification checkbox, which cut the
  OK and Cancel buttons off on smaller screens and prevented a write from being started. The dialog
  is now compact (240x160), has a resize grip, a smaller minimum size and a shorter checkbox label.
  Verified by checking the generated UI at runtime.

## [0.12.3] - 2026-11-22

### Changed
- Post-write read-back verification is now opt-in via **Verify after write**
  in the read/write options dialog (`user/verify_after_write`, default `false`). The extra serial
  session after a write could leave the app busy with no dialog on the user's cable.
- When verification is enabled, only the sections that were written are read back. Previously the
  verifier always read the full digital contact list even if contacts were not part of the write.

### Fixed
- A write no longer appears to complete with no result dialog: the optional verification no longer
  blocks the **Write Complete** message unless the user enables it.

## [0.12.2] - 2026-11-21

### Changed
- The pre-write backup is now captured when **Read From Radio** succeeds, from the data already
  fetched, instead of performing a second full radio read at write time. This removes the extra
  programming session that made the radio consistently disconnect during the backup step.
  Validation and hashed read-back verification are unchanged and still block a write on failure.
- A write now requires a successful Read From Radio first; the resulting `.atd` + `.sha256` backup
  in the `backups` folder is reused without being regenerated. If that file is missing, it is
  recreated from the saved snapshot without touching the radio.

### Added
- `backup-tool snapshot <backup.atd> <dir> [label]` writes a `.atd` + `.sha256` backup from an
  existing codeplug without accessing the radio.

### Fixed
- The backup no longer reads digital contacts and boot/BK1/BK2 images during the write flow, which
  is what caused the cable to drop on the user's radio.

## [0.12.1] - 2026-11-21

### Fixed
- **Pre-write backup could fail with "radio stopped responding"** even though Read From Radio
  worked. The backup retried only the port open, not the whole PROGRAM/read session, so one
  dropped 16-byte read aborted the write. Backups and read-back verification now repeat the
  complete session up to five times, matching the GUI read path, and include the image reads in
  that retry. Verified with three consecutive real radio backups and a read-back verify: all
  produced SHA-256 `8e8e74c6a38227917cc20b69560e63f7fd0f65dbdf275bcb69fe15678d1c4126`.

## [0.12.0] - 2026-11-21

### Added
- **Anytone CPS Plus** tools under `Tool ->`: Compare codeplugs…, Validate codeplug…, Bulk edit…,
  Export/Import JSON… and Import talkgroups / repeaters…. Every dialog is preview-based and
  transactional: a whole-codeplug snapshot is taken, the result is validated, and the snapshot is
  restored if validation fails.
- Field-level `.atd` diff engine with a headless `codeplug-diff` CLI and selected-change export.
- Backup manager with dated `.atd` plus boot/BK1/BK2 `.bin` snapshots and SHA-256 sidecars
  (`backup-tool backup|verify|roundtrip`). Every GUI write now takes a mandatory backup and ends
  with a hashed read-back comparison; a failed backup or validation aborts the write.
- Validation rule engine with Error / Warning / Info severities (`validate-tool`). The reference
  radio backup reports 0 errors and 0 warnings.
- Lossless JSON export/import keyed by object `id` (`json-tool`, `docs/JSON_SCHEMA.md`).
- Official-style CSV export (`csv-export-tool`) with an `.LST` index; the upstream `save()` /
  `exportList()` stubs are now implemented.
- Catalog import from BrandMeister talkgroups, RadioID.net users / repeaters and local CSV files,
  with opt-in live fetch, per-row checkboxes, name templates and slot / color code / zone options
  (`catalog-import-tool`, `docs/CATALOG_IMPORT.md`).
- Settings persistence for the Bulk edit and Catalog import dialogs (`docs/SETTINGS.md`), an
  illustrated GUI guide (`docs/GUI_GUIDE.md`) and a reproducible portable release (`package.ps1`).

### Changed
- Raw USB identification `ID878UV` / `V101` is normalized internally to `ID878UV2` / `V101`.
- DTR and RTS are held low while the programming port is open; the cable only responded reliably
  on Windows with this change.
- CSV is documented as intentionally lossy for settings absent from the official CSV format; JSON
  remains the lossless interchange format.

### Fixed
- `Memory::init()` never allocated the fixed digital-contact array, so loading or importing
  digital contacts failed. Contacts are now allocated during initialization.
- CSV import wrote "PTT Prohibit" into `reverse` instead of `ptt_prohibit`.
- `HotkeyKey.call_obj` XML load used `toInt()` on `0xffffffff`; it now uses `toUInt()` and
  round-trips exactly.

### Tools
- Headless CLIs `codeplug-diff`, `validate-tool`, `json-tool`, `csv-export-tool`,
  `catalog-import-tool` and `settings-test`; all self-tests pass on the reference baseline.
  No real radio write was performed during development.

## [0.11.0] - 2026-11-15

### Added
- File dialogs remember the last folder (stored in `settings.ini`, key `user/last_dir`). The
  Open / Save codeplug dialogs start in the folder of the last codeplug; CSV / LST import and
  export, image and `.bin` dialogs start in the last folder used. Save As also proposes the name
  of the current codeplug.
- The About window shows this changelog.

### Changed
- The version is written in one place, the file `VERSION`. CMake reads it, the application shows
  it, and the build fails if the first heading of this file differs. The separate "Build" number
  of the About window is gone: it belonged to the old numbering scheme.

### Fixed
- **Tool -> Satellite on the AT-D878UVII** looked like a successful write but wrote nothing: the
  satellite data area (`0x4A80000`) is only written for the D890UV. The write button is now
  disabled with a note on the D878UVII, and a request for it reports an error instead of success.

## [0.10.3] - 2026-11-14

### Fixed
- **Settings lost when reopening an `.atd` file.** `save()` wrote them, but `load()` looked for
  other attribute names or types, so the values silently came back as defaults:
  - APRS `to_call` and `sending_text` (the loader searched for `"to_call "` / `"sending_text "`
    with a trailing space, XML parsers drop it);
  - APRS fixed position 2-8 N/S and E/W flags (names with a stray `;` in the loader);
  - APRS fixed position latitude/longitude (written as decimal, read with `toInt()`, so always 0;
    now written with 8 decimals);
  - all 32 APRS receive filters (the filter index was taken from the wrong XML element, so every
    filter was loaded into filter 0);
  - optional settings `long_key_time` (guarded by an attribute name that is never written) and
    `am_fm_function`;
  - 5Tone `self_id`, `ptt_bot_encode_id`, `ptt_eot_encode_id`.

  Files saved by earlier versions already contain these values, so they load correctly now. The
  new `xml-roundtrip-test` (random radio image -> memory -> `.atd` -> memory -> radio image) found
  them; on the D878UVII the bytes lost through the file went from 416 to 32. Still open: 32 bytes
  of 2Tone data on the D878UVII and about 1870 bytes on the D890UV.

## [0.10.2] - 2026-11-14

### Fixed
- **Radio hung on the talk group list** (see [Incident 2026-11-14](#incident-2026-11-14-radio-hangs-in-the-talk-group-list)):
  the talk group index table at `0x2600000` ended with a terminator that started mid-block, so the
  radio counted 704 entries for 698 talk groups and froze on the invalid ones. The entries are now
  padded to a whole 16 byte block with valid indexes and followed by an aligned all-`0xff` block.
  `list-order-test` checks the table and fails without the fix.

## [0.10.1] - 2026-11-14

### Fixed
- Digital contact read cut off fields of records longer than one 0x80 byte buffer (long UTF-8
  names). The reader keeps a 2 KB margin and does not loop forever when a read returns nothing.

### Tools
- `contacts-tool` (dry / write / verify the contact database), `serial-peek` (read-only radio
  probe) and `tools/fix_atd.py` (example script that edits an `.atd` codeplug).
- The 116 540-contact database was written to an AT-D878UVII and read back block by block
  (449 697 blocks, 0 differences); reading it back through the application code gives identical
  content.

## [0.10.0] - 2026-11-14

### Added
- Edit dialog for the Receive Group Call List (double-click a row; name plus up to 64 talk groups).

## [0.9.3] - 2026-11-14

### Fixed
- Opening a file merged the receive group lists into memory instead of replacing them, so groups
  missing from the file kept data read from the radio earlier.

## [0.9.2] - 2026-11-14

### Fixed
- The new splitter did not expand in both directions and stretched the toolbar vertically.

## [0.9.1] - 2026-11-14

### Changed
- The unimplemented *Friends List* menu entry is hidden.

## [0.9.0] - 2026-11-14

### Added
- The menu tree and the table are in a splitter: the menu width can be dragged (the reorder bar of
  0.8.0 forced a minimum width and squeezed the menu).

## [0.8.1] - 2026-11-14

### Fixed
- The digital emergency channel was read as one byte instead of two.
- Encoding the optional settings changed the in-memory priority zone A/B values.
- `readTalkgroupData` ignored the bank layout used by `writeTalkgroupData`.

## [0.8.0] - 2026-11-14

### Added
- Sort by any column and move entries to top / up / down / bottom in the Channel, Zone, Roaming
  Channel, Contact/Talk Group and Analog Address Book lists, with *Apply Sort Order* and
  automatic remapping of all references (zones, scan lists, receive groups, roaming zones, channel
  contacts). VFO A/B keep their slots.
- `list-order-test` (build with `-DANYTONE_BUILD_TESTS=ON`): about 2.2 million checks per codeplug,
  0 failures, on a codeplug read from the radio, on generated codeplugs and on a synthetic one. The
  GUI parts have no automated tests; they were checked by hand by the author.

## [0.7.18] - 2026-11-13

### Fixed
- D878UVII channel transmit contact index: the index is a little-endian `uint32` at record
  offset `0x14` (it was read as two big-endian bytes at `0x13`, which is only correct for
  indexes below 256). Verified by decoding and re-encoding 555 channel records read from the
  radio (identical bytes). The D890UV layout is unchanged and unverified.

## [0.7.17] - 2026-07-13

### Fixed
- Bluetooth options for the D890UV used those of the D878 (community fix by @Serphentas).

## [0.7.16] - 2026-07-13

### Fixed
- Headers of the zone channel dialog (community fix by @Serphentas).

## [0.7.15] - 2026-07-13

### Fixed
- The Save, Exit and About menu actions did nothing (community fix by @Serphentas).

## [0.7.14] - 2026-07-13

### Fixed
- Retry logic for the satellite (Keplerian) data download (community fix by @Serphentas).

## [0.7.13] - 2026-07-13

### Fixed
- Copying a channel actually cut it (community fix by @Serphentas).

## [0.7.12] - 2026-07-13

### Fixed
- Segfault when editing a channel: child attributes of a channel were not initialised (community fix by @Serphentas).

## [0.7.11] - 2026-07-11

### Fixed
- Prefabricated SMS write stays disabled until a reference from the stock CPS is available: the
  radio still did not show the written templates.

## [0.7.10] - 2026-07-11

### Fixed
- The default power-on channel was written at the wrong offset (D878UVII).

## [0.7.9] - 2026-07-11

### Fixed
- Master ID (and the elements that follow it) did not load from a saved file.

## [0.7.8] - 2026-07-11

### Changed
- Prefabricated SMS read/write was reimplemented with a byte map, index and contiguous ids.
  The write was disabled again in 0.7.11.

## [0.7.7] - 2026-07-11

### Fixed
- Prefabricated SMS write stays disabled (format incomplete).

## [0.7.6] - 2026-07-11

### Fixed
- Prefabricated SMS write disabled: the format written was not the one the radio uses.

## [0.7.5] - 2026-07-11

### Fixed
- Writing no SMS no longer wipes the SMS already in the radio.

## [0.7.4] - 2026-07-11

### Fixed
- Prefabricated SMS write was a no-op (it iterated an empty list); the feature table in the readme
  was cut to the entries tested on a radio.

## [0.7.3] - 2026-07-11

### Fixed
- The APRS settings dialog had no save path at all; a full `save()` (about 90 fields) was added.

## [0.7.2] - 2026-07-11

### Fixed
- Several settings dialogs never wrote their edits back on OK: Master ID, Hotkey, AES code, analog
  address book, GPS roaming and AM zone.

## [0.7.1] - 2026-07-11

### Fixed
- The Down button in the Zone, AM Zone, Scan List and Roaming Zone member editors never moved the
  top entry.

## [0.7.0] - 2026-07-11

### Added
- Re-importing a repeater list updates the existing channels in place (matched by channel or
  roaming channel name) instead of adding duplicates.

## [0.6.0] - 2026-07-11

### Added
- Roaming channels and roaming zones are generated from imported DMR repeaters (CC1, slot 1, in
  zones of 64).

## [0.5.0] - 2026-07-10

### Added
- Import of DMR repeaters from przemienniki.net lists (12.5 kHz bandwidth).

## [0.4.0] - 2026-07-10

### Added
- Import of repeater lists from przemienniki.net as analog channels.

## [0.3.2] - 2026-07-10

### Fixed
- The channel CSV import ignored the Color Code and Slot columns.

## [0.3.1] - 2026-07-10

### Fixed
- Zones with unlinked members showed empty rows; they now show the names and log the member
  channels that could not be found.

## [0.3.0] - 2026-07-10

### Added
- Channel and zone CSV import in the import dialog.

## [0.2.4] - 2026-07-10

### Fixed
- The talk group index table at `0x2600000`, from which the radio builds its talk group list, was
  not written, so the radio showed only the first talk group.

## [0.2.3] - 2026-07-10

### Fixed
- Mid-session write failures left the radio stuck in "PC WRITE".

## [0.2.2] - 2026-07-10

### Fixed
- Retry after a failed write started a read, which wiped a fresh import; the table views crashed on
  values read from the radio that were out of range.

## [0.2.1] - 2026-07-10

### Fixed
- Crashes when reading a codeplug with erased or invalid data.

## [0.2.0] - 2026-07-09

### Added
- Talk group CSV import in the import dialog.

## [0.1.0] - 2026-07-09

### Added
- Digital contact CSV files without a header line can be imported.

## [0.0.6] - 2026-07-09

### Changed
- The CSV import logs how many rows were parsed and skipped.

## [0.0.5] - 2026-07-09

### Fixed
- Silent failures of the serial session and the connection retry.

## [0.0.4] - 2026-07-09

### Fixed
- Segfault when reading the digital contacts from the radio.

## [0.0.3] - 2026-07-09

### Fixed
- Crash and silent failures when writing the digital contacts.

## [0.0.2] - 2026-07-02

### Fixed
- The build failed against Qt older than 6.9.

## [0.0.1] - 2026-02-02

Release `v0.0.1-alpha9` of the upstream project (Build 9), the baseline of this changelog.

---

Commits that only change documentation (readme) do not appear in this list.

## Incident 2026-11-14: radio hangs in the talk group list

**Symptom.** After writing a codeplug with 698 talk groups to an AT-D878UVII (V101) the radio's
talk group list showed `n/704`. Pressing Up on the first entry to jump to the end froze the
radio; scrolling down one by one froze it at 699/704. The freeze survived the power switch
(the screen stayed on the list); only removing the battery helped. The last two visible entries
were the same talk group.

**Cause.** A read-only dump of the radio showed that the index table at `0x2600000` itself was
right (698 entries, indexes 0-697, no duplicates), and so were the bitmap, the order table at
`0x4800000` and the records. The end of the table was not. The writer appended 16 bytes of
`0xff` after the entries, but 698 entries are 2792 bytes, so the terminator started 8 bytes into
a 16 byte block, and `writeMemory` padded the tail with 8 zero bytes. The radio reads the table in
aligned 16 byte blocks until it meets an all-`0xff` block and counts every word before it: 2816
bytes / 4 = 704. Entries 699-702 were `0xffffffff` and 703-704 were zero, and the list froze on
the invalid indexes. The defect was introduced together with the index table in July 2026. By the same
arithmetic a codeplug with 686 talk groups would have made the radio count 692 entries; that
was not observed and no hang was reported at the time.

**Fix.** The entries are padded to a whole 16 byte block with valid indexes (the last one
repeated, so up to three repeated entries may appear at the end of the list), then the table is
ended with an aligned all-`0xff` block. Confirmed on the radio: after a normal write of "Other
Data" the list is correct and no longer freezes.

**Recovery for affected radios.** Write the codeplug again with the fixed version and only
"Other Data" selected. The digital contact database does not have to be rewritten.

**How it was found.** The radio could not be read while frozen (it did not enumerate on USB);
after a battery pull the table, the bitmap, the order table and the last records were read with
`serial-peek` and the counts compared with the file.

**Not changed, to be investigated.** The talk group bitmap is padded with zero bytes up to
`0x4f0` bytes, which marks slots 10008-10111 as in use (104 phantom entries). It did not cause
this freeze and was left as it is.
