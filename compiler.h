/* compiler.h -- compiler/linker heuristic (HANDOFF.md sec 7 "-c",
 * REFERENZ.md sec 4). Reads only the already-parsed header and symbol
 * table; produces a guess with a confidence level and its supporting
 * evidence. The heuristic is deliberately conservative: it commits to a
 * high-confidence answer only on documented, unambiguous markers and
 * otherwise reports a low-confidence family guess or "unknown". */
#ifndef COMPILER_H
#define COMPILER_H

#include "saxi.h"

/* Fills *out (zeroed first) from h and the parsed symbol table. symtab may
 * be NULL (symbols not parsed / unavailable), in which case the heuristic
 * runs on the header alone. Always returns 0 -- there is no error path; a
 * lack of evidence is reported as SAXI_CONF_NONE, matching the "parsing
 * only fills structs" convention of the other modules. */
int parse_compiler(const saxi_header_t *h, const saxi_symtab_t *symtab,
                   saxi_compiler_t *out);

#endif /* COMPILER_H */
