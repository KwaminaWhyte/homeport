/* In-process CLS plug-in for farc: int ClsMain(int op, callback, instance), as FreeArc's CLS ABI. */
#include "fogg.h"
#include <string.h>

#define CLS_DECOMPRESS 2
#define CLS_FULL_READ 1
#define CLS_FULL_WRITE 2
#define CLS_ERROR_READ -4
#define CLS_ERROR_WRITE -5
#define CLS_ERROR_NOT_IMPLEMENTED -2
#define CLS_ERROR -1

typedef int (*ClsCallback)(void *instance, int op, void *ptr, int n);

typedef struct { ClsCallback cb; void *inst; } Port;

static long port_read(void *ctx, unsigned char *buf, unsigned long cap) {
    Port *p = ctx;
    if (cap > 0x7fffffffUL) cap = 0x7fffffffUL;
    int rc = p->cb(p->inst, CLS_FULL_READ, buf, (int)cap);
    return rc < 0 ? rc : rc;
}

static int port_write(void *ctx, const unsigned char *buf, unsigned long len) {
    Port *p = ctx;
    while (len) {
        unsigned long take = len > 0x400000UL ? 0x400000UL : len;
        int rc = p->cb(p->inst, CLS_FULL_WRITE, (void *)buf, (int)take);
        if (rc != (int)take) return rc < 0 ? rc : CLS_ERROR_WRITE;
        buf += take; len -= take;
    }
    return 0;
}

__attribute__((visibility("default")))
int ClsMain(int op, ClsCallback callback, void *instance) {
    if (op != CLS_DECOMPRESS) return CLS_ERROR_NOT_IMPLEMENTED;
    if (!callback) return CLS_ERROR;
    Port r = { callback, instance };
    return fogg_decode(port_read, &r, port_write, &r) == 0 ? 0 : CLS_ERROR;
}
