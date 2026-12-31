/* What the newer instructions of x86 processors need more than a line of C for. processor64.c has it for 64-bit programs;
 * newer_to_c.py writes it into the code of a 32-bit program that uses them. */
uint64_t guest_pdep(uint64_t value, uint64_t places)
{
    uint64_t out = 0;
    for (; places; places &= places - 1, value >>= 1) if (value & 1) out |= places & -places;
    return out;
}
uint64_t guest_pext(uint64_t value, uint64_t places)
{
    uint64_t out = 0;
    for (uint64_t bit = 1; places; places &= places - 1, bit <<= 1) if (value & places & -places) out |= bit;
    return out;
}

uint32_t guest_strings(Xmm a, Xmm b, uint32_t length_a, uint32_t length_b, uint32_t how)
{
    const uint32_t n = how & 1 ? 8 : 16, all = (1u << n) - 1, in_b = (1u << length_b) - 1;
    int32_t p[16], q[16];
    for (uint32_t i = 0; i < n; ++i)
        switch (how & 3) {
        case 0: p[i] = a.b[i], q[i] = b.b[i]; break;
        case 1: p[i] = a.w[i], q[i] = b.w[i]; break;
        case 2: p[i] = a.sb[i], q[i] = b.sb[i]; break;
        default: p[i] = a.sw[i], q[i] = b.sw[i];
        }
    uint32_t found = 0;
    switch (how >> 2 & 3) {
    case 0: /* each place of b: is it one of a's? */
        for (uint32_t j = 0; j < length_b; ++j) for (uint32_t i = 0; i < length_a; ++i) found |= (uint32_t)(p[i] == q[j]) << j;
        break;
    case 1: /* or in one of the ranges that a's pairs give? */
        for (uint32_t j = 0; j < length_b; ++j) for (uint32_t i = 0; i + 1 < length_a; i += 2) found |= (uint32_t)(p[i] <= q[j] && q[j] <= p[i + 1]) << j;
        break;
    case 2: /* the same in both, and past both ends */
        for (uint32_t j = 0; j < n; ++j) found |= (uint32_t)(j < length_a && j < length_b ? p[j] == q[j] : j >= length_a && j >= length_b) << j;
        break;
    default: /* does a stand here in b, as far as can be seen? */
        for (uint32_t j = 0; j < n; ++j) {
            uint32_t same = 1;
            for (uint32_t i = 0; i + j < n && i < length_a; ++i) same &= i + j < length_b && p[i] == q[i + j];
            found |= same << j;
        }
    }
    if ((how >> 4 & 3) == 1) found ^= all;
    if ((how >> 4 & 3) == 3) found ^= in_b;
    return found & all;
}

Xmm guest_halves(const Cpu64 *c, Xmm low, Xmm high, uint32_t how)
{
    const uint32_t mode = how & 4 ? c->mxcsr >> 13 & 3 : how & 3;
    Xmm out;
    for (int i = 0; i < 8; ++i) {
        const float v = i < 4 ? low.f[i] : high.f[i - 4], size = __builtin_fabsf(v);
        __fp16 half = (__fp16)v;
        uint16_t bits;
        __builtin_memcpy(&bits, &half, 2);
        /* The nearest one may lie on the wrong side of v. Its bits then count one step too far, or not far enough. */
        const float got = __builtin_fabsf((float)half);
        const int away = mode == 1 ? __builtin_signbit(v) != 0 : mode == 2 ? !__builtin_signbit(v) : 0;
        if (mode && size == size && size != __builtin_inff() && got != size) bits = (uint16_t)(bits + (away ? got < size : -(got > size)));
        out.w[i] = bits;
    }
    return out;
}

/* SHA-1 and SHA-256, as Intel's manual writes them down. Its first number is the highest here. */
static uint32_t turn_left(uint32_t v, int n) { return v << n | v >> (32 - n); }
static uint32_t turn_right(uint32_t v, int n) { return v >> n | v << (32 - n); }
Xmm guest_sha1rnds4(Xmm state, Xmm words, uint32_t which)
{
    static const uint32_t constants[] = {0x5a827999, 0x6ed9eba1, 0x8f1bbcdc, 0xca62c1d6};
    uint32_t a = state.d[3], b = state.d[2], c = state.d[1], d = state.d[0], e = 0;
    for (int i = 3; i >= 0; --i) { /* the first word has e in it already */
        const uint32_t mixed = which == 0 ? (b & c) ^ (~b & d) : which == 2 ? (b & c) ^ (b & d) ^ (c & d) : b ^ c ^ d;
        const uint32_t next = mixed + turn_left(a, 5) + words.d[i] + e + constants[which & 3];
        e = d, d = c, c = turn_left(b, 30), b = a, a = next;
    }
    return (Xmm){.d = {d, c, b, a}};
}
Xmm guest_sha1nexte(Xmm state, Xmm words)
{
    words.d[3] += turn_left(state.d[3], 30);
    return words;
}
Xmm guest_sha1msg1(Xmm a, Xmm b) { return (Xmm){.d = {b.d[2] ^ a.d[0], b.d[3] ^ a.d[1], a.d[0] ^ a.d[2], a.d[1] ^ a.d[3]}}; }
Xmm guest_sha1msg2(Xmm a, Xmm b)
{
    const uint32_t w16 = turn_left(a.d[3] ^ b.d[2], 1);
    return (Xmm){.d = {turn_left(a.d[0] ^ w16, 1), turn_left(a.d[1] ^ b.d[0], 1), turn_left(a.d[2] ^ b.d[1], 1), w16}};
}
Xmm guest_sha256rnds2(Xmm first, Xmm second, Xmm words)
{
    uint32_t a = second.d[3], b = second.d[2], c = first.d[3], d = first.d[2], e = second.d[1], f = second.d[0], g = first.d[1], h = first.d[0];
    for (int i = 0; i < 2; ++i) {
        const uint32_t one = h + (turn_right(e, 6) ^ turn_right(e, 11) ^ turn_right(e, 25)) + ((e & f) ^ (~e & g)) + words.d[i];
        const uint32_t two = (turn_right(a, 2) ^ turn_right(a, 13) ^ turn_right(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        h = g, g = f, f = e, e = d + one, d = c, c = b, b = a, a = one + two;
    }
    return (Xmm){.d = {f, e, b, a}};
}
static uint32_t small_zero(uint32_t v) { return turn_right(v, 7) ^ turn_right(v, 18) ^ v >> 3; }
static uint32_t small_one(uint32_t v) { return turn_right(v, 17) ^ turn_right(v, 19) ^ v >> 10; }
Xmm guest_sha256msg1(Xmm a, Xmm b)
    { return (Xmm){.d = {a.d[0] + small_zero(a.d[1]), a.d[1] + small_zero(a.d[2]), a.d[2] + small_zero(a.d[3]), a.d[3] + small_zero(b.d[0])}}; }
Xmm guest_sha256msg2(Xmm a, Xmm b)
{
    const uint32_t w16 = a.d[0] + small_one(b.d[2]), w17 = a.d[1] + small_one(b.d[3]);
    return (Xmm){.d = {w16, w17, a.d[2] + small_one(w16), a.d[3] + small_one(w17)}};
}
