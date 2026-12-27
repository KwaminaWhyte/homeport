#ifndef _INC_TCHAR
#define _INC_TCHAR

#include <windows.h>

#define _T(x) TEXT(x)
#define _TEXT(x) TEXT(x)
#ifdef UNICODE
#define _tcslen wcslen
#define _tcscpy wcscpy
#define _tcscmp wcscmp
#define _tcsicmp _wcsicmp
#define _sntprintf _snwprintf
#define _tcscat wcscat
#define _tcsncpy wcsncpy
#define _ttoi _wtoi
#define _tfopen _wfopen
#else
#define _tcslen strlen
#define _tcscpy strcpy
#define _tcscmp strcmp
#define _tcsicmp strcasecmp
#define _stprintf sprintf
#define _sntprintf snprintf
#define _tgetenv getenv
#define _tcschr strchr
#define _tcsrchr strrchr
#define _tcsstr strstr
#define _tcscat strcat
#define _tcsncpy strncpy
#define _tcsncmp strncmp
#define _ttoi atoi
#define _tprintf printf
#endif

#endif
