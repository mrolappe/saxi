/* report.h -- output formatting: text and JSON (HANDOFF.md sec 7-8).
 * Parsing and output are strictly separated: everything here only reads
 * already-filled structs and writes to a FILE*. No parsing, no globals. */
#ifndef REPORT_H
#define REPORT_H

#include <stdio.h>
#include "saxi.h"

/* Which aspects to report, and the filled structs to report from. Pointers
 * for a section not selected (opt_* == 0) may be NULL -- report_text/
 * report_json only dereference a pointer when its opt_* flag is set. */
typedef struct {
    const char *path;
    const saxi_header_t *h;   /* always required, never NULL */
    const saxi_symtab_t *symtab; /* required iff opt_s */
    const saxi_reloc_t *reloc;   /* required iff opt_r */
    const saxi_compiler_t *compiler; /* required iff opt_c */
    int opt_H, opt_f, opt_S, opt_s, opt_r, opt_c;
#ifdef WITH_DISASM
    int opt_d;               /* disasm is opt-in only, never in default-all */
    const unsigned char *buf; /* raw file bytes, for disasm_text (sec 8) */
    size_t len;
#endif
} report_data_t;

/* Human-readable text output (default mode). */
void report_text(FILE *out, const report_data_t *d);

/* Single well-formed JSON object for this one file. Multiple files are
 * reported by calling this once per file -- see main.c: the overall
 * stream is a sequence of independent JSON values (NDJSON-style), not one
 * wrapping array, so nothing needs to be buffered up front. */
void report_json(FILE *out, const report_data_t *d);

/* Writes s to out as a JSON string literal (with the enclosing quotes),
 * escaping '"', '\\' and control characters (\n \t etc, else \uXXXX).
 * Exposed (not static) so test_saxi.c can exercise it directly. */
void report_json_escape(FILE *out, const char *s);

#endif /* REPORT_H */
