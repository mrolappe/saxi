# saxi — Implementation Plan & Progress

Phase breakdown derived from `HANDOFF.md §9`, with the minimum model required
per phase. Update the Status column as phases complete. This file exists
because plan output is not auto-persisted across sessions — keep it current.

## Phases

| # | Scope | Min. model | Why that model | Status |
|---|-------|-----------|----------------|--------|
| 1 | Grundgerüst: `stfile.c` (load, BE-reader, bounds checks), `header.c`, PRGFLAGS decode, option parser — runnable minimal program | Sonnet 5 | Precise spec (§3–4), mechanical parsing | ✅ Done |
| 2 | `reloc.c` (§6) + `symbols.c` (§5): reloc-table decode; symbol-table format detection (DRI vs GST-extended) + listing | Sonnet 5 | Exact algorithms given, careful bounds-checked parsing, no open design | ✅ Done |
| 3 | `report.c`: text + JSON output; move all formatting out of `main.c` | Sonnet 5 | Mechanical formatting against filled structs | ✅ Done |
| 4 | `compiler.c`: compiler/linker heuristic (§ REFERENZ §4–5) | Opus 4.8 | "Unreliable part" — fingerprint judgment across compiler landscape, needs research | ⬜ Not started |
| 5 | Disassembler **seam only** — provide a clean `#ifdef WITH_DISASM` hook for a later Musashi `m68kdasm` binding; do **not** integrate the disassembler now (§2, §8) | Sonnet 5 | Decision is already made (seam, no integration); only the mechanical `#ifdef` hook remains | ⬜ Not started |

## Constraints (from HANDOFF §2, §7, §8)
- Strict C89; use `u8/u16/u32` shim + `BE16/BE32` from `stfile.h`, no direct `<stdint.h>`.
- No global state. Parser = buffer + length in, error code out, fills a struct.
- Every buffer access bounds-checked — must never crash on truncated/corrupt files (top priority).
- Parsing strictly separated from output.

## Progress log
- 2026-07-23 — Phase 1 complete (`stfile`, `header`, `main`, PRGFLAGS, option parser, `test_saxi.c`, built `saxi` binary).
- 2026-07-23 — Phase 2 started: Sonnet 5 subagent implementing `reloc.c` + `symbols.c`, wiring `-s`/`-r`, extending tests.
- 2026-07-23 — Phase 2 complete. New: `reloc.{c,h}`, `symbols.{c,h}`. Changed: `saxi.h` (structs `saxi_reloc_t`/`saxi_symbol_t`/`saxi_symtab_t`, `SAXI_SYMFMT_*`), `main.c` (`-s`/`-r` wired + interim printers pending report.c), `test_saxi.c` (reloc/symbol self-checks incl. truncation & GST continuation), `Makefile`. Verified independently: clean C89 build (`-Wall -Wextra -pedantic`, 0 warnings), all tests pass, no crash on `truncated.prg`. **Next: phase 3 (`report.c`, Sonnet 5) — move all formatting out of `main.c`, add JSON, replace the interim printers.**
- 2026-07-23 — Phase 3 complete. New: `report.{c,h}` (text + JSON formatters, `report_json_escape` for string escaping). Changed: `main.c` (now control-only: option parse -> load -> parse -> `report_text`/`report_json`; interim printers and `mint_prot_name` removed; `-j` wired as a real flag), `test_saxi.c` (JSON-escaping self-check via `tmpfile()`), `Makefile` (`report.c` added to both build targets). Multi-file `-j`: one independent JSON object per file, printed back-to-back (NDJSON-style stream, not a wrapping array) -- documented in `report.h`. JSON always carries a `status` object (`header_too_short`/`bad_magic`/`corrupt`) alongside the flag-selected aspects, since those diagnostics previously only went to stderr text and a machine consumer needs them in-band. Verified independently: clean C89 build (0 warnings), all tests pass (incl. new escaping check), no crash on `truncated.prg` (exit 3), `-j` and `-j -s -r` both validated with `python3 -m json.tool`. One bug caught and fixed during verification: trailing comma in JSON when `reloc.applicable == false`. **Next: phase 4 (`compiler.c`, Opus 4.8) — compiler/linker heuristic.**
