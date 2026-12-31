/* Decoder for the fogg FreeArc method: outer literal and BALR2 blocks, then tagged Ogg restoration.
   The balrogg Vorbis blocks are decoded by balrogg 1.5, with its small memory-output patch. */
#include "fogg.h"
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

extern _Thread_local jmp_buf *blr_bail_jmp;
extern uint8_t *vb_unpack_mem(const uint8_t *in, size_t inlen, size_t *outlen);

#define ESC_MARK_LEN 16
static const uint8_t ESC_MARK[ESC_MARK_LEN] = { 0x89,'W','W','O','G','G','R','T',0x1a,0x0d,0x0a,0xd4,0x7b,0x31,0xe6,0x92 };
static const uint8_t BAL_MARK[ESC_MARK_LEN] = { 0x89,'W','W','B','A','L','R','2',0x1a,0x0d,0x0a,0xa7,0x65,0x03,0x91,0xc8 };

typedef struct {
    fogg_read_fn rd; void *rdctx;
    uint8_t *buf; size_t pos, len, cap;
    int eof;
} In;

typedef struct Cache Cache;

typedef struct {
    jmp_buf jmp;
    fogg_write_fn wr; void *wrctx;
    uint8_t *obuf; size_t olen, ocap;
    uint8_t *sbuf; size_t slen, scap;
    Cache *cache;
} Dec;

typedef struct { uint8_t *data; size_t len; uint64_t off; int spilled; } Cent;
struct Cache {
    Cent *v; size_t n, cap;
    size_t resident;
    FILE *spill; uint64_t spill_off;
};

static void fail(Dec *d, const char *fmt, ...) {
    va_list ap;
    fputs("fogg: ", stderr);
    va_start(ap, fmt); vfprintf(stderr, fmt, ap); va_end(ap);
    fputc('\n', stderr);
    longjmp(d->jmp, 1);
}

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t rd64(const uint8_t *p) { uint64_t v = 0; for (int i = 0; i < 8; i++) v |= (uint64_t)p[i] << (8 * i); return v; }

static void out_flush(Dec *d) {
    if (!d->olen) return;
    if (d->wr(d->wrctx, d->obuf, (unsigned long)d->olen) != 0) fail(d, "cannot write output");
    d->olen = 0;
}

static void out_write(Dec *d, const uint8_t *p, size_t n) {
    if (!n) return;
    const size_t CAP = (size_t)1 << 20;
    if (n >= CAP / 2) {
        out_flush(d);
        if (d->wr(d->wrctx, p, (unsigned long)n) != 0) fail(d, "cannot write output");
        return;
    }
    if (!d->obuf) {
        d->obuf = malloc(CAP);
        if (!d->obuf) fail(d, "out of memory");
        d->ocap = CAP;
    }
    if (d->olen + n > d->ocap) out_flush(d);
    memcpy(d->obuf + d->olen, p, n);
    d->olen += n;
}

/* ---- stage 2: literals, escaped payloads and tagged Ogg streams ------------------------------------------------ */

static void s2_drop(Dec *d, size_t n) {
    if (n >= d->slen) { d->slen = 0; return; }
    memmove(d->sbuf, d->sbuf + n, d->slen - n);
    d->slen -= n;
}

static void s2_append(Dec *d, const uint8_t *p, size_t n);

static int page_avail(const uint8_t *p, size_t avail, size_t *plen, unsigned *nseg) {
    if (avail < 27) return 0;
    if (memcmp(p, "OggS", 4) != 0 || p[4] != 0) return -1;
    unsigned ns = p[26];
    if (avail < 27 + ns) return 0;
    size_t total = 27 + ns;
    for (unsigned i = 0; i < ns; i++) total += p[27 + i];
    if (total > avail) return 0;
    *plen = total; *nseg = ns;
    return 1;
}

