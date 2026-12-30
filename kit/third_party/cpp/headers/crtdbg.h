// Our own, for building the C++ library.
#pragma once
#include "corecrt.h"
#define _ASSERTE(e) ((void)0)
#define _ASSERT(e) ((void)0)
#define _ASSERT_EXPR(e, m) ((void)0)
#define _RPTF0(...) ((void)0)
#define _RPT0(...) ((void)0)
#define _CRT_WARN 0
#define _CRT_ERROR 1
#define _CRT_ASSERT 2
#define _malloc_dbg(n, k, f, l) malloc(n)
#define _free_dbg(p, k) free(p)
#define _wcsdup_dbg(t, k, f, l) _wcsdup(t)
#define _strdup_dbg(t, k, f, l) _strdup(t)
#define _calloc_dbg(c, n, k, f, l) calloc(c, n)
#define _CRT_BLOCK 2
#define _NORMAL_BLOCK 1
