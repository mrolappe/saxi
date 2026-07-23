/* header.c -- see header.h. All multi-byte reads go through stfile.h's
 * bounds-checked accessors; nothing here touches raw bytes directly. */
#include "header.h"
#include "stfile.h"
#include <string.h>

#define HDR_SIZE 28

int parse_header(const unsigned char *buf, size_t len, saxi_header_t *h)
{
    size_t rem; /* ponytail: assumes size_t is at least 32 bits, true on
                   every realistic host; widen the comparison further if
                   this ever targets a 16-bit size_t platform. */

    memset(h, 0, sizeof(*h));
    h->filesize = len;

    if (len < HDR_SIZE) {
        h->header_too_short = 1;
        return 1;
    }

    /* fields are contiguous and end exactly at offset 28, so none of
     * these accessor calls can fail once len >= HDR_SIZE -- but we still
     * go through the bounds-checked accessors, per the "single choke
     * point" rule, rather than assuming it. */
    be16_at(buf, len, 0x00, &h->magic);
    be32_at(buf, len, 0x02, &h->tsize);
    be32_at(buf, len, 0x06, &h->dsize);
    be32_at(buf, len, 0x0A, &h->bsize);
    be32_at(buf, len, 0x0E, &h->ssize);
    be32_at(buf, len, 0x12, &h->reserved);
    be32_at(buf, len, 0x16, &h->prgflags);
    be16_at(buf, len, 0x1A, &h->absflag);

    h->bad_magic = (h->magic != 0x601A);
    h->reserved_nonzero = (h->reserved != 0);

    /* Consistency check 28+tsize+dsize+ssize <= filesize, done via
     * stepwise subtraction from the actual remaining byte count so a
     * hostile tsize/dsize/ssize (each up to 0xFFFFFFFF) can never wrap
     * the comparison -- we only subtract once we know it's safe. */
    rem = len - HDR_SIZE; /* len >= HDR_SIZE here, so this can't underflow */
    if ((size_t) h->tsize > rem) {
        h->corrupt = 1;
    } else {
        rem -= (size_t) h->tsize;
        if ((size_t) h->dsize > rem) {
            h->corrupt = 1;
        } else {
            rem -= (size_t) h->dsize;
            if ((size_t) h->ssize > rem) {
                h->corrupt = 1;
            } else {
                rem -= (size_t) h->ssize;
            }
        }
    }
    h->trailing_bytes = h->corrupt ? 0 : rem;

    /* PRGFLAGS decode (HANDOFF.md sec 4) */
    h->prg_fastload     = (h->prgflags & 0x01) != 0;
    h->prg_ttram_load   = (h->prgflags & 0x02) != 0;
    h->prg_malloc_ttram = (h->prgflags & 0x04) != 0;
    h->prg_mint_prot    = (h->prgflags >> 4) & 0x0F;
    h->prg_unknown      = h->prgflags & ~PRGFLAGS_KNOWN_MASK;

    return 0;
}
