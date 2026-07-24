/* report.c -- see report.h. All parsing is done elsewhere (header.c,
 * symbols.c, reloc.c); this file only formats already-filled structs. */
#include "report.h"
#include "disasm.h" /* always compilable; disasm_text itself is WITH_DISASM-only */
#include <string.h>

static const char *mint_prot_name(u32 v)
{
    switch (v) {
        case 0: return "private";
        case 1: return "global";
        case 2: return "supervisor";
        case 3: return "readable";
        default: return "unknown";
    }
}

static const char *symfmt_name(int fmt)
{
    switch (fmt) {
        case SAXI_SYMFMT_DRI: return "DRI standard";
        case SAXI_SYMFMT_GST: return "GST-Extended";
        default: return "unknown/corrupt";
    }
}

static const char *confidence_name(int c)
{
    switch (c) {
        case SAXI_CONF_HIGH:   return "high";
        case SAXI_CONF_MEDIUM: return "medium";
        case SAXI_CONF_LOW:    return "low";
        default:               return "none";
    }
}

/* ------------------------------------------------------------------ */
/* text mode                                                           */
/* ------------------------------------------------------------------ */

static void text_header(FILE *out, const saxi_header_t *h)
{
    fprintf(out, "-- header (raw) --\n");
    fprintf(out, "magic:    0x%04X%s\n", h->magic,
            h->bad_magic ? " (WRONG, expected 0x601A)" : "");
    fprintf(out, "tsize:    %lu\n", (unsigned long) h->tsize);
    fprintf(out, "dsize:    %lu\n", (unsigned long) h->dsize);
    fprintf(out, "bsize:    %lu\n", (unsigned long) h->bsize);
    fprintf(out, "ssize:    %lu\n", (unsigned long) h->ssize);
    fprintf(out, "reserved: %lu%s\n", (unsigned long) h->reserved,
            h->reserved_nonzero ? " (oddity: expected 0)" : "");
    fprintf(out, "prgflags: 0x%08lX\n", (unsigned long) h->prgflags);
    fprintf(out, "absflag:  %u%s\n", h->absflag,
            h->absflag == 0 ? " (relocation table present)" : "");
    if (h->corrupt) {
        fprintf(out, "NOTE: header claims more data (28+tsize+dsize+ssize) "
                     "than the file contains -- structurally corrupt\n");
    }
}

static void text_flags(FILE *out, const saxi_header_t *h)
{
    fprintf(out, "-- PRGFLAGS decoded --\n");
    fprintf(out, "fastload (bit0, don't clear BSS): %s\n",
            h->prg_fastload ? "yes" : "no");
    fprintf(out, "may load in TT-RAM (bit1):        %s\n",
            h->prg_ttram_load ? "yes" : "no");
    fprintf(out, "malloc may prefer TT-RAM (bit2):  %s\n",
            h->prg_malloc_ttram ? "yes" : "no");
    fprintf(out, "MiNT memory protection (bits4-7): %lu (%s)\n",
            (unsigned long) h->prg_mint_prot, mint_prot_name(h->prg_mint_prot));
    fprintf(out, "reserved/unknown bits:            0x%08lX\n",
            (unsigned long) h->prg_unknown);
}

static void text_sizes(FILE *out, const saxi_header_t *h)
{
    unsigned long memneed = (unsigned long) h->tsize
                           + (unsigned long) h->dsize
                           + (unsigned long) h->bsize;
    fprintf(out, "-- segment sizes --\n");
    fprintf(out, "TEXT: %lu\n", (unsigned long) h->tsize);
    fprintf(out, "DATA: %lu\n", (unsigned long) h->dsize);
    fprintf(out, "BSS:  %lu (not in file)\n", (unsigned long) h->bsize);
    fprintf(out, "SYMS: %lu\n", (unsigned long) h->ssize);
    fprintf(out, "trailing bytes (reloc table / appended overlay data): "
                 "%lu\n", (unsigned long) h->trailing_bytes);
    fprintf(out, "computed memory need (TEXT+DATA+BSS): %lu\n", memneed);
}

