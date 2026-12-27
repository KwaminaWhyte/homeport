#ifndef _INC_EXCPT
#define _INC_EXCPT

#include <windows.h>

/* Structured exception handling needs the Windows compiler and kernel. The guarded block runs, and a
 * hardware fault inside it ends the program with a crash report instead of reaching the handler. */
#undef __try
#undef __except
#undef __leave
#define __try if (1)
#define __except(filter) else if (0 && (filter))
/* The compiler's own functions, under the object-like names Windows gives them. */
static inline void *rr95_exception_info(void) { return 0; }
static inline DWORD rr95_exception_code(void) { return 0; }
#define _exception_info rr95_exception_info
#define _exception_code rr95_exception_code
#define GetExceptionInformation (LPEXCEPTION_POINTERS)_exception_info
#define GetExceptionCode _exception_code

#endif