/* Returns 1 tagged stream (total set), 0 not tagged, 2 need more bytes. */
static int detect_tagged(const uint8_t *b, size_t len, int eof, size_t *total) {
    size_t pos = 0, curlen = 0, curcap = 0;
    uint8_t *cur = NULL;
    int packets = 0, ident = 0, has_tag = 0;
    while (1) {
        if (pos >= len) { free(cur); return eof ? 0 : 2; }
        if (pos > ((size_t)1 << 30)) { free(cur); return 0; }
        size_t plen; unsigned ns;
        int r = page_avail(b + pos, len - pos, &plen, &ns);
        if (r < 0) { free(cur); return 0; }
        if (r == 0) { free(cur); return eof ? 0 : 2; }
        const uint8_t *pg = b + pos;
        if (pos == 0 && (pg[5] & 3) != 2) { free(cur); return 0; }
        size_t at = 27 + ns;
        for (unsigned i = 0; i < ns; i++) {
            unsigned l = pg[27 + i];
            if (packets < 2) {
                if (curlen + l > curcap) {
                    size_t cap = curcap ? curcap * 2 : 1024;
                    while (cap < curlen + l) cap *= 2;
                    uint8_t *n = realloc(cur, cap);
                    if (!n) { free(cur); return 0; }
                    cur = n; curcap = cap;
                }
                if (l) memcpy(cur + curlen, pg + at, l);
                curlen += l;
            }
            at += l;
            if (l < 255) {
                if (packets == 0) {
                    if (curlen != 30 || cur[0] != 1 || memcmp(cur + 1, "vorbis", 6) != 0) { free(cur); return 0; }
                    ident = 1;
                } else if (packets == 1) {
                    for (size_t k = 0; k + 12 <= curlen; k++)
                        if (memcmp(cur + k, "FSB5_RT_V1=", 11) == 0 || memcmp(cur + k, "WWISE_RT_V1=", 12) == 0) {
                            has_tag = 1; break;
                        }
                }
                packets++; curlen = 0;
            }
        }
        pos += plen;
        if (pg[5] & 4) {
            int ok = packets >= 2 && ident && has_tag;
            free(cur);
            if (ok) { *total = pos; return 1; }
            return 0;
        }
    }
}

/* Returns 1 plain Ogg stream (total set), 0 not one, 2 need more bytes. */
static int detect_plain(const uint8_t *b, size_t len, int eof, size_t *total) {
    size_t pos = 0, curlen = 0, curcap = 0;
    uint8_t *cur = NULL;
    uint32_t serial = 0, seq = 0;
    int packets = 0, tail = 0, first = 1;
    while (1) {
        if (pos >= len) { free(cur); return eof ? 0 : 2; }
        size_t plen; unsigned ns;
        int r = page_avail(b + pos, len - pos, &plen, &ns);
        if (r < 0) { free(cur); return 0; }
        if (r == 0) { free(cur); return eof ? 0 : 2; }
        const uint8_t *pg = b + pos;
        uint8_t flags = pg[5];
        if (flags >= 8) { free(cur); return 0; }
        if (first) {
            if ((flags & 3) != 2 || rd32(pg + 18) != 0) { free(cur); return 0; }
            serial = rd32(pg + 14);
        } else {
            if ((flags & 2) || rd32(pg + 14) != serial || rd32(pg + 18) != seq ||
                (flags & 1) != (tail ? 1 : 0)) { free(cur); return 0; }
        }
        if (fogg_ogg_page_crc(pg, plen) != rd32(pg + 22)) { free(cur); return 0; }
        size_t at = 27 + ns;
        for (unsigned i = 0; i < ns; i++) {
            unsigned l = pg[27 + i];
            if (packets == 0) {
                if (curlen + l > curcap) {
                    size_t cap = curcap ? curcap * 2 : 1024;
                    while (cap < curlen + l) cap *= 2;
                    uint8_t *n = realloc(cur, cap);
                    if (!n) { free(cur); return 0; }
                    cur = n; curcap = cap;
                }
                if (l) memcpy(cur + curlen, pg + at, l);
                curlen += l;
            }
            at += l;
            tail = (l == 255);
            if (l < 255) {
                packets++;
                if (packets == 1) {
                    if (curlen != 30 || cur[0] != 1 || memcmp(cur + 1, "vorbis", 6) != 0 ||
                        rd32(cur + 7) != 0 || cur[11] == 0 || rd32(cur + 12) == 0 || (cur[29] & 1) == 0) {
                        free(cur); return 0;
                    }
                    free(cur); cur = NULL; curlen = curcap = 0;
                }
            }
        }
        pos += plen; seq++; first = 0;
        if (flags & 4) {
            free(cur);
            if (!tail && packets > 2) { *total = pos; return 1; }
            return 0;
        }
    }
}

