/* stfile.c -- see stfile.h */
#include "stfile.h"
#include <stdio.h>
#include <stdlib.h>

int st_load(const char *path, st_file_t *out)
{
    FILE *fp;
    long sz;
    size_t got;

    out->buf = NULL;
    out->len = 0;

    fp = fopen(path, "rb");
    if (fp == NULL) {
        return 1;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return 1;
    }
    sz = ftell(fp);
    if (sz < 0) {
        fclose(fp);
        return 1;
    }
    if (fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return 1;
    }

    if (sz == 0) {
        /* empty file: valid load, zero-length buffer */
        fclose(fp);
        out->buf = NULL;
        out->len = 0;
        return 0;
    }

    out->buf = malloc((size_t) sz);
    if (out->buf == NULL) {
        fclose(fp);
        return 1;
    }

    got = fread(out->buf, 1, (size_t) sz, fp);
    fclose(fp);

    if (got != (size_t) sz) {
        free(out->buf);
        out->buf = NULL;
        out->len = 0;
        return 1;
    }

    out->len = (size_t) sz;
    return 0;
}

void st_free(st_file_t *f)
{
    if (f->buf != NULL) {
        free(f->buf);
    }
    f->buf = NULL;
    f->len = 0;
}

int be32_at(const unsigned char *buf, size_t len, size_t off, u32 *out)
{
    if (off > len || len - off < 4) {
        return 1;
    }
    *out = BE32(buf + off);
    return 0;
}

int be16_at(const unsigned char *buf, size_t len, size_t off, u16 *out)
{
    if (off > len || len - off < 2) {
        return 1;
    }
    *out = BE16(buf + off);
    return 0;
}
