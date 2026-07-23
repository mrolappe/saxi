/* symbols.c -- see symbols.h. All multi-byte reads go through stfile.h's
 * bounds-checked accessors, same choke-point discipline as header.c. */
#include "symbols.h"
#include "stfile.h"
#include <string.h>
#include <stdlib.h>

#define ENTRY_SIZE 14

/* Raw name bytes accumulated for the symbol currently being built, before
 * escaping/trimming into its final display name. GST continuations add
 * 14 more raw bytes at a time -- this generously covers half a dozen of
 * them, far more than any real-world symbol name needs; further
 * continuation bytes beyond the cap are simply dropped from the name
 * (still counted in continuation_count) rather than overrunning anything. */
#define RAWNAME_CAP 128

static int add_off(size_t a, u32 b, size_t *out)
{
    size_t bs = (size_t) b;
    if (bs > (size_t) -1 - a) {
        return 1;
    }
    *out = a + bs;
    return 0;
}

static void decode_type(saxi_symbol_t *s, u16 type)
{
    s->defined     = (type & 0x8000) != 0;
    s->equated     = (type & 0x4000) != 0;
    s->global      = (type & 0x2000) != 0;
    s->eq_register = (type & 0x1000) != 0;
    s->external    = (type & 0x0800) != 0;
    s->data_rel    = (type & 0x0400) != 0;
    s->text_rel    = (type & 0x0200) != 0;
    s->bss_rel     = (type & 0x0100) != 0;
}

static void append_raw(unsigned char *dst, size_t *dstlen, size_t dstcap,
                        const unsigned char *src, size_t srclen)
{
    size_t i;
    for (i = 0; i < srclen && *dstlen < dstcap; i++) {
        dst[*dstlen] = src[i];
        (*dstlen)++;
    }
}

/* Escapes non-printable bytes as \xHH, trims trailing pad (space/NUL),
 * never assumes NUL termination in raw[], never overruns outcap. */
static void escape_name(const unsigned char *raw, size_t rawlen,
                         char *out, size_t outcap)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t trimmed = rawlen;
    size_t i, o = 0;

    while (trimmed > 0
           && (raw[trimmed - 1] == ' ' || raw[trimmed - 1] == '\0')) {
        trimmed--;
    }

    for (i = 0; i < trimmed && o + 1 < outcap; i++) {
        unsigned char c = raw[i];
        if (c >= 0x20 && c < 0x7F) {
            out[o++] = (char) c;
        } else if (o + 4 < outcap) {
            out[o++] = '\\';
            out[o++] = 'x';
            out[o++] = hex[(c >> 4) & 0x0F];
            out[o++] = hex[c & 0x0F];
        } else {
            break; /* no room for a full escape sequence: stop cleanly */
        }
    }
    out[o] = '\0';
}

static void finalize_symbol(saxi_symbol_t *cur, const unsigned char *rawbuf,
                             size_t rawlen)
{
    if (cur != NULL) {
        escape_name(rawbuf, rawlen, cur->name, sizeof(cur->name));
    }
}

int parse_symbols(const unsigned char *buf, size_t len,
                   const saxi_header_t *h, saxi_symtab_t *out)
{
    size_t symtab_off;
    size_t avail, usable, entry_count, i;
    unsigned char rawbuf[RAWNAME_CAP];
    size_t rawlen = 0;
    saxi_symbol_t *cur = NULL;
    size_t sym_count = 0;

    memset(out, 0, sizeof(*out));
    out->raw_size = h->ssize;

    if (h->ssize % ENTRY_SIZE != 0) {
        out->format = SAXI_SYMFMT_UNKNOWN;
        return 0; /* corrupt or non-DRI table: report raw size only */
    }

    if (add_off(28, h->tsize, &symtab_off) != 0
        || add_off(symtab_off, h->dsize, &symtab_off) != 0) {
        out->format = SAXI_SYMFMT_UNKNOWN; /* sizes too large to locate it */
        out->truncated = 1;
        return 0;
    }

    avail = (symtab_off <= len) ? (len - symtab_off) : 0;
    usable = (size_t) h->ssize;
    if (usable > avail) {
        usable = avail;
        out->truncated = 1;
    }
    entry_count = usable / ENTRY_SIZE;
    out->entry_count = entry_count;

    /* pass 1: detect GST-Extended vs DRI-standard (HANDOFF sec 5) */
    out->format = SAXI_SYMFMT_DRI;
    for (i = 0; i < entry_count; i++) {
        size_t entry_off = symtab_off + i * ENTRY_SIZE;
        u16 t;
        if (be16_at(buf, len, entry_off + 8, &t) == 0 && t == 0x0048) {
            out->format = SAXI_SYMFMT_GST;
            break;
        }
    }

    if (entry_count == 0) {
        return 0;
    }

    out->symbols = malloc(entry_count * sizeof(saxi_symbol_t));
    if (out->symbols == NULL) {
        return 0; /* can't list them, but the stats above still stand */
    }

    /* pass 2: build the symbol list, folding GST continuations into the
     * preceding symbol's name instead of counting them (HANDOFF sec 5) */
    for (i = 0; i < entry_count; i++) {
        size_t entry_off = symtab_off + i * ENTRY_SIZE;
        unsigned char namebuf[8];
        u16 type;
        u32 value;
        size_t k;

        for (k = 0; k < 8; k++) {
            namebuf[k] = (entry_off + k < len) ? buf[entry_off + k] : 0;
        }
        if (be16_at(buf, len, entry_off + 8, &type) != 0) {
            type = 0;
        }
        if (be32_at(buf, len, entry_off + 10, &value) != 0) {
            value = 0;
        }

        if (out->format == SAXI_SYMFMT_GST && type == 0x0048) {
            if (cur != NULL) {
                append_raw(rawbuf, &rawlen, sizeof(rawbuf), namebuf, 8);
                out->continuation_count++;
            }
            /* a continuation with no preceding symbol is itself corrupt
             * data; drop it defensively rather than guessing at intent */
            continue;
        }

        finalize_symbol(cur, rawbuf, rawlen);

        cur = &out->symbols[sym_count++];
        memset(cur, 0, sizeof(*cur));
        cur->type = type;
        cur->value = value;
        decode_type(cur, type);
        rawlen = 0;
        append_raw(rawbuf, &rawlen, sizeof(rawbuf), namebuf, 8);
    }
    finalize_symbol(cur, rawbuf, rawlen);
    out->symbol_count = sym_count;

    return 0;
}

void free_symbols(saxi_symtab_t *out)
{
    if (out->symbols != NULL) {
        free(out->symbols);
    }
    out->symbols = NULL;
    out->symbol_count = 0;
}