static void s2_step(Dec *d, int eof) {
    size_t off = 0;
    while (off < d->slen) {
        uint8_t *b = d->sbuf + off;
        size_t len = d->slen - off;
        if (b[0] != 0x89 && b[0] != 'O') {
            const uint8_t *p1 = memchr(b, 0x89, len), *p2 = memchr(b, 'O', len);
            size_t n = len;
            if (p1 && (size_t)(p1 - b) < n) n = (size_t)(p1 - b);
            if (p2 && (size_t)(p2 - b) < n) n = (size_t)(p2 - b);
            out_write(d, b, n);
            off += n;
            continue;
        }
        if (b[0] == 0x89) {
            if (len < 16) {
                if (!eof) break;
                out_write(d, b, 1); off++; continue;
            }
            if (memcmp(b, ESC_MARK, 16) == 0) {
                if (len < 28) { if (!eof) break; fail(d, "truncated escape header"); }
                uint64_t size = rd64(b + 16);
                if (size > ((uint64_t)1 << 40) || size > (uint64_t)SIZE_MAX - 28) fail(d, "invalid escape size");
                size_t total = 28 + (size_t)size;
                if (len < total) { if (!eof) break; fail(d, "truncated escape payload"); }
                if (fogg_ogg_crc(b + 28, (size_t)size) != rd32(b + 24)) fail(d, "escape CRC mismatch");
                out_write(d, b + 28, (size_t)size);
                off += total;
                continue;
            }
            out_write(d, b, 1); off++; continue;
        }
        /* b[0] == 'O' */
        if (len < 4) {
            if (!eof) break;
            out_write(d, b, 1); off++; continue;
        }
        if (memcmp(b, "OggS", 4) != 0) {
            out_write(d, b, 1); off++; continue;
        }
        size_t total = 0;
        int t = detect_tagged(b, len, eof, &total);
        if (t == 2) break;
        if (t == 1) {
            uint8_t *rest = NULL; size_t rlen = 0;
            if (fogg_restore_tagged(b, total, (size_t)1 << 29, &rest, &rlen) < 0) fail(d, "tagged Ogg restoration failed");
            out_write(d, rest, rlen);
            free(rest);
            off += total;
            continue;
        }
        int p = detect_plain(b, len, eof, &total);
        if (p == 2) break;
        if (p == 1) {
            out_write(d, b, total);
            off += total;
            continue;
        }
        out_write(d, b, 1); off++;
    }
    if (off) s2_drop(d, off);
}
static void s2_append(Dec *d, const uint8_t *p, size_t n) {
    if (!n) return;
    if (d->slen + n > d->scap) {
        size_t cap = d->scap ? d->scap : 65536;
        while (cap < d->slen + n) cap *= 2;
        uint8_t *b = realloc(d->sbuf, cap);
        if (!b) fail(d, "out of memory");
        d->sbuf = b; d->scap = cap;
    }
    memcpy(d->sbuf + d->slen, p, n);
    d->slen += n;
    s2_step(d, 0);
}

/* ---- cache of BALR2 dedup definitions ------------------------------------------------------------------------- */

