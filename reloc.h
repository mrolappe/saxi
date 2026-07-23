/* reloc.h -- decode the relocation table (HANDOFF.md sec 6) */
#ifndef RELOC_H
#define RELOC_H

#include "saxi.h"

/* Only meaningful if h->absflag == 0 (otherwise r->applicable is left 0
 * and nothing else in *r is populated). Reads only through buf[0..len);
 * never touches memory past len regardless of what tsize/dsize/ssize
 * claim. Fills *r (zeroed first). Always returns 0 -- truncated/corrupt
 * data is reported via the struct fields, not a nonzero return, matching
 * header.c's "parsing only fills structs" convention.
 */
int parse_reloc(const unsigned char *buf, size_t len,
                 const saxi_header_t *h, saxi_reloc_t *r);

#endif /* RELOC_H */
