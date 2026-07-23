/* compiler.c -- see compiler.h. Evidence-based, confidence-rated guess at
 * the toolchain that produced the file (REFERENZ.md sec 4).
 *
 * The reliable practical signals are the symbol-table format (DRI vs. the
 * GST/GNU extended long-name format) and a handful of documented marker
 * symbols. The strongest is GCC's per-compilation-unit assembler marker
 * (gcc2_compiled. / ___gnu_compiled_c) -- unambiguous when present.
 *
 * ponytail: startup-code byte-signature fingerprinting (the other axis
 * named in REFERENZ sec 4) is deliberately NOT done here -- it would need
 * verified reference binaries per toolchain to calibrate against, which we
 * don't have. Add it as a buf/len-taking pass when such test material
 * exists; until then guessing from unverified byte patterns would produce
 * confident wrong answers, the worst outcome for a heuristic. */
#include "compiler.h"
#include <string.h>

static void set_guess(saxi_compiler_t *c, const char *g, int conf)
{
    strncpy(c->guess, g, SAXI_COMPILER_GUESS_MAX);
    c->guess[SAXI_COMPILER_GUESS_MAX] = '\0';
    c->confidence = conf;
}

static void add_evidence(saxi_compiler_t *c, const char *e)
{
    if (c->evidence_count < SAXI_COMPILER_EVIDENCE_MAX) {
        c->evidence[c->evidence_count++] = e;
    }
}

/* Case-sensitive substring match over every listed symbol name. Names are
 * already NUL-terminated and length-capped by symbols.c. */
static int symbols_contain(const saxi_symtab_t *s, const char *needle)
{
    size_t i;
    if (s == NULL) {
        return 0;
    }
    for (i = 0; i < s->symbol_count; i++) {
        if (strstr(s->symbols[i].name, needle) != NULL) {
            return 1;
        }
    }
    return 0;
}

int parse_compiler(const saxi_header_t *h, const saxi_symtab_t *symtab,
                   saxi_compiler_t *out)
{
    int have_syms;

    memset(out, 0, sizeof(*out));
    set_guess(out, "unknown", SAXI_CONF_NONE);

    have_syms = (symtab != NULL && symtab->symbol_count > 0);

    /* Weak corroborating signal (recorded regardless of the final guess):
     * a MiNT memory-protection mode in PRGFLAGS implies a MiNT-aware build. */
    if (h->prg_mint_prot != 0) {
        add_evidence(out, "PRGFLAGS carry a MiNT memory-protection mode");
    }

    /* Strongest signal: GCC's per-unit assembler marker symbol. */
    if (symbols_contain(symtab, "gcc2_compiled") ||
        symbols_contain(symtab, "gnu_compiled")) {
        add_evidence(out, "GCC marker symbol present "
                          "(gcc2_compiled. / ___gnu_compiled_c)");
        set_guess(out, "GCC (m68k-atari-mint)", SAXI_CONF_HIGH);
        return 0;
    }

    /* No listable symbols: the main evidence source is gone. */
    if (!have_syms) {
        if (h->ssize == 0) {
            add_evidence(out, "no symbol table (stripped): "
                              "primary evidence unavailable");
        } else {
            add_evidence(out, "symbol table present but no symbols to inspect");
        }
        return 0;
    }

    if (symtab->format == SAXI_SYMFMT_UNKNOWN) {
        add_evidence(out, "symbol table format unrecognized "
                          "(not DRI/GST-shaped)");
        return 0;
    }

    if (symtab->format == SAXI_SYMFMT_GST) {
        add_evidence(out, "GST-extended (long-name) symbol format");
        set_guess(out, "GNU/extended-symbol toolchain (likely GCC or vlink)",
                  SAXI_CONF_MEDIUM);
        return 0;
    }

    /* DRI-standard symbol format: shared by the entire classic lineage
     * (Alcyon/DRI C, Pure/Turbo C, Lattice C, AHCC, ...). Can't be narrowed
     * further without startup-code fingerprints -- see the file header. */
    add_evidence(out, "DRI-standard symbol format");
    set_guess(out, "DRI-family toolchain (Alcyon/Pure C/Lattice/AHCC)",
              SAXI_CONF_LOW);
    return 0;
}