static void cache_open_spill(Dec *d, Cache *c) {
    (void)d;
    if (c->spill) return;
    const char *dir = getenv("TMPDIR");
    if (!dir || !*dir) dir = ".";
    size_t dl = strlen(dir);
    char *path = malloc(dl + 32);
    if (!path) return;
    snprintf(path, dl + 32, "%s/fogg-XXXXXX", dir);
    int fd = mkstemp(path);
    if (fd >= 0) {
        c->spill = fdopen(fd, "w+b");
        unlink(path);
        if (!c->spill) close(fd);
    }
    free(path);
}

static void cache_reset(Cache *c) {
    for (size_t i = 0; i < c->n; i++) free(c->v[i].data);
    free(c->v); c->v = NULL; c->n = c->cap = 0; c->resident = 0;
    if (c->spill) { fflush(c->spill); fseeko(c->spill, 0, SEEK_SET); c->spill_off = 0; }
}

static void cache_free(Cache *c) {
    cache_reset(c);
    if (c->spill) fclose(c->spill);
    c->spill = NULL;
}

static void cache_def(Dec *d, const uint8_t *p, size_t len, uint64_t id) {
    Cache *c = d->cache;
    if (id == 1) cache_reset(c);
    if (id == 0 || id > ((uint64_t)1 << 24) || id != c->n + 1) fail(d, "dedup definition out of order");
    if (c->n == c->cap) {
        size_t cap = c->cap ? c->cap * 2 : 64;
        Cent *v = realloc(c->v, cap * sizeof *v);
        if (!v) fail(d, "out of memory");
        c->v = v; c->cap = cap;
    }
    Cent *e = &c->v[c->n++];
    memset(e, 0, sizeof *e); e->len = len;
    const size_t CACHE_LIMIT = (size_t)16 << 20;
    int spill = len > ((size_t)32 << 20) || c->resident + len > CACHE_LIMIT;
    if (spill) cache_open_spill(d, c);
    if (spill && c->spill) {
        if (fseeko(c->spill, (off_t)c->spill_off, SEEK_SET) != 0 || (len && fwrite(p, 1, len, c->spill) != len))
            fail(d, "cannot write dedup cache");
        e->off = c->spill_off; c->spill_off += len; e->spilled = 1;
        return;
    }
    e->data = malloc(len ? len : 1);
    if (!e->data) fail(d, "out of memory");
    if (len) memcpy(e->data, p, len);
    c->resident += len;
}

static void cache_ref(Dec *d, uint64_t id, uint64_t off, uint64_t len) {
    Cache *c = d->cache;
    if (id == 0 || id > c->n) fail(d, "dedup unknown reference");
    Cent *e = &c->v[id - 1];
    if (off > e->len || len > e->len - off) fail(d, "dedup reference size mismatch");
    if (!e->spilled) {
        s2_append(d, e->data + off, (size_t)len);
        return;
    }
    uint8_t tmp[262144];
    if (fseeko(c->spill, (off_t)(e->off + off), SEEK_SET) != 0) fail(d, "cannot read dedup cache");
    uint64_t left = len;
    while (left) {
        size_t take = left > sizeof tmp ? sizeof tmp : (size_t)left;
        if (fread(tmp, 1, take, c->spill) != take) fail(d, "cannot read dedup cache");
        s2_append(d, tmp, take);
        left -= take;
    }
}

/* ---- stage 1: outer fogg stream ------------------------------------------------------------------------------- */

static int in_fill(Dec *d, In *in) {
    if (in->eof) return 0;
    if (in->pos) {
        if (in->pos < in->len) memmove(in->buf, in->buf + in->pos, in->len - in->pos);
        in->len -= in->pos; in->pos = 0;
    }
    if (in->len == in->cap) {
        size_t cap = in->cap ? in->cap * 2 : 1 << 20;
        uint8_t *b = realloc(in->buf, cap);
        if (!b) fail(d, "out of memory");
        in->buf = b; in->cap = cap;
    }
    long got = in->rd(in->rdctx, in->buf + in->len, (unsigned long)(in->cap - in->len));
    if (got < 0) fail(d, "cannot read input");
    if (got == 0) { in->eof = 1; return 0; }
    in->len += (size_t)got;
    return 1;
}

