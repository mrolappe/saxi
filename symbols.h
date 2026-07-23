/* symbols.h -- symbol table format detection + listing (HANDOFF.md sec 5) */
#ifndef SYMBOLS_H
#define SYMBOLS_H

#include "saxi.h"

/* Parses the symbol table starting right after TEXT+DATA (28+tsize+dsize
 * per HANDOFF sec 3). Reads only through buf[0..len); a table the header
 * claims but the file doesn't fully contain is parsed as far as it goes,
 * flagged via out->truncated, never read past len. Fills *out (zeroed
 * first). Always returns 0; malformed data is reported via the struct,
 * not a nonzero return, matching header.c's "parsing only fills structs"
 * convention.
 */
int parse_symbols(const unsigned char *buf, size_t len,
                   const saxi_header_t *h, saxi_symtab_t *out);

/* Frees out->symbols and zeroes the struct. Safe on an already-freed or
 * zeroed struct. */
void free_symbols(saxi_symtab_t *out);

#endif /* SYMBOLS_H */
