# Test fixtures

Do **not** commit personal DMR IDs, contact databases, or full radio dumps to a public repository.

## Current status

A real read-only USB backup has already been captured with:

```
build\tests\backup-tool.exe backup COM10 fixtures\baseline usb
```

It produced a timestamped `backup-…usb.atd`, a `.sha256` sidecar, and
`backup-…usb-boot.bin`, `backup-…usb-bk1.bin`, `backup-…usb-bk2.bin`.
`xml-roundtrip-test`, `backup-tool roundtrip`, and `backup-tool verify` all pass on it.

Also present now:

- `baseline/official-cps.rdt` and `baseline/csv/` — official CPS save + Export All.
- `modified/official-cps.rdt` — official CPS save after one controlled change.
- `modified/radio-read.atd` — synthetic `.atd` golden pair: same as the USB backup but with
  the `Custom` zone removed, mirroring the visible `.rdt` change.

`codeplug-diff baseline/backup-…-usb.atd modified/radio-read.atd` reports exactly one
difference (`Codeplug/ZoneList/Zone[50]` removed), so the diff engine is validated.

Still needed for the complete official golden pair: `Export All` CSVs from the modified
`.rdt` into `modified/csv/`. Those let us compare the official CSV change against the
equivalent `.atd` change.

Put files here before phase 1 verification:

```
fixtures/
  baseline/
    radio-read.atd          # .atd saved by this CPS after reading the radio
    radio-read.bin          # raw full read-back image
    official-cps.atd        # codeplug saved by the stock Anytone CPS
    channels.csv            # official CPS CSV exports
    zones.csv
    talkgroups.csv
    contacts.csv
  modified/
    radio-read.atd          # same radio after one controlled change in the official CPS
    radio-read.bin
    channels.csv
```

## Golden-pair procedure

1. Read the radio with the **official CPS** and save the codeplug + all CSV exports to `baseline/`.
2. Make one small change in the official CPS (for example, rename one channel or change one RX frequency).
3. Save again to `modified/`.
4. Read the same radio with this CPS (unmodified upstream) and save to `baseline/radio-read.atd`
   and `baseline/radio-read.bin`.
5. Run `xml-roundtrip-test` on both `.atd` files.

`codeplug-diff baseline/official-cps.atd modified/official-cps.atd` should then report exactly the
change you made. That is the golden pair used to validate the diff engine and, later, the bulk
edit and import features.
