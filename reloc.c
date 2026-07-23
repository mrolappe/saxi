/* reloc.c -- see reloc.h. All multi-byte reads go through stfile.h's
 * bounds-checked accessors, same choke-point discipline as header.c. */
#include "reloc.h"
#include "stfile.h"
#include <string.h>

/* a + b as size_t, overflow-checked (b is a u32, always representable in
 * size_t since size_t is assumed >= 32 bits -- same assumption header.c
 * makes). Returns nonzero if a + b would overflow size_t. */
static int add_off(size_t a, u32 b, size_t *out)
{
    size_t bs = (size_t) b;
    if (bs > (size_t) -1 - a) {
        return 1;
    }
    *out = a + bs;
    return 0;
}

int parse_reloc(const unsigned char *buf, size_t len,
                 const saxi_header_t *h, saxi_reloc_t *r)
{
    size_t off;
    size_t td_size; /* tsize+dsize: valid fixup range is [0, td_size) */
    u32 cur;

    memset(r, 0, sizeof(*r));

    if (h->absflag != 0) {
        return 0; /* absolute program: no relocation table to evaluate */
    }
    r->applicable = 1;

    /* table starts right after the symbol table: 28+tsize+dsize+ssize */
    if (add_off(28, h->tsize, &off) != 0
        || add_off(off, h->dsize, &off) != 0
        || add_off(off, h->ssize, &off) != 0) {
        r->truncated = 1; /* header sizes too large to even locate it */
        return 0;
    }

    if (add_off(0, h->tsize, &td_size) != 0
        || add_off(td_size, h->dsize, &td_size) != 0) {
        td_size = 0; /* unrepresentable: treat nothing as "in range" */
    }

    if (be32_at(buf, len, off, &cur) != 0) {
        /* file ends before even the first LONG -- truncated, not a
         * legitimately-empty table (which would still have that LONG,
         * just holding 0) */
        r->truncated = 1;
        return 0;
    }
    off += 4;
    r->first_offset = cur;

    if (cur == 0) {
        return 0; /* first LONG == 0: no relocations, table ends here */
    }

    r->count = 1;
    r->min_offset = cur;
    r->max_offset = cur;
    if ((cur & 1) != 0 || (size_t) cur >= td_size) {
        r->bad_count++;
    }

    for (;;) {
        unsigned char b;

        if (off >= len) {
            r->truncated = 1; /* stream ran off the end, no 0x00 seen */
            break;
        }
        b = buf[off++];

        if (b == 0x00) {
            break; /* normal end of table */
        } else if (b == 0x01) {
            cur += 254; /* long jump, no fixup here */
        } else {
            cur += b;
            r->count++;
            if (cur < r->min_offset) r->min_offset = cur;
            if (cur > r->max_offset) r->max_offset = cur;
            if ((cur & 1) != 0 || (size_t) cur >= td_size) {
                r->bad_count++;
            }
        }
    }

    r->plausible = (r->bad_count == 0);
    return 0;
}
