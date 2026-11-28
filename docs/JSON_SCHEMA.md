# JSON interchange schema (v1)

`json-tool export <codeplug.atd> <out.json>` produces a document with this shape:

```json
{
  "schema": "anytone-cps-plus/1",
  "model": "ID878UV2",
  "firmware": "V101",
  "channels":         [ { "id": 0, "name": "CALL 2m", "rx_frequency": 14652000, "...": "..." } ],
  "zones":            [ { "id": 0, "name": "HS", "channel_list": "0|1", "...": "..." } ],
  "talkgroups":       [ { "id": 0, "dmr_id": 1, "name": "TG 1 Local", "...": "..." } ],
  "scanlists":        [ { "id": 0, "name": "FRS GMRS", "channel_list": "2|3", "...": "..." } ],
  "roaming_channels": [ { "id": 0, "rx_frequency": 44000000, "name": "Roam Channel 1" } ]
}
```

Each array element is a flat object. Keys are the attribute names used in the `.atd` XML.
Values are JSON numbers when the attribute is an integer, strings otherwise. The five arrays
above are the only sections touched by import; all other `.atd` sections are preserved
byte-for-byte.

## Identity and merge rules

- `id` is the stable identity. Re-exporting an imported codeplug produces an identical JSON
  document (verified on the real radio backup).
- `json-tool import <base.atd> <in.json> <out.atd>` merges by `id`:
  - an existing item with the same `id` is **updated** in place,
  - a new `id` is **appended**,
  - items present in the base but absent from the JSON are **left unchanged**,
  - sections other than the five listed above are **left unchanged**.

## GUI

**Tools → Export JSON…** writes the current in-memory codeplug to JSON.
**Tools → Import JSON…** merges a JSON file into the current codeplug, validates the result,
and rolls back if validation reports an error.

## CSV

Tools → Export → Export All writes official-style `Channel.CSV`, `Zone.CSV`, `ScanList.CSV`,
`TalkGroups.CSV`, `DigitalContactList.CSV`, `RadioIDList.CSV`, `RoamingChannel.CSV` and an
`anytone-cps-plus.LST` index. These files are compatible with the existing CSV importer, but
the official CSV format does not carry every settings field; JSON is the lossless interchange
format.
