/* test_saxi.c -- assert-based self-check, no framework.
 * (a) a crafted valid 28-byte header parses and decodes correctly.
 * (b) a crafted truncated (10-byte) header is rejected, never read OOB. */
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "saxi.h"
#include "stfile.h"
#include "header.h"
#include "reloc.h"
#include "symbols.h"
#include "compiler.h"
#include "disasm.h"
#include "report.h"

int main(void)
{
    unsigned char valid[28];
    unsigned char truncated[10];
    saxi_header_t h;
    u32 u32out;
    u16 u16out;

    /* --- (a) valid header --- */
    memset(valid, 0, sizeof(valid));
    valid[0] = 0x60; valid[1] = 0x1A;             /* magic */
    valid[2]=0;valid[3]=0;valid[4]=0;valid[5]=4;    /* tsize = 4 */
    valid[6]=0;valid[7]=0;valid[8]=0;valid[9]=8;    /* dsize = 8 */
    valid[10]=0;valid[11]=0;valid[12]=0;valid[13]=16; /* bsize = 16 */
    valid[14]=0;valid[15]=0;valid[16]=0;valid[17]=0;  /* ssize = 0 */
    valid[18]=0;valid[19]=0;valid[20]=0;valid[21]=0;  /* reserved = 0 */
    /* prgflags: bit0 + bit2 + mint_prot=2 (bits4-7=0x2<<4=0x20) +
     * one unknown high bit (bit 16 -> 0x00010000) */
    valid[22]=0x00; valid[23]=0x01; valid[24]=0x00; valid[25]=0x25;
    valid[26]=0; valid[27]=0; /* absflag = 0 */

    memset(&h, 0xAA, sizeof(h)); /* poison, so we know parse_header fills it */
    assert(parse_header(valid, sizeof(valid), &h) == 0);
    assert(h.header_too_short == 0);
    assert(h.magic == 0x601A);
    assert(h.bad_magic == 0);
    assert(h.tsize == 4);
    assert(h.dsize == 8);
    assert(h.bsize == 16);
    assert(h.ssize == 0);
    assert(h.reserved == 0);
    assert(h.reserved_nonzero == 0);
    assert(h.absflag == 0);

    /* This buffer is only the 28-byte header itself, but tsize/dsize claim
     * 4+8 more bytes than that (28+4+8+0=40 > 28) -- the consistency check
     * must catch this and flag it corrupt, not silently accept it. */
    assert(h.corrupt == 1);
    assert(h.trailing_bytes == 0);

    /* prgflags decode: 0x00010025 = bit0(1) + bit2(4) + bits4-7(0x20>>4=2)
     * + bit16 (0x10000) unknown */
    assert(h.prgflags == 0x00010025UL);
    assert(h.prg_fastload == 1);
    assert(h.prg_ttram_load == 0);
    assert(h.prg_malloc_ttram == 1);
    assert(h.prg_mint_prot == 2);
    assert(h.prg_unknown == 0x00010000UL);

    /* Now build a self-consistent valid file: header + tsize+dsize bytes,
     * ssize=0, so 28+tsize+dsize+ssize == filesize exactly (not corrupt). */
    {
        unsigned char buf[28 + 4 + 8];
        memcpy(buf, valid, 28);
        memset(buf + 28, 0x11, 4 + 8);
        assert(parse_header(buf, sizeof(buf), &h) == 0);
        assert(h.corrupt == 0);
        assert(h.trailing_bytes == 0);
    }

    /* --- (b) truncated header: only 10 bytes --- */
    memset(truncated, 0xFF, sizeof(truncated));
    truncated[0] = 0x60; truncated[1] = 0x1A;

    memset(&h, 0xAA, sizeof(h));
    assert(parse_header(truncated, sizeof(truncated), &h) != 0);
    assert(h.header_too_short == 1);

    /* directly exercise the bounds-checked accessors: any offset/width
     * that would read past len must be rejected, never read OOB */
    assert(be32_at(truncated, sizeof(truncated), 6, &u32out) == 0); /* 6+4=10, fits */
    assert(be32_at(truncated, sizeof(truncated), 7, &u32out) != 0); /* 7+4=11 > 10 */
    assert(be16_at(truncated, sizeof(truncated), 9, &u16out) != 0); /* 9+2=11 > 10 */
    assert(be16_at(truncated, sizeof(truncated), 8, &u16out) == 0); /* 8+2=10, ok */
    assert(be32_at(truncated, sizeof(truncated), 0, &u32out) == 0); /* fits */

    /* --- (c) reloc: valid stream --------------------------------------
     * tsize=4, dsize=4, ssize=0 -> reloc table starts at 28+4+4+0 = 36.
     * first LONG = 4 (even, within [0,8)); then byte 0x02 -> cur=6
     * (even, within range); then 0x00 -> end. Expect 2 plausible fixups. */
    {
        unsigned char buf[36 + 4 + 2];
        saxi_header_t rh;
        saxi_reloc_t r;

        memset(buf, 0, sizeof(buf));
        buf[36] = 0; buf[37] = 0; buf[38] = 0; buf[39] = 4; /* first=4 */
        buf[40] = 0x02;
        buf[41] = 0x00;

        memset(&rh, 0, sizeof(rh));
        rh.tsize = 4; rh.dsize = 4; rh.ssize = 0; rh.absflag = 0;

        memset(&r, 0xAA, sizeof(r));
        assert(parse_reloc(buf, sizeof(buf), &rh, &r) == 0);
        assert(r.applicable == 1);
        assert(r.truncated == 0);
        assert(r.first_offset == 4);
        assert(r.count == 2);
        assert(r.min_offset == 4);
        assert(r.max_offset == 6);
        assert(r.bad_count == 0);
        assert(r.plausible == 1);
    }

    /* --- (d) reloc: truncated mid-stream (no 0x00 terminator) -- must
     * not crash, must be flagged truncated. Same header as above, buffer
     * cut off right after the 0x02 byte. */
    {
        unsigned char buf[36 + 4 + 1];
        saxi_header_t rh;
        saxi_reloc_t r;

        memset(buf, 0, sizeof(buf));
        buf[36] = 0; buf[37] = 0; buf[38] = 0; buf[39] = 4;
        buf[40] = 0x02;

        memset(&rh, 0, sizeof(rh));
        rh.tsize = 4; rh.dsize = 4; rh.ssize = 0; rh.absflag = 0;

        memset(&r, 0xAA, sizeof(r));
        assert(parse_reloc(buf, sizeof(buf), &rh, &r) == 0);
        assert(r.applicable == 1);
        assert(r.truncated == 1);
        assert(r.count == 2); /* first=4, then +2=6, both seen before EOF */
    }

    /* --- (e) reloc: truncated before even the first LONG exists -- must
     * not crash. Buffer ends exactly at the reloc table's start offset. */
    {
        unsigned char buf[36];
        saxi_header_t rh;
        saxi_reloc_t r;

        memset(buf, 0, sizeof(buf));
        memset(&rh, 0, sizeof(rh));
        rh.tsize = 4; rh.dsize = 4; rh.ssize = 0; rh.absflag = 0;

        memset(&r, 0xAA, sizeof(r));
        assert(parse_reloc(buf, sizeof(buf), &rh, &r) == 0);
        assert(r.applicable == 1);
        assert(r.truncated == 1);
        assert(r.count == 0);
    }

    /* --- (f) reloc: absflag != 0 -- table not applicable, not touched */
    {
        unsigned char buf[4];
        saxi_header_t rh;
        saxi_reloc_t r;

        memset(&rh, 0, sizeof(rh));
        rh.absflag = 1;

        memset(&r, 0xAA, sizeof(r));
        assert(parse_reloc(buf, sizeof(buf), &rh, &r) == 0);
        assert(r.applicable == 0);
    }

    /* --- (g) symbols: DRI standard table, 2 entries, 14 bytes each.
     * tsize=dsize=0 -> symtab starts right at offset 28. */
    {
        unsigned char buf[28 + 28];
        saxi_header_t sh;
        saxi_symtab_t st;

        memset(buf, 0, sizeof(buf));
        /* entry 0: "FOO_BAR" + 1 pad byte, type=defined|global, value */
        memcpy(buf + 28, "FOO_BAR ", 8);
        buf[28+8] = 0xA0; buf[28+9] = 0x00;          /* type 0xA000 */
        buf[28+10]=0;buf[28+11]=0;buf[28+12]=0x12;buf[28+13]=0x34;

        /* entry 1: "BAZ" + padding, type=defined only, value */
        memcpy(buf + 42, "BAZ     ", 8);
        buf[42+8] = 0x80; buf[42+9] = 0x00;           /* type 0x8000 */
        buf[42+10]=0;buf[42+11]=0;buf[42+12]=0x56;buf[42+13]=0x78;

        memset(&sh, 0, sizeof(sh));
        sh.tsize = 0; sh.dsize = 0; sh.ssize = 28;

        memset(&st, 0xAA, sizeof(st));
        assert(parse_symbols(buf, sizeof(buf), &sh, &st) == 0);
        assert(st.format == SAXI_SYMFMT_DRI);
        assert(st.raw_size == 28);
        assert(st.entry_count == 2);
        assert(st.continuation_count == 0);
        assert(st.symbol_count == 2);
        assert(st.truncated == 0);
        assert(st.symbols != NULL);
        assert(strcmp(st.symbols[0].name, "FOO_BAR") == 0);
        assert(st.symbols[0].defined == 1);
        assert(st.symbols[0].global == 1);
        assert(st.symbols[0].value == 0x1234UL);
        assert(strcmp(st.symbols[1].name, "BAZ") == 0);
        assert(st.symbols[1].defined == 1);
        assert(st.symbols[1].global == 0);
        assert(st.symbols[1].value == 0x5678UL);
        free_symbols(&st);
        assert(st.symbols == NULL);
    }

    /* --- (h) symbols: GST-Extended table with a continuation entry.
     * entry0 = "HELLOWOR" (defined), entry1 = continuation (type 0x0048)
     * carrying "LD" + NUL padding, entry2 = "X" + padding (global). The
     * continuation must fold into entry0's name and not count as a
     * symbol of its own. */
    {
        unsigned char buf[28 + 42];
        saxi_header_t sh;
        saxi_symtab_t st;

        memset(buf, 0, sizeof(buf));

        memcpy(buf + 28, "HELLOWOR", 8);
        buf[28+8] = 0x80; buf[28+9] = 0x00;            /* defined */
        buf[28+10]=0;buf[28+11]=0;buf[28+12]=0x11;buf[28+13]=0x11;

        memcpy(buf + 42, "LD\0\0\0\0\0\0", 8);
        buf[42+8] = 0x00; buf[42+9] = 0x48;            /* type 0x0048 */
        buf[42+10]=0;buf[42+11]=0;buf[42+12]=0;buf[42+13]=0; /* ignored */

        memcpy(buf + 56, "X       ", 8);
        buf[56+8] = 0x20; buf[56+9] = 0x00;            /* global */
        buf[56+10]=0;buf[56+11]=0;buf[56+12]=0x22;buf[56+13]=0x22;

        memset(&sh, 0, sizeof(sh));
        sh.tsize = 0; sh.dsize = 0; sh.ssize = 42;

        memset(&st, 0xAA, sizeof(st));
        assert(parse_symbols(buf, sizeof(buf), &sh, &st) == 0);
        assert(st.format == SAXI_SYMFMT_GST);
        assert(st.entry_count == 3);
        assert(st.continuation_count == 1);
        assert(st.symbol_count == 2);
        assert(strcmp(st.symbols[0].name, "HELLOWORLD") == 0);
        assert(st.symbols[0].defined == 1);
        assert(st.symbols[1].name[0] == 'X' && st.symbols[1].name[1] == '\0');
        assert(st.symbols[1].global == 1);
        free_symbols(&st);
    }

    /* --- (i) symbols: ssize % 14 != 0 -- unknown/corrupt format, raw
     * size reported, nothing scanned, no crash. */
    {
        unsigned char buf[4];
        saxi_header_t sh;
        saxi_symtab_t st;

        memset(&sh, 0, sizeof(sh));
        sh.ssize = 15; /* not a multiple of 14 */

        memset(&st, 0xAA, sizeof(st));
        assert(parse_symbols(buf, sizeof(buf), &sh, &st) == 0);
        assert(st.format == SAXI_SYMFMT_UNKNOWN);
        assert(st.raw_size == 15);
        assert(st.entry_count == 0);
        assert(st.symbol_count == 0);
        assert(st.symbols == NULL);
    }

    /* --- (j) report_json_escape: a name containing a literal "\xHH"
     * escape sequence (as produced by symbols.c's escape_name for
     * non-printable bytes) plus a double quote -- both the backslash and
     * the quote must themselves be escaped so the result is valid JSON. */
    {
        FILE *tmp = tmpfile();
        char buf[64];
        size_t n;

        assert(tmp != NULL);
        report_json_escape(tmp, "A\\x1F\"B\nC");
        rewind(tmp);
        n = fread(buf, 1, sizeof(buf) - 1, tmp);
        buf[n] = '\0';
        fclose(tmp);

        assert(strcmp(buf, "\"A\\\\x1F\\\"B\\nC\"") == 0);
    }

    /* --- (k)-(n) compiler heuristic. Symtabs are built by hand so the
     * heuristic is exercised in isolation from symbols.c. --- */
    {
        saxi_header_t ch;
        saxi_symtab_t cst;
        saxi_symbol_t syms[1];
        saxi_compiler_t comp;

        /* (k) GCC marker symbol -> high confidence GCC */
        memset(&ch, 0, sizeof(ch)); ch.ssize = 14;
        memset(syms, 0, sizeof(syms));
        strcpy(syms[0].name, "gcc2_compiled.");
        memset(&cst, 0, sizeof(cst));
        cst.format = SAXI_SYMFMT_GST; cst.symbol_count = 1; cst.symbols = syms;
        memset(&comp, 0xAA, sizeof(comp));
        assert(parse_compiler(&ch, &cst, &comp) == 0);
        assert(comp.confidence == SAXI_CONF_HIGH);
        assert(strstr(comp.guess, "GCC") != NULL);
        assert(comp.evidence_count >= 1);

        /* (l) plain DRI symbol -> low-confidence DRI family */
        memset(&ch, 0, sizeof(ch)); ch.ssize = 14;
        memset(syms, 0, sizeof(syms));
        strcpy(syms[0].name, "main");
        memset(&cst, 0, sizeof(cst));
        cst.format = SAXI_SYMFMT_DRI; cst.symbol_count = 1; cst.symbols = syms;
        memset(&comp, 0xAA, sizeof(comp));
        assert(parse_compiler(&ch, &cst, &comp) == 0);
        assert(comp.confidence == SAXI_CONF_LOW);

        /* (m) stripped (no symtab, ssize 0) -> no confidence, no crash */
        memset(&ch, 0, sizeof(ch)); /* ssize = 0 */
        memset(&comp, 0xAA, sizeof(comp));
        assert(parse_compiler(&ch, NULL, &comp) == 0);
        assert(comp.confidence == SAXI_CONF_NONE);
        assert(strcmp(comp.guess, "unknown") == 0);

        /* (n) GST format, no GCC marker -> medium confidence */
        memset(&ch, 0, sizeof(ch)); ch.ssize = 14;
        memset(syms, 0, sizeof(syms));
        strcpy(syms[0].name, "someSymbol");
        memset(&cst, 0, sizeof(cst));
        cst.format = SAXI_SYMFMT_GST; cst.symbol_count = 1; cst.symbols = syms;
        memset(&comp, 0xAA, sizeof(comp));
        assert(parse_compiler(&ch, &cst, &comp) == 0);
        assert(comp.confidence == SAXI_CONF_MEDIUM);
    }

    /* --- (o) disasm seam: bounds-checked walk must never read past len
     * even when the header's tsize claims far more TEXT than the buffer
     * actually has (truncated/corrupt file). WITH_DISASM only -- inert
     * seam in the default build, so there's nothing to check there. */
#ifdef WITH_DISASM
    {
        unsigned char buf[28 + 4]; /* only 4 TEXT bytes actually present */
        saxi_header_t th;
        FILE *tmp = tmpfile();
        char out[256];
        size_t n;

        memset(buf, 0, sizeof(buf));
        buf[28] = 0x11; buf[29] = 0x22; buf[30] = 0x33; buf[31] = 0x44;

        memset(&th, 0, sizeof(th));
        th.tsize = 0xFFFFFFFFUL; /* lies: claims far more than is present */

        assert(tmp != NULL);
        disasm_text(tmp, buf, sizeof(buf), &th); /* must not crash/read OOB */
        rewind(tmp);
        n = fread(out, 1, sizeof(out) - 1, tmp);
        out[n] = '\0';
        fclose(tmp);

        /* clamped to the 4 real TEXT bytes -> exactly two opcode words */
        assert(strstr(out, "1122") != NULL);
        assert(strstr(out, "3344") != NULL);
    }
#endif

    printf("all tests passed\n");
    return 0;
}
