/* Ogg pages and Vorbis comments, and the FSB5 and Wwise round-trip recipes that fogg stores in them. */
#include "fogg.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t crc_tab[256];
static int crc_ready;

static void crc_init(void) {
    if (crc_ready) return;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i << 24;
        for (int j = 0; j < 8; j++) c = (c & 0x80000000u) ? (c << 1) ^ 0x04C11DB7u : (c << 1);
        crc_tab[i] = c;
    }
    crc_ready = 1;
}

static uint32_t crc_update(uint32_t c, const uint8_t *p, size_t n) {
    for (size_t i = 0; i < n; i++) c = (c << 8) ^ crc_tab[((c >> 24) ^ p[i]) & 0xff];
    return c;
}

uint32_t fogg_ogg_crc(const uint8_t *data, size_t len) {
    crc_init();
    return crc_update(0, data, len);
}

uint32_t fogg_ogg_page_crc(const uint8_t *page, size_t len) {
    crc_init();
    uint32_t c = 0;
    for (size_t i = 0; i < len; i++) {
        uint8_t b = (i >= 22 && i < 26) ? 0 : page[i];
        c = (c << 8) ^ crc_tab[((c >> 24) ^ b) & 0xff];
    }
    return c;
}

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t rd64(const uint8_t *p) { uint64_t v = 0; for (int i = 0; i < 8; i++) v |= (uint64_t)p[i] << (8 * i); return v; }

static int bad(const char *what) {
    fprintf(stderr, "fogg: %s\n", what);
    return -1;
}

typedef struct { uint8_t *data; size_t len; } Pkt;
typedef struct { Pkt *v; size_t n, cap; } Pkts;

static void pkts_free(Pkts *p) {
    for (size_t i = 0; i < p->n; i++) free(p->v[i].data);
    free(p->v);
    p->v = NULL; p->n = p->cap = 0;
}

static int pkts_add(Pkts *p, uint8_t *data, size_t len) {
    if (p->n == p->cap) {
        size_t cap = p->cap ? p->cap * 2 : 32;
        Pkt *v = realloc(p->v, cap * sizeof *v);
        if (!v) return bad("out of memory");
        p->v = v; p->cap = cap;
    }
    p->v[p->n].data = data; p->v[p->n].len = len; p->n++;
    return 0;
}

/* Parse one whole Ogg stream, strict as FUN_14002ace0: BOS, serial, sequence, CRC, lacing, EOS. */
static int parse_ogg(const uint8_t *buf, size_t len, Pkts *out, size_t *used) {
    memset(out, 0, sizeof *out);
    size_t pos = 0, cur_len = 0, cur_cap = 0;
    uint8_t *cur = NULL;
    uint32_t serial = 0, seq = 0;
    int prev_tail = 0, first = 1, done = 0;
    while (pos < len) {
        if (len - pos < 27) { free(cur); pkts_free(out); return bad("short Ogg page"); }
        const uint8_t *pg = buf + pos;
        if (memcmp(pg, "OggS", 4) != 0 || pg[4] != 0) { free(cur); pkts_free(out); return bad("bad Ogg page"); }
        uint8_t flags = pg[5];
        if (flags >= 8) { free(cur); pkts_free(out); return bad("bad Ogg flags"); }
        unsigned nseg = pg[26];
        if (len - pos < 27 + nseg) { free(cur); pkts_free(out); return bad("short Ogg segments"); }
        size_t plen = 27 + nseg;
        for (unsigned i = 0; i < nseg; i++) plen += pg[27 + i];
        if (plen > len - pos) { free(cur); pkts_free(out); return bad("short Ogg page"); }
        if (first) {
            if ((flags & 3) != 2 || rd32(pg + 18) != 0) { free(cur); pkts_free(out); return bad("expected Ogg BOS"); }
            serial = rd32(pg + 14);
        } else {
            if (flags & 2) { free(cur); pkts_free(out); return bad("unexpected Ogg BOS"); }
            if (rd32(pg + 14) != serial || rd32(pg + 18) != seq) { free(cur); pkts_free(out); return bad("Ogg serial or sequence mismatch"); }
        }
        if ((flags & 1) != (prev_tail ? 1 : 0)) { free(cur); pkts_free(out); return bad("Ogg continuation mismatch"); }
        if (fogg_ogg_page_crc(pg, plen) != rd32(pg + 22)) { free(cur); pkts_free(out); return bad("Ogg CRC mismatch"); }
        size_t at = 27 + nseg;
        for (unsigned i = 0; i < nseg; i++) {
            uint8_t l = pg[27 + i];
            if (cur_len + l > cur_cap) {
                size_t cap = cur_cap ? cur_cap * 2 : 4096;
                while (cap < cur_len + l) cap *= 2;
                uint8_t *n = realloc(cur, cap);
                if (!n) { free(cur); pkts_free(out); return bad("out of memory"); }
                cur = n; cur_cap = cap;
            }
            if (l) memcpy(cur + cur_len, pg + at, l);
            cur_len += l; at += l;
            prev_tail = (l == 255);
            if (l < 255) {
                if (pkts_add(out, cur, cur_len) < 0) { free(cur); pkts_free(out); return -1; }
                cur = NULL; cur_len = cur_cap = 0;
            }
        }
        pos += plen; seq++; first = 0;
        if (flags & 4) { done = 1; break; }
    }
    free(cur);
    if (!done || prev_tail) { pkts_free(out); return bad("incomplete Ogg stream"); }
    if (used) *used = pos;
    return 0;
}

