#ifndef _LZEXPAND_
#define _LZEXPAND_

#include <windows.h>

RR95_EXTERN_C_BEGIN

#define LZERROR_BADINHANDLE (-1)
#define LZERROR_BADOUTHANDLE (-2)
#define LZERROR_READ (-3)
#define LZERROR_WRITE (-4)
#define LZERROR_GLOBALLOC (-5)
#define LZERROR_GLOBLOCK (-6)
#define LZERROR_BADVALUE (-7)
#define LZERROR_UNKNOWNALG (-8)

/* Files packed by COMPRESS.EXE ("SZDD"). A file that is not packed is read as it is. */
INT WINAPI LZOpenFileA(LPSTR path, LPOFSTRUCT info, WORD style);
INT WINAPI LZRead(INT file, LPSTR buffer, INT size);
void WINAPI LZClose(INT file);
#define LZOpenFile LZOpenFileA

RR95_EXTERN_C_END

#endif
