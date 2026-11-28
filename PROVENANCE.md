# Provenance and contamination log

This file records the copyright-provenance review triggered by the discovery that earlier upstream
work cited `qdmr`. It is engineering risk documentation, not legal advice.

## Source licenses reviewed

| Source | License | Relevance |
| --- | --- | --- |
| `xbenkozx/anytone-cps` (fork parent) | MIT | Original source of this project. Its pre-change code is the clean source for reverted items. |
| `hmatuschek/qdmr` | GPLv3 | Audited only. No code from it remains in the current tree. |
| `sergev/dmrconfig` | BSD-3-Clause | Audited as an independent factual cross-check. No code from it was copied into this tree. |
| `dmr-tools/codeplugs` | No license file in the reviewed snapshot | Codeplug structure XML used only as factual layout evidence, not as source code. |

`dmrconfig` being BSD-3-Clause means it is **not** a copyleft problem. If its code were copied, its
notice requirement would still apply; no dmrconfig code was copied here.

## Findings and actions

| Item | Evidence | Action taken | Residual risk |
| --- | --- | --- | --- |
| D878UVII default boot channel offsets | Upstream commit `553b12b` changed `0xd7..0xdb` to `0xca..0xce` and explicitly said "per qdmr". `qdmr` master uses `0xca..0xce` for **D868UV**, but overrides **D878UVII** to `0xd7..0xdb`. The D878UVII v4.00 codeplug XML also places the boot fields at `0xd7..0xdb`. | Restored the original MIT-project `0xd7..0xdb` mapping in `anytone-lib/src/memory/optional_settings.cpp`; removed the qdmr comment; added byte assertions to `tests/poweron_display_test.cpp`. | Removed from this repository's current tree and history. Upstream commit `553b12b` still exists in `xbenkozx/anytone-cps`. |
| Prefabricated SMS reader/writer | Upstream commit `c647ede` ("Reimplement prefabricated SMS read/write in qdmr's format") added `PrefabSmsBytemap`, the bytemap/index/contiguous-id reader, and a disabled but qdmr-derived writer. qdmr defines the same `0x01640800` bytemap, `0x01640000` index and 99-character limit. | Reverted the reader to the pre-`c647ede` linked-list traversal from this MIT project; removed `PrefabSmsBytemap`; replaced the disabled writer with a neutral no-op; reverted the feature table to read-only. | Removed from this repository's current tree and history. Upstream commit `c647ede` still exists in `xbenkozx/anytone-cps`. |
| Changelog qdmr attribution | `CHANGELOG.md` line 367 said the SMS layout was "used by qdmr". | Neutralized the changelog wording. The evidence is retained in this file instead. | Removed from this repository's history; the wording remains in upstream release notes. |

## Contamination log

- `553b12b` — D878UVII startup offsets changed from AI/qdmr memory, not from a D878UVII capture.
  Removed from the current tree and from this repository's history.
- `c647ede` — prefabricated SMS layout ported from qdmr by AI-assisted work. Removed from the
  current tree and from this repository's history.
- `0099e33` — imported the above into this repository's earlier published history. Removed by a
  clean-root rewrite on 2026-11-27; it is no longer reachable from this repository.
- All AI-generated code from the upstream history is treated as unreviewed provenance until backed
  by an independent capture, specification or this project's own pre-existing code. The two entries
  above are the confirmed qdmr-linked items; this is not yet a whole-tree similarity proof.

## Open work before any proprietary release

1. History strategy: completed. The published history was replaced with a clean root commit; no
   qdmr-derived code remains in this repository's history. Fork attribution remains in `readme.md`
   and `LICENSE`.
2. Capture a stock-CPS-written SMS list from a real radio before ever re-enabling SMS writes.
3. Finish a whole-tree similarity scan against qdmr and dmrconfig; this review targeted the flagged
   references and adjacent code.
4. Keep this log with the distribution so downstream recipients can see what was reviewed.