static void text_symbols(FILE *out, const saxi_symtab_t *s)
{
    size_t i;

    fprintf(out, "-- symbols --\n");
    fprintf(out, "raw size: %lu byte(s)\n", (unsigned long) s->raw_size);

    if (s->format == SAXI_SYMFMT_UNKNOWN) {
        fprintf(out, "format: unknown/corrupt (ssize is not a multiple of "
                     "14)\n");
        return;
    }

    fprintf(out, "format: %s\n", symfmt_name(s->format));
    fprintf(out, "entries scanned: %lu%s\n", (unsigned long) s->entry_count,
            s->truncated ? " (table truncated by end of file)" : "");
    fprintf(out, "continuation entries folded into names: %lu\n",
            (unsigned long) s->continuation_count);
    fprintf(out, "symbols: %lu\n", (unsigned long) s->symbol_count);

    for (i = 0; i < s->symbol_count; i++) {
        const saxi_symbol_t *sym = &s->symbols[i];
        fprintf(out, "  %-40s type=0x%04X value=0x%08lX%s%s%s%s%s%s%s%s\n",
                sym->name, sym->type, (unsigned long) sym->value,
                sym->defined     ? " defined"  : "",
                sym->equated     ? " equated"  : "",
                sym->global      ? " global"   : "",
                sym->eq_register ? " eq-reg"   : "",
                sym->external    ? " extern"   : "",
                sym->data_rel    ? " data-rel" : "",
                sym->text_rel    ? " text-rel" : "",
                sym->bss_rel     ? " bss-rel"  : "");
    }
}

static void text_reloc(FILE *out, const saxi_reloc_t *r)
{
    fprintf(out, "-- relocations --\n");

    if (!r->applicable) {
        fprintf(out, "not applicable (absflag != 0: absolute program)\n");
        return;
    }
    if (r->truncated) {
        fprintf(out, "table truncated: file ends before it could be fully "
                     "read\n");
    }
    fprintf(out, "first offset field: %lu%s\n",
            (unsigned long) r->first_offset,
            r->first_offset == 0 ? " (no relocations)" : "");
    fprintf(out, "fixup count: %lu\n", r->count);
    if (r->count > 0) {
        fprintf(out, "offset range: %lu .. %lu\n",
                (unsigned long) r->min_offset, (unsigned long) r->max_offset);
        fprintf(out, "plausibility: %s (%lu violation(s) -- offsets must be "
                     "even and within TEXT+DATA)\n",
                r->plausible ? "OK" : "SUSPECT", r->bad_count);
    }
}

static void text_compiler(FILE *out, const saxi_compiler_t *c)
{
    size_t i;
    fprintf(out, "-- compiler/linker heuristic --\n");
    fprintf(out, "guess: %s (confidence: %s)\n",
            c->guess, confidence_name(c->confidence));
    if (c->evidence_count == 0) {
        fprintf(out, "evidence: none\n");
    } else {
        fprintf(out, "evidence:\n");
        for (i = 0; i < c->evidence_count; i++) {
            fprintf(out, "  - %s\n", c->evidence[i]);
        }
    }
    fprintf(out, "NOTE: heuristic guess, not a definitive identification\n");
}

void report_text(FILE *out, const report_data_t *d)
{
    fprintf(out, "=== %s ===\n", d->path);

    if (d->opt_H) text_header(out, d->h);
    if (d->opt_f) text_flags(out, d->h);
    if (d->opt_S) text_sizes(out, d->h);
    if (d->opt_s) text_symbols(out, d->symtab);
    if (d->opt_r) text_reloc(out, d->reloc);
    if (d->opt_c) text_compiler(out, d->compiler);
#ifdef WITH_DISASM
    if (d->opt_d) disasm_text(out, d->buf, d->len, d->h);
#endif
}

/* ------------------------------------------------------------------ */
/* JSON mode                                                           */
/* ------------------------------------------------------------------ */

