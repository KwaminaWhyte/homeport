/* The registry's keys and values, in 16-bit letters. The calls that programs know are in registry_calls.c. */
#ifndef KIT_REGISTRY_STORE_H
#define KIT_REGISTRY_STORE_H

#include "kit.h"

static inline bool kit_reg_is_text(DWORD type) { return type == REG_SZ || type == REG_EXPAND_SZ || type == REG_MULTI_SZ; }

LONG kit_reg_open(HKEY hkey, const WCHAR *sub_key, PHKEY out);
LONG kit_reg_create(HKEY hkey, const WCHAR *sub_key, PHKEY out, LPDWORD disposition);
LONG kit_reg_set(HKEY hkey, const WCHAR *name, DWORD type, const void *data, DWORD size);
LONG kit_reg_delete_value(HKEY hkey, const WCHAR *name);
LONG kit_reg_delete_key(HKEY hkey, const WCHAR *sub_key);
/* Copies that the caller frees. The data has two zero bytes after its end, which `size` does not count. */
LONG kit_reg_query(HKEY hkey, const WCHAR *name, DWORD *type, BYTE **data, DWORD *size);
LONG kit_reg_key_at(HKEY hkey, DWORD index, WCHAR **name);
LONG kit_reg_value_at(HKEY hkey, DWORD index, WCHAR **name, DWORD *type, BYTE **data, DWORD *size);

#endif
