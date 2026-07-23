/* stfile.h -- load a whole file into memory, plus bounds-checked
 * big-endian accessors. This is the single choke point every other
 * module must read multi-byte values through (HANDOFF.md sec 8/9). */
#ifndef STFILE_H
#define STFILE_H

#include "saxi.h"

typedef struct {
    unsigned char *buf;
    size_t len;
} st_file_t;

/* Load path fully into a malloc'd buffer. Returns 0 on success, nonzero
 * if the file cannot be opened/read/allocated (caller maps to exit 1). */
int st_load(const char *path, st_file_t *out);

/* Frees buf and zeroes the struct. Safe to call on an already-freed or
 * zeroed struct. */
void st_free(st_file_t *f);

/* Bounds-checked big-endian reads. Return 0 and fill *out on success;
 * return nonzero (and leave *out untouched) if off+width > len. Never
 * read past len regardless of what off/width claim. */
int be32_at(const unsigned char *buf, size_t len, size_t off, u32 *out);
int be16_at(const unsigned char *buf, size_t len, size_t off, u16 *out);

#endif /* STFILE_H */