void report_json_escape(FILE *out, const char *s)
{
    const unsigned char *p = (const unsigned char *) s;

    putc('"', out);
    for (; *p != '\0'; p++) {
        unsigned char c = *p;
        switch (c) {
            case '"':  fputs("\\\"", out); break;
            case '\\': fputs("\\\\", out); break;
            case '\b': fputs("\\b", out); break;
            case '\f': fputs("\\f", out); break;
            case '\n': fputs("\\n", out); break;
            case '\r': fputs("\\r", out); break;
            case '\t': fputs("\\t", out); break;
            default:
                if (c < 0x20) {
                    fprintf(out, "\\u%04X", (unsigned int) c);
                } else {
                    putc((int) c, out);
                }
        }
    }
    putc('"', out);
}

static void json_bool(FILE *out, const char *key, int v, int comma)
{
    fprintf(out, "\"%s\":%s%s", key, v ? "true" : "false", comma ? "," : "");
}

static void json_ulong(FILE *out, const char *key, unsigned long v, int comma)
{
    fprintf(out, "\"%s\":%lu%s", key, v, comma ? "," : "");
}

static void json_str(FILE *out, const char *key, const char *v, int comma)
{
    fprintf(out, "\"%s\":", key);
    report_json_escape(out, v);
    fputs(comma ? "," : "", out);
}

static void json_header(FILE *out, const saxi_header_t *h)
{
    fputs("\"header\":{", out);
    json_ulong(out, "magic", h->magic, 1);
    json_bool(out, "bad_magic", h->bad_magic, 1);
    json_ulong(out, "tsize", (unsigned long) h->tsize, 1);
    json_ulong(out, "dsize", (unsigned long) h->dsize, 1);
    json_ulong(out, "bsize", (unsigned long) h->bsize, 1);
    json_ulong(out, "ssize", (unsigned long) h->ssize, 1);
    json_ulong(out, "reserved", (unsigned long) h->reserved, 1);
    json_bool(out, "reserved_nonzero", h->reserved_nonzero, 1);
    json_ulong(out, "prgflags", (unsigned long) h->prgflags, 1);
    json_ulong(out, "absflag", h->absflag, 1);
    json_bool(out, "reloc_table_present", h->absflag == 0, 1);
    json_bool(out, "corrupt", h->corrupt, 0);
    fputc('}', out);
}

static void json_flags(FILE *out, const saxi_header_t *h)
{
    fputs("\"flags\":{", out);
    json_bool(out, "fastload", h->prg_fastload, 1);
    json_bool(out, "ttram_load", h->prg_ttram_load, 1);
    json_bool(out, "malloc_ttram", h->prg_malloc_ttram, 1);
    json_ulong(out, "mint_prot", (unsigned long) h->prg_mint_prot, 1);
    json_str(out, "mint_prot_name", mint_prot_name(h->prg_mint_prot), 1);
    json_ulong(out, "unknown_bits", (unsigned long) h->prg_unknown, 0);
    fputc('}', out);
}

static void json_sizes(FILE *out, const saxi_header_t *h)
{
    unsigned long memneed = (unsigned long) h->tsize
                           + (unsigned long) h->dsize
                           + (unsigned long) h->bsize;
    fputs("\"sizes\":{", out);
    json_ulong(out, "text", (unsigned long) h->tsize, 1);
    json_ulong(out, "data", (unsigned long) h->dsize, 1);
    json_ulong(out, "bss", (unsigned long) h->bsize, 1);
    json_ulong(out, "syms", (unsigned long) h->ssize, 1);
    json_ulong(out, "trailing_bytes", (unsigned long) h->trailing_bytes, 1);
    json_ulong(out, "memory_need", memneed, 0);
    fputc('}', out);
}

static const char *symfmt_json_name(int fmt)
{
    switch (fmt) {
        case SAXI_SYMFMT_DRI: return "dri";
        case SAXI_SYMFMT_GST: return "gst";
        default: return "unknown";
    }
}

