/* What Media Foundation needs from where it runs. A program that was built for this Mac needs nothing; in a converted one the
 * bridge calls the program's objects, and gives the work a thread that takes turns with the program's. */
#ifndef KIT_MF_HOST_H
#define KIT_MF_HOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct IUnknown;
typedef struct KitMfHost {
    uint64_t (*call)(void *object, int slot, const uint64_t *arguments, int count); /* a method, by its place; at most six arguments */
    void (*known)(void *object, const void *iid);                                   /* the program is about to get it, as no more than an IUnknown */
    void (*start)(void (*loop)(void));
    void (*wait)(bool (*ready)(void)); /* in the loop, until there is work */
    void (*wake)(void);
    void *(*take)(size_t size); /* memory for what a buffer holds, where the program can read it */
    void (*give)(void *memory);
} KitMfHost;

const KitMfHost *kit_mf_host(void);
void kit_mf_use_host(const KitMfHost *host);

#ifdef __cplusplus
}
#endif

#endif
