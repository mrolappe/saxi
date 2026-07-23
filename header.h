/* header.h -- parse the 28-byte GEMDOS executable header (HANDOFF.md sec 3-4) */
#ifndef HEADER_H
#define HEADER_H

#include "saxi.h"

/* Parses buf[0..len) into *h. Always fills *h (zeroed first) even on
 * error paths, so callers can still report whatever was recoverable.
 * Returns 0 if the 28-byte header itself could be read; nonzero if the
 * file is shorter than 28 bytes (h->header_too_short is also set in that
 * case -- caller maps to exit 3, per HANDOFF.md sec 7/9).
 * Bad magic and oversized segment claims are NOT function-return errors:
 * they are reported via h->bad_magic / h->corrupt so the caller (main.c)
 * decides the exit code -- parsing only fills structs. */
int parse_header(const unsigned char *buf, size_t len, saxi_header_t *h);

#endif /* HEADER_H */