static void json_symbols(FILE *out, const saxi_symtab_t *s)
{
    size_t i;

    fputs("\"symbols\":{", out);
    json_ulong(out, "raw_size", (unsigned long) s->raw_size, 1);
    json_str(out, "format", symfmt_json_name(s->format), 1);
    json_ulong(out, "entry_count", (unsigned long) s->entry_count, 1);
    json_ulong(out, "continuation_count",
               (unsigned long) s->continuation_count, 1);
    json_ulong(out, "symbol_count", (unsigned long) s->symbol_count, 1);
    json_bool(out, "truncated", s->truncated, 1);

    fputs("\"list\":[", out);
    for (i = 0; i < s->symbol_count; i++) {
        const saxi_symbol_t *sym = &s->symbols[i];
        fputc('{', out);
        json_str(out, "name", sym->name, 1);
        json_ulong(out, "type", sym->type, 1);
        json_ulong(out, "value", (unsigned long) sym->value, 1);
        json_bool(out, "defined", sym->defined, 1);
        json_bool(out, "equated", sym->equated, 1);
        json_bool(out, "global", sym->global, 1);
        json_bool(out, "eq_register", sym->eq_register, 1);
        json_bool(out, "external", sym->external, 1);
        json_bool(out, "data_rel", sym->data_rel, 1);
        json_bool(out, "text_rel", sym->text_rel, 1);
        json_bool(out, "bss_rel", sym->bss_rel, 0);
        fputc('}', out);
        if (i + 1 < s->symbol_count) fputc(',', out);
    }
    fputc(']', out);
    fputc('}', out);
}

static void json_reloc(FILE *out, const saxi_reloc_t *r)
{
    fputs("\"reloc\":{", out);
    if (!r->applicable) {
        json_bool(out, "applicable", r->applicable, 0);
        fputc('}', out);
        return;
    }
    json_bool(out, "applicable", r->applicable, 1);
    json_bool(out, "truncated", r->truncated, 1);
    json_ulong(out, "first_offset", (unsigned long) r->first_offset, 1);
    json_ulong(out, "count", r->count, 1);
    json_ulong(out, "min_offset", (unsigned long) r->min_offset, 1);
    json_ulong(out, "max_offset", (unsigned long) r->max_offset, 1);
    json_ulong(out, "bad_count", r->bad_count, 1);
    json_bool(out, "plausible", r->plausible, 0);
    fputc('}', out);
}

static void json_compiler(FILE *out, const saxi_compiler_t *c)
{
    size_t i;
    fputs("\"compiler\":{", out);
    json_str(out, "guess", c->guess, 1);
    json_str(out, "confidence", confidence_name(c->confidence), 1);
    fputs("\"evidence\":[", out);
    for (i = 0; i < c->evidence_count; i++) {
        report_json_escape(out, c->evidence[i]);
        if (i + 1 < c->evidence_count) fputc(',', out);
    }
    fputs("]}", out);
}

/* -d/disasm deliberately has no JSON path: a per-instruction listing isn't
 * a meaningful machine-readable aspect for a placeholder seam, and HANDOFF
 * sec 8 only asks for the seam, not a disasm JSON schema. Add one if/when
 * the real Musashi binding lands and a consumer actually needs it. */
void report_json(FILE *out, const report_data_t *d)
{
    int need_comma;

    fputc('{', out);
    json_str(out, "file", d->path, 1);

    fputs("\"status\":{", out);
    json_bool(out, "header_too_short", d->h->header_too_short, 1);
    json_bool(out, "bad_magic", d->h->bad_magic, 1);
    json_bool(out, "corrupt", d->h->corrupt, 0);
    fputs("},", out);

    /* how many aspect objects follow, so we know where commas go */
    need_comma = d->opt_H + d->opt_f + d->opt_S + d->opt_s + d->opt_r
               + d->opt_c;

    if (d->opt_H) { need_comma--; json_header(out, d->h);
                    if (need_comma > 0) fputc(',', out); }
    if (d->opt_f) { need_comma--; json_flags(out, d->h);
                    if (need_comma > 0) fputc(',', out); }
    if (d->opt_S) { need_comma--; json_sizes(out, d->h);
                    if (need_comma > 0) fputc(',', out); }
    if (d->opt_s) { need_comma--; json_symbols(out, d->symtab);
                    if (need_comma > 0) fputc(',', out); }
    if (d->opt_r) { need_comma--; json_reloc(out, d->reloc);
                    if (need_comma > 0) fputc(',', out); }
    if (d->opt_c) { need_comma--; json_compiler(out, d->compiler); }

    fputc('}', out);
    fputc('\n', out);
}
