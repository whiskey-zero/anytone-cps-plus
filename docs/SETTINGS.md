# Settings persistence

Anytone CPS Plus stores user preferences in an INI file managed by
`desktop/src/user_settings.cpp`:

| Platform | Location |
|---|---|
| Windows | `C:\Users\<user>\anytone-cps\settings.ini` |
| Linux / macOS | `/home/<user>/anytone-cps/settings.ini` |

Radio backups are written to the `backups` subfolder of that same user directory
(`C:\Users\<user>\anytone-cps\backups` on Windows), never next to the executable. This keeps them
writable for per-user or `Program Files` installs and preserves them across upgrades and uninstalls.

`UserSettings::load()` runs when the main window is created; `UserSettings::save()` writes the
whole file. File dialogs start in the directory remembered by `UserSettings::dialogDir()` (the
last file folder, else the folder of the last codeplug, else Documents). Browsing to or fetching
a catalog source also updates that directory.

### Radio read/write (`[user]`)

| Key | Widget | Default |
|---|---|---|
| `rwoption` | Digital Contact List / Other Data checkboxes in the read/write options dialog | `1` (Other Data only) |
| `verify_after_write` | Verify after write | `false` |

Read-back verification is opt-in: the extra serial session after a write can hang on some cables.
When enabled, only the sections that were written are read back and compared. The pre-write backup
from **Read From Radio** is always used, regardless of this setting.

## Options remembered for the new dialogs

### Bulk edit (`[bulk_edit]`)

| Key | Widget | Default |
|---|---|---|
| `object_type` | Object type combo (`currentData`) | `0` (Channels) |
| `operation` | Operation combo (`currentData`) | `0` (Add prefix) |
| `name_filter` | Name filter text | empty (all objects) |
| `value` | Value text | empty |
| `replacement` | Replacement text (find/replace) | empty |

Selections are restored only if the saved data value is still present in the combo box. When the
restored object type does not support the saved operation, the dialog falls back to the first
valid operation for that type.

### Catalog import (`[catalog_import]`)

| Key | Widget | Default |
|---|---|---|
| `tg_path` | Talkgroup file | empty |
| `tg_url` | Talkgroup fetch URL | `https://api.brandmeister.network/v2/talkgroup/` |
| `tg_format` | Talkgroup format combo | `auto` |
| `users_path` | RadioID users CSV file | empty |
| `users_url` | Users fetch URL | `https://radioid.net/static/user.csv` |
| `import_contacts` | Import users as digital contacts | `false` |
| `contacts_last_updated` | Timestamp of the last one-click contact update (shown in the menu tooltip) | empty |
| `repeater_path` | Repeater file | empty |
| `repeater_url` | Repeater fetch URL | `https://radioid.net/static/rptrs.json` |
| `repeater_format` | Repeater format combo | `auto` |
| `swap_repeater` | Repeater CSV RX/TX perspective checkbox | `true` |
| `channel_name_template` | Channel name template | `{name} S{slot}` |
| `slot_mode` | Slot mapping combo (`currentData`) | `0` (both slots) |
| `color_code` | Color code text | `1` |
| `rx_frequency` | TG channel RX frequency (MHz) | empty |
| `tx_frequency` | TG channel TX frequency (MHz) | empty (simplex) |
| `zone_name` | Zone name | `Imported TGs` |
| `create_channels` | Create channels checkbox | `true` |
| `create_zone` | Create / update zone checkbox | `true` |
| `location_lat` | Last detected/entered latitude for nearby repeaters | `0` |
| `location_lng` | Last detected/entered longitude for nearby repeaters | `0` |
| `location_label` | City/region label shown for the detected location | empty |
| `nearby_radius_miles` | Radius combo in the nearby dialog (`25` or `50`) | `25` |
| `map_url` | RadioID coordinate map URL | `https://radioid.net/static/map.json` |
| `nearby_last_updated` | Timestamp of the last nearby import (shown in the menu tooltip) | empty |

Local source paths are restored only when the file still exists on disk; a stale path is shown as
empty so a missing file cannot block the dialog. URLs and all generation options are always
restored. Options are saved when the dialog closes, whether via **Apply** or **Cancel**.

## Verification and reset

`build\tests\settings-test.exe` seeds distinctive values, saves, reloads, compares every field,
and then restores the original `settings.ini` byte-for-byte. It therefore never changes the
user's configuration.

To reset just the new options, close the GUI and remove the `[bulk_edit]` and/or
`[catalog_import]` sections from `settings.ini`. Deleting the whole file also resets the serial
port, theme, radio model and last codeplug path, so prefer editing the two sections when possible.
