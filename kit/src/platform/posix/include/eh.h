#ifndef _INC_EH
#define _INC_EH

#include <windows.h>

/* Hardware faults do not become C++ exceptions here, so the translator is kept but never called. */
#ifdef __cplusplus
typedef void (__cdecl *_se_translator_function)(unsigned int, EXCEPTION_POINTERS *);
static inline _se_translator_function _set_se_translator(_se_translator_function translator)
{
    static _se_translator_function current;
    _se_translator_function before = current;
    current = translator;
    return before;
}
#endif

#endif
