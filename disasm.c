/* disasm.c -- WITH_DISASM build only (HANDOFF.md sec 8). This is the
 * seam's placeholder body: a bounds-checked walk of the TEXT segment that
 * stands in for a real decode. Do NOT grow this into an actual 68k
 * disassembler -- see disasm.h for the Musashi m68kdasm binding point. */
#include "disasm.h"
#include "stfile.h"

void disasm_text(FILE *out, const unsigned char *buf, size_t len,
                  const saxi_header_t *h)
{
    size_t avail = (len > 28) ? (len - 28) : 0;
    size_t tlen = ((size_t) h->tsize < avail) ? (size_t) h->tsize : avail;
    size_t off = 0;

    fprintf(out, "-- disassembly (WITH_DISASM placeholder) --\n");
    if (tlen == 0) {
        fprintf(out, "(no TEXT segment data available)\n");
        return;
    }

    while (off + 2 <= tlen) {
        u16 word;

        /* SEAM: m68kdasm_disassemble(buf + 28 + off, ...) goes here; it
         * would also return the real instruction length to advance by. */
        if (be16_at(buf, len, 28 + off, &word) != 0) {
            break; /* shouldn't happen given tlen's clamp above, but never
                       trust that blindly -- bounds checks stay explicit */
        }
        fprintf(out, "  %08lx: %04x\n", (unsigned long) off,
                (unsigned int) word);
        off += 2;
    }
    if (off < tlen) {
        fprintf(out, "  %08lx: <trailing odd byte, not decoded>\n",
                (unsigned long) off);
    }
}
