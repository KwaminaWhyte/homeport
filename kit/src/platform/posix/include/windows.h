#ifndef _WINDOWS_
#define _WINDOWS_

#include "rr95_win32/base.h"
#include "rr95_win32/kernel.h"
#include "rr95_win32/kernel_more.h"
#include "rr95_win32/user.h"
#include "rr95_win32/clipboard.h"
#include "rr95_win32/console.h"
#include "rr95_win32/user_more.h"
#include "rr95_win32/controls.h"
#ifndef RC_INVOKED
#include "rr95_win32/gdi.h"
#include "rr95_win32/display.h"
#include "rr95_win32/opengl.h"
#include "rr95_win32/raw_input.h"
#include "rr95_win32/registry.h"
#include "rr95_win32/crt.h"
#include "rr95_win32/crt_secure.h"
#endif

#if !defined(WIN32_LEAN_AND_MEAN) && !defined(RC_INVOKED)
#include <mmsystem.h>
#include <commdlg.h>
#include <ole2.h>
#include <oleauto.h>
#include <lzexpand.h>
#include <shellapi.h>
#include <wincrypt.h>
#endif
#if defined(__cplusplus) && !defined(RC_INVOKED)
#include <crtdbg.h> /* Microsoft's C++ library headers bring it */
#endif
#ifndef RC_INVOKED
#include "rr95_win32/long_out.h"
#include <excpt.h>
#endif
#include "rr95_win32/gdi_more.h"
#include "rr95_win32/menus.h"
#include "rr95_win32/window_more.h"
#include "rr95_win32/security.h"
#include "rr95_win32/icons.h"
#include "rr95_win32/wide.h"
#ifndef RC_INVOKED
#include "rr95_win32/glyphs.h"
#include "rr95_win32/desktop.h"
#endif

#endif

/* Windows defines these for C++ too. They appear when the game itself includes this header, not from
 * the copy game_names.h puts first, so C++ source that never asked for windows.h can use std::max. */
#if defined(__cplusplus) && !defined(NOMINMAX) && !defined(KIT_GAME_PRELUDE)
#ifndef max
#define max(a, b) (((a) > (b)) ? (a) : (b))
#endif
#ifndef min
#define min(a, b) (((a) < (b)) ? (a) : (b))
#endif
#endif