static int b64val(int c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

static int decode_b64(const char *s, size_t n, uint8_t **out, size_t *outlen) {
    if (n % 4) return bad("bad recipe base64 length");
    uint8_t *b = malloc(n / 4 * 3 + 1);
    if (!b) return bad("out of memory");
    size_t m = 0;
    for (size_t i = 0; i < n; i += 4) {
        int a = b64val((unsigned char)s[i]), bb = b64val((unsigned char)s[i + 1]);
        int c = s[i + 2] == '=' ? -2 : b64val((unsigned char)s[i + 2]);
        int d = s[i + 3] == '=' ? -2 : b64val((unsigned char)s[i + 3]);
        if (a < 0 || bb < 0 || c == -1 || d == -1 || (c == -2 && d != -2) || (i + 4 != n && (c == -2 || d == -2))) {
            free(b); return bad("bad recipe base64");
        }
        uint32_t v = (uint32_t)a << 18 | (uint32_t)bb << 12 | (uint32_t)(c < 0 ? 0 : c) << 6 | (uint32_t)(d < 0 ? 0 : d);
        b[m++] = (uint8_t)(v >> 16);
        if (c != -2) b[m++] = (uint8_t)(v >> 8);
        if (d != -2) b[m++] = (uint8_t)v;
    }
    *out = b; *outlen = m;
    return 0;
}

/* Find one base64 recipe in a Vorbis comment packet. Returns 1 found, 0 absent, -1 wrong shape. */
static int find_recipe(const Pkt *comment, const char *tag, uint8_t **out, size_t *outlen) {
    const uint8_t *p = comment->data;
    size_t len = comment->len, at = 7;
    if (len < 16 || p[0] != 3 || memcmp(p + 1, "vorbis", 6) != 0) return bad("not Vorbis comments");
    if (at + 4 > len) return bad("short Vorbis vendor");
    uint32_t vlen = rd32(p + at); at += 4;
    if (vlen > len - at) return bad("short Vorbis vendor");
    at += vlen;
    if (at + 4 > len) return bad("short Vorbis comments");
    uint32_t count = rd32(p + at); at += 4;
    if (count >= 1000000) return bad("excessive comment count");
    int found = 0; size_t taglen = strlen(tag);
    for (uint32_t i = 0; i < count; i++) {
        if (at + 4 > len) return bad("short Vorbis comment");
        uint32_t clen = rd32(p + at); at += 4;
        if (clen > len - at) return bad("short Vorbis comment");
        if (clen >= taglen && memcmp(p + at, tag, taglen) == 0) {
            if (found) return bad("duplicate recipe");
            if (decode_b64((const char *)p + at + taglen, clen - taglen, out, outlen) < 0) return -1;
            found = 1;
        }
        at += clen;
    }
    if (at >= len || (p[at] & 1) == 0) return bad("bad Vorbis comment framing");
    return found;
}

static int restore_fsb5(const Pkts *pk, const uint8_t *r, size_t rlen, size_t max_out, uint8_t **out, size_t *outlen) {
    if (rlen < 0x30 || memcmp(r, "FBR1", 4) != 0 || rd32(r + 4) != 0) return bad("invalid FSB5 recipe");
    uint64_t orig = rd64(r + 8), hlen = rd64(r + 16), slen = rd64(r + 24);
    uint32_t count = rd32(r + 32), crc = rd32(r + 36);
    if (orig > max_out || pk->n < 3 || pk->n - 3 != count || hlen > orig || slen > orig - hlen) return bad("invalid FSB5 recipe lengths");
    if (hlen + 0x30 + slen != rlen) return bad("invalid FSB5 recipe lengths");
    uint8_t *b = malloc(orig ? (size_t)orig : 1);
    if (!b) return bad("out of memory");
    size_t at = 0;
    memcpy(b, r + 0x30, (size_t)hlen); at += (size_t)hlen;
    for (size_t i = 3; i < pk->n; i++) {
        size_t pl = pk->v[i].len;
        if (pl == 0 || pl >= 0xffff) { free(b); return bad("invalid FSB5 packet length"); }
        if (at > orig - slen || pl + 2 > (orig - slen) - at) { free(b); return bad("FSB5 packets exceed original size"); }
        b[at++] = (uint8_t)pl; b[at++] = (uint8_t)(pl >> 8);
        memcpy(b + at, pk->v[i].data, pl); at += pl;
    }
    memcpy(b + at, r + 0x30 + hlen, (size_t)slen); at += (size_t)slen;
    if (at != orig || fogg_ogg_crc(b, (size_t)orig) != crc) { free(b); return bad("restored FSB5 checksum mismatch"); }
    *out = b; *outlen = (size_t)orig;
    return 0;
}

/* Vorbis setup, only what Wwise modified-packet restoration needs. */
typedef struct {
    const uint8_t *p; size_t len, bits;
    int fail;
} Bits;

static uint32_t br(Bits *b, unsigned n) {
    uint32_t v = 0;
    for (unsigned i = 0; i < n; i++) {
        size_t byte = b->bits >> 3;
        if (byte >= b->len) { b->fail = 1; return v; }
        uint32_t bit = (b->p[byte] >> (b->bits & 7)) & 1u;
        v |= bit << i; b->bits++;
    }
    return v;
}

static void bs(Bits *b, size_t n) {
    if (n > ((size_t)-1 >> 3) - b->bits || (b->bits + n + 7) / 8 > b->len) { b->fail = 1; return; }
    b->bits += n;
}

static int bits_ok(const Bits *b, size_t len) { return (b->bits >> 3) <= len; }

typedef struct {
    unsigned channels, bs0, bs1, mode_bits, nmodes;
    uint8_t *blocks;
} Vorbis;

static int parse_vorbis(const Pkt *ident, const Pkt *setup, Vorbis *v) {
    memset(v, 0, sizeof *v);
    if (ident->len != 30 || ident->data[0] != 1 || memcmp(ident->data + 1, "vorbis", 6) != 0) return bad("bad Vorbis identification");
    v->channels = ident->data[11];
    if (v->channels == 0) return bad("invalid Vorbis block sizes");
    uint8_t bsz = ident->data[28];
    v->bs0 = bsz & 15; v->bs1 = bsz >> 4;
    if (v->bs0 <= 5 || v->bs0 > v->bs1 || v->bs1 >= 14) return bad("invalid Vorbis block sizes");
    if (setup->len < 8 || setup->data[0] != 5 || memcmp(setup->data + 1, "vorbis", 6) != 0) return bad("bad Vorbis setup");
    Bits b = { setup->data, setup->len, 56, 0 };
#define NEED(x) do { if (!bits_ok(&b, setup->len)) return bad("truncated Vorbis setup"); } while (0)
    NEED(1);
    uint32_t nbooks = br(&b, 8) + 1;
    for (uint32_t i = 0; i < nbooks; i++) {
        if (br(&b, 24) != 0x564342u) return bad("bad Vorbis codebook sync");
        uint32_t dims = br(&b, 16), entries = br(&b, 24);
        if (!dims || !entries) return bad("empty codebook");
        if (!br(&b, 1)) {
            uint32_t sparse = br(&b, 1);
            if (!sparse) bs(&b, (size_t)entries * 5);
            else for (uint32_t j = 0; j < entries; j++) if (br(&b, 1)) bs(&b, 5);
        } else {
            uint32_t cur = br(&b, 5), idx = 0;
            while (idx < entries) {
                cur++;
                if (cur > 32) return bad("invalid ordered codebook");
                uint32_t rem = entries - idx, bits = 0;
                while (rem >> bits) bits++;
                uint32_t run = br(&b, bits);
                if (run > rem) return bad("bad codebook run");
                idx += run;
            }
        }
        uint32_t lookup = br(&b, 4);
        if (lookup >= 3) return bad("bad codebook lookup");
        if (lookup) {
            bs(&b, 64);
            uint32_t vbits = br(&b, 4) + 1;
            bs(&b, 1);
            uint64_t vals;
            if (lookup == 1) {
                uint64_t lo = 0, hi = entries;
                while (lo < hi) {
                    uint64_t mid = (lo + hi + 1) / 2, p = 1;
                    int over = 0;
                    for (uint32_t d = 0; d < dims; d++) {
                        if (p > entries / mid) { over = 1; break; }
                        p *= mid;
                    }
                    if (over || p > entries) hi = mid - 1; else lo = mid;
                }
                vals = lo ? lo : 1;
            } else vals = (uint64_t)entries * dims;
            bs(&b, vals * vbits);
        }
    }
    uint32_t times = br(&b, 6) + 1;
    for (uint32_t i = 0; i < times; i++) bs(&b, 16);
    uint32_t floors = br(&b, 6) + 1;
    for (uint32_t i = 0; i < floors; i++) {
        uint32_t type = br(&b, 16);
        if (type == 0) {
            bs(&b, 0x36);
            uint32_t n = br(&b, 4);
            bs(&b, n * 8 + 8);
        } else if (type == 1) {
            uint32_t parts = br(&b, 5);
            uint32_t *maxclass = malloc((parts ? parts : 1) * sizeof *maxclass);
            if (!maxclass) return bad("out of memory");
            uint32_t maxc = 0;
            for (uint32_t j = 0; j < parts; j++) { maxclass[j] = br(&b, 4); if (maxclass[j] > maxc) maxc = maxclass[j]; }
            uint32_t classes = parts ? maxc + 1 : 1;
            uint32_t *cdim = malloc(classes * sizeof *cdim);
            if (!cdim) { free(maxclass); return bad("out of memory"); }
            for (uint32_t j = 0; j < classes; j++) {
                cdim[j] = br(&b, 3) + 1;
                uint32_t sub = br(&b, 2);
                if (sub) { bs(&b, 8); bs(&b, 8u << sub); }
            }
            bs(&b, 2);
            uint32_t rangebits = br(&b, 4);
            for (uint32_t j = 0; j < parts; j++) bs(&b, (size_t)rangebits * cdim[maxclass[j]]);
            free(cdim); free(maxclass);
        } else return bad("bad floor type");
    }
    uint32_t residues = br(&b, 6) + 1;
    for (uint32_t i = 0; i < residues; i++) {
        if (br(&b, 16) >= 3) return bad("bad residue type");
        bs(&b, 72);
        uint32_t classes = br(&b, 6) + 1;
        bs(&b, 8);
        uint8_t *casc = calloc(classes, 1);
        if (!casc) return bad("out of memory");
        for (uint32_t j = 0; j < classes; j++) {
            uint32_t c = br(&b, 3);
            if (br(&b, 1)) c |= br(&b, 5) << 3;
            casc[j] = (uint8_t)c;
        }
        for (uint32_t j = 0; j < classes; j++) for (int k = 0; k < 8; k++) if (casc[j] >> k & 1) bs(&b, 8);
        free(casc);
    }
    uint32_t mappings = br(&b, 6) + 1;
    uint32_t coupling_bits = 0;
    for (uint32_t x = v->channels > 1 ? v->channels - 1 : 0; x; x >>= 1) coupling_bits++;
    for (uint32_t i = 0; i < mappings; i++) {
        if (br(&b, 16) != 0) return bad("bad mapping type");
        uint32_t sub = br(&b, 1);
        uint32_t submaps = sub ? br(&b, 4) + 1 : 1;
        if (br(&b, 1)) {
            uint32_t steps = br(&b, 8) + 1;
            bs(&b, (size_t)steps * coupling_bits * 2);
        }
        if (br(&b, 2) != 0) return bad("bad mapping reserved bits");
        if (submaps > 1) bs(&b, (size_t)v->channels * 4);
        bs(&b, (size_t)submaps * 24);
    }
    uint32_t m1 = br(&b, 6);
    v->nmodes = m1 + 1;
    uint32_t mb = 0;
    for (uint32_t x = m1; x; x >>= 1) mb++;
    v->mode_bits = mb;
    v->blocks = malloc(v->nmodes);
    if (!v->blocks) return bad("out of memory");
    for (uint32_t i = 0; i < v->nmodes; i++) {
        v->blocks[i] = (uint8_t)br(&b, 1);
        if (br(&b, 16) != 0 || br(&b, 16) != 0) return bad("bad mode transform");
        if (br(&b, 8) >= mappings) return bad("bad mode mapping");
    }
    if (br(&b, 1) != 1) return bad("bad setup framing");
    if (b.fail || !bits_ok(&b, setup->len)) return bad("truncated Vorbis setup");
    return 0;
#undef NEED
}

static uint32_t packet_mode(const Pkt *pk, const Vorbis *v) {
    uint32_t bit = 0;
    uint32_t pos = 0;
    /* read bit0 */
    if ((pk->data[0] >> 0) & 1u) return UINT32_MAX;
    pos = 1;
    for (uint32_t i = 0; i < v->mode_bits; i++) {
        uint32_t b = (pk->data[pos >> 3] >> (pos & 7)) & 1u;
        bit |= b << i; pos++;
    }
    if (bit >= v->nmodes) return UINT32_MAX;
    return bit;
}

static void put_num(uint8_t *dst, size_t *at, uint64_t v, unsigned bytes, int little) {
    for (unsigned i = 0; i < bytes; i++) {
        unsigned sh = little ? i * 8 : (bytes - 1 - i) * 8;
        dst[(*at)++] = (uint8_t)(v >> sh);
    }
}

static int restore_wwise(const Pkts *pk, const uint8_t *r, size_t rlen, size_t max_out, uint8_t **out, size_t *outlen) {
    if (rlen < 0x30 || memcmp(r, "WWR1", 4) != 0) return bad("no Wwise roundtrip recipe");
    uint8_t ver = r[4], endian = r[5], mod = r[6];
    if (ver >= 9 || !(ver == 2 || ver == 6 || ver == 8) || endian > 1 || mod > 1 || r[7] != 0) return bad("invalid recipe flags");
    uint64_t orig = rd64(r + 8), hlen = rd64(r + 16), slen = rd64(r + 24);
    uint32_t count = rd32(r + 32), crc = rd32(r + 36);
    if (orig > max_out || pk->n < 3) return bad("invalid recipe sizes");
    size_t total_pkts = pk->n - 3;
    if (total_pkts != count || hlen > orig || slen > orig - hlen) return bad("invalid recipe sizes");
    uint64_t extra = ver != 2 ? (uint64_t)count * 4 : 0;
    if (hlen + 0x30 + slen + extra != rlen) return bad("invalid recipe sizes");
    Vorbis v;
    memset(&v, 0, sizeof v);
    if (mod && parse_vorbis(&pk->v[0], &pk->v[2], &v) < 0) return -1;
    uint8_t *b = malloc(orig ? (size_t)orig : 1);
    if (!b) { free(v.blocks); return bad("out of memory"); }
    size_t at = 0;
    memcpy(b, r + 0x30, (size_t)hlen); at += (size_t)hlen;
    size_t lenbytes = ver == 8 ? 4 : 2;
    uint32_t limit = ver == 8 ? 0xffffffffu : 0xffffu;
    size_t extra_at = 0x30 + (size_t)hlen + (size_t)slen;
    for (size_t i = 3; i < pk->n; i++) {
        const Pkt *p = &pk->v[i];
        uint8_t *tmp = NULL; size_t plen = p->len;
        if (mod) {
            if (p->len <= 1) { free(b); free(v.blocks); return bad("short modified audio packet"); }
            uint32_t mode = packet_mode(p, &v);
            if (mode == UINT32_MAX) { free(b); free(v.blocks); return bad("invalid audio mode"); }
            unsigned shift = v.blocks[mode] ? 3 : 1;
            size_t n = p->len - 1;
            tmp = malloc(n ? n : 1);
            if (!tmp) { free(b); free(v.blocks); return bad("out of memory"); }
            uint32_t mask = (1u << v.mode_bits) - 1u;
            uint32_t w = (uint32_t)p->data[0] | (uint32_t)p->data[1] << 8;
            tmp[0] = (uint8_t)(((p->data[0] >> 1) & mask) | ((w >> (v.mode_bits + shift)) << v.mode_bits));
            for (size_t j = 1; j < n; j++) tmp[j] = (uint8_t)((p->data[j] >> shift) | (p->data[j + 1] << (8 - shift)));
            plen = n;
        }
        if (plen == 0 || plen > limit) { free(tmp); free(b); free(v.blocks); return bad("invalid restored packet length"); }
        if (at > orig - slen || plen + 2 > (orig - slen) - at) { free(tmp); free(b); free(v.blocks); return bad("restored audio exceeds size"); }
        put_num(b, &at, plen, (unsigned)lenbytes, endian != 0);
        if (ver != 2) {
            uint32_t x = rd32(r + extra_at + i * 4 - 12);
            put_num(b, &at, x, 4, endian != 0);
        }
        memcpy(b + at, mod ? tmp : p->data, plen); at += plen;
        free(tmp);
    }
    memcpy(b + at, r + 0x30 + hlen, (size_t)slen); at += (size_t)slen;
    free(v.blocks);
    if (at != orig || fogg_ogg_crc(b, (size_t)orig) != crc) { free(b); return bad("restored Wwise checksum mismatch"); }
    *out = b; *outlen = (size_t)orig;
    return 0;
}

int fogg_restore_tagged(const uint8_t *buf, size_t len, size_t max_out, uint8_t **out, size_t *outlen) {
    Pkts pk;
    size_t used = 0;
    if (parse_ogg(buf, len, &pk, &used) < 0) return -1;
    if (used != len || pk.n < 3) { pkts_free(&pk); return bad("extra Ogg data"); }
    uint8_t *rec = NULL; size_t rlen = 0;
    int got = find_recipe(&pk.v[1], "FSB5_RT_V1=", &rec, &rlen);
    if (got < 0) { pkts_free(&pk); return -1; }
    if (got) {
        int rc = restore_fsb5(&pk, rec, rlen, max_out, out, outlen);
        free(rec); pkts_free(&pk); return rc;
    }
    got = find_recipe(&pk.v[1], "WWISE_RT_V1=", &rec, &rlen);
    if (got < 0) { pkts_free(&pk); return -1; }
    if (!got) { pkts_free(&pk); return bad("no Wwise roundtrip recipe"); }
    int rc = restore_wwise(&pk, rec, rlen, max_out, out, outlen);
    free(rec); pkts_free(&pk); return rc;
}
