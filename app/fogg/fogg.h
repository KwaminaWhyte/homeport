/* fogg: the FreeArc method that recompresses Ogg Vorbis streams. Uses balrogg for its balrogg blocks. */
#ifndef FOGG_H
#define FOGG_H

#include <stddef.h>
#include <stdint.h>

typedef long (*fogg_read_fn)(void *ctx, unsigned char *buf, unsigned long cap);
typedef int (*fogg_write_fn)(void *ctx, const unsigned char *buf, unsigned long len);

int fogg_decode(fogg_read_fn read, void *read_ctx, fogg_write_fn write, void *write_ctx);

uint32_t fogg_ogg_crc(const uint8_t *data, size_t len);
uint32_t fogg_ogg_page_crc(const uint8_t *page, size_t len);

int fogg_restore_tagged(const uint8_t *buf, size_t len, size_t max_out,
                        uint8_t **out, size_t *outlen);

#endif
