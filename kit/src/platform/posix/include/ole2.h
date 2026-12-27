#ifndef _OLE2_H_
#define _OLE2_H_

#include <objbase.h>
#include <objidl.h>

RR95_EXTERN_C_BEGIN

HRESULT WINAPI OleInitialize(LPVOID reserved);
void WINAPI OleUninitialize(void);

RR95_EXTERN_C_END

#endif
