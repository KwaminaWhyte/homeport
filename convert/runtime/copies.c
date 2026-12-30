/* Copies that a program makes of its own functions. Sound mixers of around 2000 are put together this way, in memory from the heap,
 * and step by step they would be too slow. When unknown code starts, its bytes are compared with the functions that movable.py
 * found to do the same at any address, and the converted function runs in its place. Each start compares all the bytes, with what
 * the converter read and not with what the program may have made of it since. So a copy with one number changed runs step by step,
 * and one that is changed back is fast again. What another thread changes in a copy while it runs is seen by neither way. */
#include "runtime.h"

#include <stdlib.h>
#include <string.h>

enum { KEY = 32 }; /* bytes: as LEAST in movable.py */
typedef struct Movable { const uint32_t *row; const uint8_t *bytes; const GuestFunction *function; struct Movable *next; } Movable;

static Movable **places; /* by the first bytes */
static uint32_t places_mask;
static _Thread_local struct { uint32_t function, address; } running;

static uint32_t key_of(const void *bytes)
{
    uint64_t v[KEY / 8], sum = 0;
    memcpy(v, bytes, KEY);
    for (int i = 0; i < KEY / 8; ++i) sum = (sum ^ v[i]) * 0x9e3779b97f4a7c15u, sum ^= sum >> 32;
    return (uint32_t)sum;
}

/* Keeps the bytes as they are before the program starts. */
void guest_keep_movable(void)
{
    size_t count = 0, size = 0;
    for (const uint32_t *row = guest_movable; *row; row += 2 + row[1] * 2) {
        ++count;
        for (uint32_t i = 0; i < row[1]; ++i) size += row[3 + i * 2];
    }
    if (!count) return;
    uint32_t room = 64;
    while (room < count * 2) room *= 2;
    Movable *all = calloc(count, sizeof *all);
    uint8_t *bytes = malloc(size);
    places = calloc(room, sizeof *places);
    if (!all || !bytes || !places) guest_stop("not enough memory");
    places_mask = room - 1;
    for (const uint32_t *row = guest_movable; *row; row += 2 + row[1] * 2) {
        const uint32_t key = key_of(&M8(*row)) & places_mask;
        *all = (Movable){row, bytes, guest_function(*row), places[key]};
        places[key] = all++;
        for (uint32_t i = 0; i < row[1]; ++i) {
            memcpy(bytes, &M8(*row + row[2 + i * 2]), row[3 + i * 2]);
            bytes += row[3 + i * 2];
        }
    }
}

static bool is_there(uint32_t from, uint32_t size)
{
    for (uint32_t page = from >> 12; page <= (from + size - 1) >> 12; ++page) if (!guest_is_committed(page << 12)) return false;
    return true;
}

static const Movable *original(uint32_t address)
{
    if (!places || !is_there(address, KEY)) return NULL;
    for (const Movable *m = places[key_of(&M8(address)) & places_mask]; m; m = m->next) {
        const uint8_t *bytes = m->bytes;
        uint32_t i = 0;
        for (; i < m->row[1]; ++i) {
            const uint32_t from = address + m->row[2 + i * 2], size = m->row[3 + i * 2];
            if (!is_there(from, size) || memcmp(&M8(from), bytes, size)) break;
            bytes += size;
        }
        if (i == m->row[1]) return m;
    }
    return NULL;
}
bool guest_is_copy(uint32_t address) { return original(address) != NULL; }

bool guest_run_copy(Cpu *c, uint32_t address)
{
    const Movable *m = original(address);
    if (!m) return false;
    const uint32_t before_function = running.function, before_address = running.address;
    running.function = *m->row, running.address = address;
    m->function->run(c);
    running.function = before_function, running.address = before_address;
    return true;
}

/* Where a fault in a converted function happened, for the program: in the copy, if that is what it runs. */
uint32_t guest_copy_place(uint32_t function) { return function && function == running.function ? running.address : function; }
