/* main.c -- saxi: Simple Atari eXecutable Info. Hand-written cumulative
 * option parser (no getopt -- HANDOFF.md sec 7). Control only: parse
 * options, load the file, call the parsers to fill structs, hand the
 * structs to report.c to format (text or JSON, HANDOFF.md sec 8). -d is
 * real only in the WITH_DISASM build (phase 5 seam); in the default build
 * it stays a reserved no-op with a clear message. */
#include <stdio.h>
#include "saxi.h"
#include "stfile.h"
#include "header.h"
#include "reloc.h"
#include "symbols.h"
#include "compiler.h"
#include "disasm.h"
#include "report.h"

static void print_help(const char *prog)
{
    printf("usage: %s [options] file...\n", prog);
    printf("  -H  header raw values\n");
    printf("  -f  PRGFLAGS decoded\n");
    printf("  -S  segment sizes + computed memory need\n");
    printf("  -s  symbol table (format + listing)\n");
    printf("  -r  relocation table statistics\n");
    printf("  -c  compiler/linker heuristic\n");
    printf("  -j  JSON output instead of text\n");
    printf("  -h  this help\n");
    printf("  no aspect options: print everything above (never -d, opt-in only)\n");
#ifdef WITH_DISASM
    printf("  -d  disassemble TEXT segment (placeholder walk; opt-in only)\n");
#else
    printf("  -d  disassembly -- requires the WITH_DISASM build (reserved here)\n");
#endif
}

/* Loads + parses one file, reports the requested sections, returns the
 * exit code this single file warrants (0..3). */
static int process_file(const char *path, int opt_H, int opt_f, int opt_S,
                         int opt_s, int opt_r, int opt_c, int opt_d,
                         int opt_j)
{
    st_file_t f;
    saxi_header_t h;
    saxi_symtab_t symtab;
    saxi_reloc_t reloc;
    saxi_compiler_t comp;
    int need_symtab;
    report_data_t d;
    int rc;

    if (st_load(path, &f) != 0) {
        fprintf(stderr, "%s: cannot open/read file\n", path);
        return SAXI_ERR_UNREADABLE;
    }

    parse_header(f.buf, f.len, &h);

    if (h.header_too_short) {
        fprintf(stderr, "%s: file too short for a 28-byte header (%lu "
                        "byte(s)) -- structurally corrupt\n",
                path, (unsigned long) f.len);
        st_free(&f);
        return SAXI_ERR_CORRUPT;
    }

    if (h.bad_magic) {
        fprintf(stderr, "%s: bad magic 0x%04X (expected 0x601A) -- not a "
                        "GEMDOS executable\n", path, h.magic);
        rc = SAXI_ERR_BADMAGIC;
    } else if (h.corrupt) {
        fprintf(stderr, "%s: header claims more data (28+tsize+dsize+"
                        "ssize) than the file contains -- structurally "
                        "corrupt\n", path);
        rc = SAXI_ERR_CORRUPT;
    } else {
        rc = SAXI_OK;
    }

    /* The compiler heuristic reads the symbol table, so parse it whenever
     * either -s or -c is set (but list it only under -s). */
    need_symtab = opt_s || opt_c;
    if (need_symtab) {
        parse_symbols(f.buf, f.len, &h, &symtab);
    }
    if (opt_r) {
        parse_reloc(f.buf, f.len, &h, &reloc);
    }
    if (opt_c) {
        parse_compiler(&h, &symtab, &comp);
    }

    d.path = path;
    d.h = &h;
    d.symtab = opt_s ? &symtab : NULL;
    d.reloc = opt_r ? &reloc : NULL;
    d.compiler = opt_c ? &comp : NULL;
    d.opt_H = opt_H;
    d.opt_f = opt_f;
    d.opt_S = opt_S;
    d.opt_s = opt_s;
    d.opt_r = opt_r;
    d.opt_c = opt_c;
#ifdef WITH_DISASM
    d.opt_d = opt_d;
    d.buf = f.buf;
    d.len = f.len;
#else
    (void) opt_d; /* not available in this build, see print_help/main() */
#endif

    if (opt_j) {
        report_json(stdout, &d);
    } else {
        report_text(stdout, &d);
    }

    if (need_symtab) {
        free_symbols(&symtab);
    }
    st_free(&f);
    return rc;
}

int main(int argc, char **argv)
{
    int opt_H = 0, opt_f = 0, opt_S = 0, opt_s = 0, opt_r = 0, opt_c = 0;
    int opt_d = 0;
    int opt_j = 0;
    int opt_h = 0;
    int any_flag = 0;
    int nfiles = 0;
    int worst = SAXI_OK;
    int i;

    for (i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] == '-' && a[1] != '\0') {
            int j;
            for (j = 1; a[j] != '\0'; j++) {
                switch (a[j]) {
                    case 'H': opt_H = 1; any_flag = 1; break;
                    case 'f': opt_f = 1; any_flag = 1; break;
                    case 'S': opt_S = 1; any_flag = 1; break;
                    case 's': opt_s = 1; any_flag = 1; break;
                    case 'r': opt_r = 1; any_flag = 1; break;
                    case 'c': opt_c = 1; any_flag = 1; break;
                    case 'j': opt_j = 1; break; /* mode, not an aspect */
                    case 'h': opt_h = 1; any_flag = 1; break;
                    /* opt-in only, never part of the no-flags default-all
                     * set; real in the WITH_DISASM build, reserved no-op
                     * (with a stderr note) otherwise -- see below */
                    case 'd':
                        opt_d = 1;
                        any_flag = 1;
                        break;
                    default:
                        fprintf(stderr, "%s: unknown option -%c\n",
                                argv[0], a[j]);
                        return SAXI_ERR_UNREADABLE;
                }
            }
        } else {
            nfiles++;
        }
    }

    if (opt_h) {
        print_help(argv[0]);
        return SAXI_OK;
    }

    if (nfiles == 0) {
        fprintf(stderr, "usage: %s [options] file...  (-h for help)\n",
                argv[0]);
        return SAXI_ERR_UNREADABLE;
    }

    if (!any_flag) {
        /* no aspect options at all: report everything -- except -d, which
         * is opt-in only even in the WITH_DISASM build (HANDOFF sec 7) */
        opt_H = opt_f = opt_S = opt_s = opt_r = opt_c = 1;
    }

#ifndef WITH_DISASM
    if (opt_d) {
        fprintf(stderr, "%s: -d (disassembly) requires the WITH_DISASM "
                        "build; ignoring\n", argv[0]);
    }
#endif

    for (i = 1; i < argc; i++) {
        int rc;
        if (argv[i][0] == '-' && argv[i][1] != '\0') {
            continue;
        }
        rc = process_file(argv[i], opt_H, opt_f, opt_S, opt_s, opt_r, opt_c,
                          opt_d, opt_j);
        if (rc > worst) {
            worst = rc;
        }
    }

    return worst;
}
