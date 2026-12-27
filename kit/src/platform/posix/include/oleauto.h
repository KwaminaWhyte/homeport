#ifndef _OLEAUTO_H_
#define _OLEAUTO_H_

#include <objbase.h>

RR95_EXTERN_C_BEGIN

typedef WCHAR OLECHAR;
typedef OLECHAR *LPOLESTR, *BSTR;
typedef const OLECHAR *LPCOLESTR;
typedef unsigned char byte;
typedef short VARIANT_BOOL;
#define VARIANT_TRUE ((VARIANT_BOOL)-1)
#define VARIANT_FALSE ((VARIANT_BOOL)0)

/* A BSTR points at its text; its length in bytes is in the four bytes before. */
BSTR WINAPI SysAllocString(const OLECHAR *text);
BSTR WINAPI SysAllocStringLen(const OLECHAR *text, UINT length);
void WINAPI SysFreeString(BSTR text);
UINT WINAPI SysStringLen(BSTR text);

RR95_EXTERN_C_END

#endif
