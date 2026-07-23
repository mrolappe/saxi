/* saxi.h -- shared types, BE macros, parsed-info structs, exit codes.
 * See HANDOFF.md sections 2-4 for the spec this implements. */
#ifndef SAXI_H
#define SAXI_H

#include <stddef.h> /* size_t */

/* --- C89/C99 type shim (HANDOFF.md sec 2) --- */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 199901L
#include <stdint.h>
typedef uint32_t u32;
typedef uint16_t u16;
typedef unsigned char u8;
#else
typedef unsigned long u32;
typedef unsigned short u16;
typedef unsigned char u8;
#endif

/* Big-endian byte assembly, masked to the exact width regardless of how
 * wide u32/u16 actually are on this platform (unsigned long/short can be
 * wider than 32/16 bits in C89 -- HANDOFF.md sec 2 "Fallstrick").
 * Semantically identical to the macro in HANDOFF.md; parens rebalanced. */
#define BE32(p) \
    ((u32) ( (((u32)(p)[0] << 24) | ((u32)(p)[1] << 16) \
            | ((u32)(p)[2] <<  8) |  (u32)(p)[3]) & 0xFFFFFFFFUL))

#define BE16(p) \
    ((u16) ((((u32)(p)[0] << 8) | (u32)(p)[1]) & 0xFFFFUL))

/* --- exit codes (HANDOFF.md sec 7) --- */
enum {
    SAXI_OK            = 0, /* all good */
    SAXI_ERR_UNREADABLE= 1, /* file could not be opened/read */
    SAXI_ERR_BADMAGIC  = 2, /* not a GEMDOS executable */
    SAXI_ERR_CORRUPT   = 3  /* structurally corrupt (incl. too short) */
};

/* --- PRGFLAGS known-bit mask (HANDOFF.md sec 4): bits 0-2 and 4-7.
 * bit 3 and bits 8-31 are reserved/unknown and surfaced raw. */
#define PRGFLAGS_KNOWN_MASK 0x000000F7UL

/* --- parsed header info --- */
typedef struct {
    /* raw fields, in file order (HANDOFF.md sec 3) */
    u16 magic;
    u32 tsize;
    u32 dsize;
    u32 bsize;
    u32 ssize;
    u32 reserved;
    u32 prgflags;
    u16 absflag;

    /* derived / diagnostic fields */
    size_t filesize;
    size_t trailing_bytes;  /* reloc table or appended overlay data */
    int header_too_short;   /* file shorter than 28 bytes -> exit 3 */
    int bad_magic;          /* magic != 0x601A -> exit 2 */
    int corrupt;            /* 28+tsize+dsize+ssize > filesize -> exit 3 */
    int reserved_nonzero;   /* oddity, not an error */

    /* PRGFLAGS decoded (HANDOFF.md sec 4) */
    int prg_fastload;       /* bit 0 */
    int prg_ttram_load;     /* bit 1 */
    int prg_malloc_ttram;   /* bit 2 */
    u32 prg_mint_prot;      /* bits 4-7, 0..15 */
    u32 prg_unknown;        /* raw value of remaining/unknown bits */
} saxi_header_t;

/* --- relocation table info (HANDOFF.md sec 6) --- */
typedef struct {
    int applicable;         /* absflag == 0; if 0, table not evaluated */
    int truncated;          /* file ends before the table could be fully
                                read: missing first LONG, or the byte
                                stream ran off the end without hitting a
                                0x00 terminator */
    u32 first_offset;       /* the first LONG read; 0 == no relocations */
    unsigned long count;    /* fixups found (0x01 long-jumps don't count) */
    u32 min_offset;
    u32 max_offset;
    unsigned long bad_count; /* fixups violating "even, within TEXT+DATA" */
    int plausible;          /* bad_count == 0 */
} saxi_reloc_t;

/* --- symbol table info (HANDOFF.md sec 5) --- */
enum {
    SAXI_SYMFMT_UNKNOWN = 0, /* ssize % 14 != 0: not DRI/GST-shaped */
    SAXI_SYMFMT_DRI     = 1,
    SAXI_SYMFMT_GST     = 2  /* DRI + 0x0048 name-continuation entries */
};

/* Cap on the escaped/joined display name (HANDOFF sec 5: "Namen defensiv
 * behandeln" -- escaping can expand one raw byte to 4 chars, \xNN). */
#define SAXI_SYMNAME_MAX 64

typedef struct {
    char name[SAXI_SYMNAME_MAX + 1]; /* NUL-terminated, escaped, trimmed */
    u16 type;    /* raw type word of the symbol's defining entry */
    u32 value;
    int defined, equated, global, eq_register, external,
        data_rel, text_rel, bss_rel;
} saxi_symbol_t;

typedef struct {
    int format;                 /* SAXI_SYMFMT_* */
    size_t raw_size;            /* ssize, always set regardless of format */
    size_t entry_count;         /* raw 14-byte entries actually scanned */
    size_t continuation_count;  /* GST 0x0048 entries folded into names */
    size_t symbol_count;        /* real symbols in symbols[] */
    int truncated;              /* fewer entries present than ssize implied */
    saxi_symbol_t *symbols;     /* malloc'd, symbol_count entries, or NULL */
} saxi_symtab_t;

/* --- compiler/linker heuristic (HANDOFF sec 7 "-c", REFERENZ sec 4) ---
 * Inherently unreliable: this is a *guess* with a confidence level and the
 * evidence it rests on, never a definitive identification. */
enum {
    SAXI_CONF_NONE   = 0, /* no usable evidence -- guess stays "unknown" */
    SAXI_CONF_LOW    = 1,
    SAXI_CONF_MEDIUM = 2,
    SAXI_CONF_HIGH   = 3
};

#define SAXI_COMPILER_GUESS_MAX 64
#define SAXI_COMPILER_EVIDENCE_MAX 8

typedef struct {
    char guess[SAXI_COMPILER_GUESS_MAX + 1]; /* human-readable toolchain guess */
    int confidence;                          /* SAXI_CONF_* */
    size_t evidence_count;
    /* static string literals owned by compiler.c -- never freed, never
     * mutated; the report just prints them. */
    const char *evidence[SAXI_COMPILER_EVIDENCE_MAX];
} saxi_compiler_t;

#endif /* SAXI_H */
