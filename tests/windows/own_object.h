// A COM object that the test program wrote itself, which counts what is done to it.
#ifndef OWN_OBJECT_H
#define OWN_OBJECT_H

struct OwnObject { void **table; u32 count, asked; };
static u32 __stdcall own_query(OwnObject *self, const void *, void **out) { return ++self->asked, ++self->count, *out = self, 0; }
static u32 __stdcall own_add(OwnObject *self) { return ++self->count; }
static u32 __stdcall own_release(OwnObject *self) { return --self->count; }
static void *own_table[3] = {(void *)own_query, (void *)own_add, (void *)own_release};

#endif