static int in_ensure(Dec *d, In *in, size_t need) {
    if (in->len - in->pos >= need) return 1;
    if (in->pos) {
        if (in->pos < in->len) memmove(in->buf, in->buf + in->pos, in->len - in->pos);
        in->len -= in->pos; in->pos = 0;
    }
    if (in->cap < need) {
        size_t cap = in->cap ? in->cap : 1 << 20;
        while (cap < need) cap *= 2;
        uint8_t *b = realloc(in->buf, cap);
        if (!b) fail(d, "out of memory");
        in->buf = b; in->cap = cap;
    }
    while (in->len < need) {
        if (in->eof) return 0;
        long got = in->rd(in->rdctx, in->buf + in->len, (unsigned long)(in->cap - in->len));
        if (got < 0) fail(d, "cannot read input");
        if (got == 0) { in->eof = 1; return in->len >= need; }
        in->len += (size_t)got;
    }
    return 1;
}

static uint8_t *balrogg_decode(Dec *d, const uint8_t *p, size_t n, size_t *outlen) {
    jmp_buf jb;
    jmp_buf *prev = blr_bail_jmp;
    if (setjmp(jb)) {
        blr_bail_jmp = prev;
        fail(d, "balrogg decode failed");
    }
    blr_bail_jmp = &jb;
    size_t len = 0;
    uint8_t *out = vb_unpack_mem(p, n, &len);
    blr_bail_jmp = prev;
    *outlen = len;
    return out;
}

static void apply_layout(Dec *d, const uint8_t *lay, size_t laylen,
                         const uint8_t *exp, size_t explen) {
    size_t at = 0, cur = 0;
    while (at < laylen) {
        uint8_t typ = lay[at++];
        if (typ == 0) {
            if (laylen - at < 8) fail(d, "short dedup literal");
            uint64_t ln = rd64(lay + at); at += 8;
            if (ln > laylen - at) fail(d, "short dedup literal");
            s2_append(d, lay + at, (size_t)ln);
            at += (size_t)ln;
        } else if (typ == 2) {
            if (laylen - at < 24) fail(d, "short dedup layout");
            uint64_t id = rd64(lay + at), skip = rd64(lay + at + 8), ln = rd64(lay + at + 16);
            at += 24;
            if (ln == 0) fail(d, "empty dedup slice");
            if (skip > explen - cur || ln > explen - cur - skip) fail(d, "dedup definition exceeds Ogg chain");
            s2_append(d, exp + cur + skip, (size_t)ln);
            cache_def(d, exp + cur, (size_t)(skip + ln), id);
            cur += (size_t)(skip + ln);
        } else if (typ == 3) {
            if (laylen - at < 24) fail(d, "short dedup layout");
            uint64_t id = rd64(lay + at), off = rd64(lay + at + 8), ln = rd64(lay + at + 16);
            at += 24;
            if (ln == 0) fail(d, "empty dedup slice");
            cache_ref(d, id, off, ln);
        } else fail(d, "unknown dedup layout entry");
    }
    if (cur != explen) fail(d, "unused dedup Ogg data");
}

