/* The SHA-1 part of the Windows cryptography calls, from FIPS 180-1. */
#include "internal.h"

#include <stdlib.h>
#include <wincrypt.h>

typedef struct { uint32_t state[5]; uint64_t bytes; BYTE block[64]; bool finished; BYTE digest[20]; } Hash;

static uint32_t turn(uint32_t value, int bits) { return value << bits | value >> (32 - bits); }

static void add_block(Hash *hash, const BYTE *block)
{
    uint32_t w[80], a = hash->state[0], b = hash->state[1], c = hash->state[2], d = hash->state[3], e = hash->state[4];
    for (int i = 0; i < 16; ++i)
        w[i] = (uint32_t)block[4 * i] << 24 | (uint32_t)block[4 * i + 1] << 16 | (uint32_t)block[4 * i + 2] << 8 | block[4 * i + 3];
    for (int i = 16; i < 80; ++i) w[i] = turn(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    for (int i = 0; i < 80; ++i) {
        uint32_t f = i < 20 ? (b & c) | (~b & d) : i < 40 || i >= 60 ? b ^ c ^ d : (b & c) | (b & d) | (c & d);
        uint32_t k = i < 20 ? 0x5A827999 : i < 40 ? 0x6ED9EBA1 : i < 60 ? 0x8F1BBCDC : 0xCA62C1D6;
        uint32_t next = turn(a, 5) + f + e + k + w[i];
        e = d, d = c, c = turn(b, 30), b = a, a = next;
    }
    hash->state[0] += a, hash->state[1] += b, hash->state[2] += c, hash->state[3] += d, hash->state[4] += e;
}

static void add(Hash *hash, const BYTE *data, size_t size)
{
    while (size--) {
        hash->block[hash->bytes++ % 64] = *data++;
        if (!(hash->bytes % 64)) add_block(hash, hash->block);
    }
}

static void finish(Hash *hash)
{
    uint64_t bits = hash->bytes * 8;
    BYTE length[8];
    if (hash->finished) return;
    hash->finished = true;
    for (int i = 0; i < 8; ++i) length[i] = (BYTE)(bits >> (56 - 8 * i));
    add(hash, (const BYTE *)"\x80", 1);
    while (hash->bytes % 64 != 56) add(hash, (const BYTE *)"", 1);
    add(hash, length, 8);
    for (int i = 0; i < 20; ++i) hash->digest[i] = (BYTE)(hash->state[i / 4] >> (24 - 8 * (i % 4)));
}

BOOL WINAPI CryptAcquireContextA(HCRYPTPROV *provider, LPCSTR container, LPCSTR name, DWORD type, DWORD flags)
{
    (void)container, (void)name, (void)type, (void)flags;
    if (!provider) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    *provider = 1;
    return TRUE;
}
BOOL WINAPI CryptReleaseContext(HCRYPTPROV provider, DWORD flags) { (void)flags; return provider == 1; }

BOOL WINAPI CryptCreateHash(HCRYPTPROV provider, ALG_ID algorithm, HCRYPTKEY key, DWORD flags, HCRYPTHASH *out)
{
    (void)key, (void)flags;
    if (provider != 1 || !out) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    if (algorithm != CALG_SHA1) return SetLastError((DWORD)NTE_BAD_ALGID), FALSE;
    Hash *hash = calloc(1, sizeof *hash);
    if (!hash) return SetLastError(ERROR_NOT_ENOUGH_MEMORY), FALSE;
    static const uint32_t start[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
    memcpy(hash->state, start, sizeof start);
    *out = (HCRYPTHASH)hash;
    return TRUE;
}

BOOL WINAPI CryptHashData(HCRYPTHASH handle, const BYTE *data, DWORD size, DWORD flags)
{
    Hash *hash = (Hash *)handle;
    (void)flags;
    if (!hash || (!data && size) || hash->finished) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    add(hash, data, size);
    return TRUE;
}

BOOL WINAPI CryptGetHashParam(HCRYPTHASH handle, DWORD parameter, BYTE *data, DWORD *size, DWORD flags)
{
    Hash *hash = (Hash *)handle;
    DWORD number = parameter == HP_HASHSIZE ? 20 : CALG_SHA1, needed = parameter == HP_HASHVAL ? 20 : sizeof number;
    (void)flags;
    if (!hash || !size) return SetLastError(ERROR_INVALID_PARAMETER), FALSE;
    if (parameter != HP_HASHSIZE && parameter != HP_HASHVAL && parameter != HP_ALGID) return SetLastError((DWORD)NTE_BAD_TYPE), FALSE;
    DWORD had = *size;
    *size = needed;
    if (!data) return TRUE;
    if (had < needed) return SetLastError(ERROR_MORE_DATA), FALSE;
    if (parameter == HP_HASHVAL) finish(hash);
    memcpy(data, parameter == HP_HASHVAL ? (const void *)hash->digest : &number, needed);
    return TRUE;
}

BOOL WINAPI CryptDestroyHash(HCRYPTHASH hash) { free((Hash *)hash); return TRUE; }

BOOL WINAPI CryptGenRandom(HCRYPTPROV provider, DWORD size, BYTE *data)
{
    arc4random_buf(data, size);
    return provider == 1;
}
