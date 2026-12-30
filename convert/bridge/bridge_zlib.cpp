// zlib.dll for games that import it by name or ordinal (crc32, inflate, inflateEnd, inflateInit2_).
// The guest's z_stream has 32-bit pointers and 32-bit uLong counters; zlib on the Mac has 64-bit ones,
// so each open guest stream has a host shadow that is copied to and from across calls.
#include "bridge.h"

#include <zlib.h>
#include <cstring>
#include <map>
#include <string>

namespace {

struct GuestZStream {
    uint32_t next_in, avail_in, total_in;
    uint32_t next_out, avail_out, total_out;
    uint32_t msg, state;
    uint32_t zalloc, zfree, opaque;
    int32_t data_type;
    uint32_t adler, reserved;
};
static_assert(sizeof(GuestZStream) == 56, "guest z_stream layout");

struct Stream {
    z_stream host = {};
    std::string message;
    uint32_t message_at = 0;
};

std::map<uint32_t, Stream> streams;

void load_guest(Stream &s, GuestZStream *g)
{
    s.host.next_in = g->next_in ? pointer<Bytef>(g->next_in) : Z_NULL;
    s.host.avail_in = g->avail_in;
    s.host.total_in = g->total_in;
    s.host.next_out = g->next_out ? pointer<Bytef>(g->next_out) : Z_NULL;
    s.host.avail_out = g->avail_out;
    s.host.total_out = g->total_out;
    s.host.adler = g->adler;
    s.host.data_type = g->data_type;
    s.host.reserved = g->reserved;
}

void save_guest(Stream &s, GuestZStream *g)
{
    g->next_in = s.host.next_in ? guest_address(s.host.next_in) : 0;
    g->avail_in = s.host.avail_in;
    g->total_in = (uint32_t)s.host.total_in;
    g->next_out = s.host.next_out ? guest_address(s.host.next_out) : 0;
    g->avail_out = s.host.avail_out;
    g->total_out = (uint32_t)s.host.total_out;
    g->state = 1; // opaque to the program while it uses this z_stream through the bridge
    g->data_type = s.host.data_type;
    g->adler = (uint32_t)s.host.adler;
    g->reserved = (uint32_t)s.host.reserved;
    if (s.host.msg && s.message != s.host.msg) s.message = s.host.msg;
    if (!s.message.empty()) {
        if (!s.message_at) s.message_at = guest_alloc((uint32_t)s.message.size() + 1);
        memcpy(&M8(s.message_at), s.message.c_str(), s.message.size() + 1);
        g->msg = s.message_at;
    } else g->msg = 0;
}

void bridge_zlib_crc32(Cpu *c)
{
    uLong crc = argument(c, 0);
    const Bytef *buf = argument(c, 1) ? pointer<const Bytef>(argument(c, 1)) : Z_NULL;
    uInt len = argument(c, 2);
    finish(c, (uint32_t)crc32(crc, buf, len), 3);
}

void bridge_zlib_inflateInit2(Cpu *c)
{
    uint32_t address = argument(c, 0);
    int window = (int)argument(c, 1);
    GuestZStream *g = pointer<GuestZStream>(address);
    Stream s;
    int result = inflateInit2_(&s.host, window, ZLIB_VERSION, (int)sizeof(z_stream));
    if (result == Z_OK) {
        streams[address] = s;
        g->state = 1;
    }
    finish(c, (uint32_t)result, 4);
}

void bridge_zlib_inflate(Cpu *c)
{
    uint32_t address = argument(c, 0);
    int flush = (int)argument(c, 1);
    auto found = streams.find(address);
    if (found == streams.end()) return finish(c, Z_STREAM_ERROR, 2);
    GuestZStream *g = pointer<GuestZStream>(address);
    Stream &s = found->second;
    load_guest(s, g);
    int result = inflate(&s.host, flush);
    save_guest(s, g);
    finish(c, (uint32_t)result, 2);
}

void bridge_zlib_inflateEnd(Cpu *c)
{
    uint32_t address = argument(c, 0);
    auto found = streams.find(address);
    int result = found == streams.end() ? Z_STREAM_ERROR : inflateEnd(&found->second.host);
    if (found != streams.end()) streams.erase(found);
    finish(c, (uint32_t)result, 1);
}

}

BRIDGE_TABLE(guest_bridge_zlib) {
    {"crc32", bridge_zlib_crc32}, {"ZLIB#3", bridge_zlib_crc32},
    {"inflate", bridge_zlib_inflate}, {"ZLIB#19", bridge_zlib_inflate},
    {"inflateEnd", bridge_zlib_inflateEnd}, {"ZLIB#20", bridge_zlib_inflateEnd},
    {"inflateInit2_", bridge_zlib_inflateInit2}, {"ZLIB#21", bridge_zlib_inflateInit2},
    {nullptr, nullptr},
};