static void handle_balr2(Dec *d, In *in, size_t *consumed) {
    if (!in_ensure(d, in, 64)) fail(d, "truncated balrogg block header");
    const uint8_t *p = in->buf + in->pos;
    uint32_t ver = rd32(p + 16), level = rd32(p + 20);
    uint64_t u4 = rd64(p + 24), u5 = rd64(p + 32), u6 = rd64(p + 40);
    int ok = (ver == 1 || ver == 2) && level < 10 && (level != 0 || ver == 2);
    if (!ok) fail(d, "unsupported balrogg block version or level");
    if (fogg_ogg_crc(p, 60) != rd32(p + 60)) fail(d, "balrogg block header CRC mismatch");
    ok = (u4 != 0 || (ver == 2 && level == 0)) && u4 < 0x200000001ULL && u6 < 0x10000001ULL &&
         u5 <= ((uint64_t)-u6 - 0x41);
    if (!ok) fail(d, "invalid balrogg block sizes");
    if (ver == 2 && level == 0 && u4 != u5) fail(d, "invalid raw dedup block size");
    uint64_t total64 = u5 + 0x40 + u6;
    if (total64 > ((uint64_t)1 << 32)) fail(d, "balrogg block is too large");
    size_t total = (size_t)total64;
    if (!in_ensure(d, in, total)) fail(d, "truncated balrogg block payload");
    p = in->buf + in->pos;
    const uint8_t *lay = p + 64;
    const uint8_t *pay = p + 64 + (size_t)u6;
    if (fogg_ogg_crc(lay, (size_t)u6) != rd32(p + 52)) fail(d, "block layout CRC mismatch");
    if (fogg_ogg_crc(pay, (size_t)u5) != rd32(p + 56)) fail(d, "balrogg payload CRC mismatch");
    uint8_t *owned = NULL;
    const uint8_t *exp;
    size_t explen;
    if (ver == 2 && level == 0) {
        exp = pay; explen = (size_t)u5;
    } else {
        owned = balrogg_decode(d, pay, (size_t)u5, &explen);
        exp = owned;
    }
    if (explen != u4) fail(d, "expanded Ogg size mismatch");
    if (fogg_ogg_crc(exp, explen) != rd32(p + 48)) fail(d, "expanded Ogg CRC mismatch");
    apply_layout(d, lay, (size_t)u6, exp, explen);
    free(owned);
    *consumed = total;
}

static void decode_outer(Dec *d, In *in) {
    while (1) {
        if (in->pos == in->len) {
            in->pos = in->len = 0;
            if (!in_fill(d, in)) return;
        }
        uint8_t *b = in->buf;
        size_t avail = in->len - in->pos;
        const uint8_t *h = memchr(b + in->pos, 0x89, avail);
        if (!h) {
            s2_append(d, b + in->pos, avail);
            in->pos = in->len;
            continue;
        }
        size_t i = (size_t)(h - (b + in->pos));
        if (i) {
            s2_append(d, b + in->pos, i);
            in->pos += i;
        }
        if (!in_ensure(d, in, 16)) {
            s2_append(d, in->buf + in->pos, in->len - in->pos);
            in->pos = in->len;
            return;
        }
        const uint8_t *tok = in->buf + in->pos;
        if (memcmp(tok, ESC_MARK, 16) == 0) {
            if (!in_ensure(d, in, 28)) fail(d, "truncated escape header");
            tok = in->buf + in->pos;
            uint64_t size = rd64(tok + 16);
            if (size > ((uint64_t)1 << 40) || size > (uint64_t)SIZE_MAX - 28) fail(d, "invalid escape size");
            size_t total = 28 + (size_t)size;
            if (!in_ensure(d, in, total)) fail(d, "truncated escape body");
            tok = in->buf + in->pos;
            s2_append(d, tok, total);
            in->pos += total;
        } else if (memcmp(tok, BAL_MARK, 16) == 0) {
            size_t consumed = 0;
            handle_balr2(d, in, &consumed);
            in->pos += consumed;
        } else {
            s2_append(d, tok, 1);
            in->pos++;
        }
    }
}
int fogg_decode(fogg_read_fn read, void *read_ctx, fogg_write_fn write, void *write_ctx) {
    Dec d;
    memset(&d, 0, sizeof d);
    d.wr = write; d.wrctx = write_ctx;
    Cache cache;
    memset(&cache, 0, sizeof cache);
    d.cache = &cache;
    In in;
    memset(&in, 0, sizeof in);
    in.rd = read; in.rdctx = read_ctx;
    int rc = 0;
    if (setjmp(d.jmp) == 0) {
        decode_outer(&d, &in);
        s2_step(&d, 1);
        out_flush(&d);
    } else {
        rc = -1;
    }
    free(in.buf);
    free(d.sbuf);
    free(d.obuf);
    cache_free(&cache);
    return rc;
}
