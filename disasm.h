/* disasm.h -- disassembler seam (HANDOFF.md sec 2, 7, 8). Always
 * compilable in both builds. The real implementation (WITH_DISASM only,
 * see disasm.c) will bind Musashi's m68kdasm.c (REFERENZ.md sec 3) to
 * decode the TEXT segment; today it is a bounds-checked placeholder walk.
 * Default build: this header only exposes SAXI_HAVE_DISASM, so callers
 * (main.c/report.c) can tell "-d isn't available here" without needing an
 * #ifdef of their own. */
#ifndef DISASM_H
#define DISASM_H

#include <stdio.h>
#include "saxi.h"

#ifdef WITH_DISASM
#define SAXI_HAVE_DISASM 1
#else
#define SAXI_HAVE_DISASM 0
#endif

#ifdef WITH_DISASM
/* Walks the TEXT segment (file offset 28, h->tsize bytes, clamped to what
 * `len` actually contains) and prints one line per instruction slot: the
 * TEXT-relative offset and the raw big-endian opcode word, via the
 * existing bounds-checked be16_at() -- never reads past len, even if tsize
 * lies or the file is truncated mid-segment.
 *
 * SEAM: this is a placeholder walk, not a decoder. The real implementation
 * binds Musashi's m68kdasm.c (MIT, C89, single-file -- REFERENZ.md sec 3):
 * each iteration would call its disassemble-one-instruction entry point on
 * buf+28+off and advance by the returned instruction length instead of a
 * fixed 2 bytes. */
void disasm_text(FILE *out, const unsigned char *buf, size_t len,
                  const saxi_header_t *h);
#endif /* WITH_DISASM */

#endif /* DISASM_H */
