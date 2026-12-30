/* A page of HTML in a window, as its text: what a program that shows pages in its own window gets in place of Internet Explorer's control. */
#ifndef KIT_WEB_PAGE_H
#define KIT_WEB_PAGE_H

#include <windows.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

HWND kit_web_page_make(HWND parent, const RECT *place); /* empty; NULL when there is no such parent */
void kit_web_page_show(HWND page, const WCHAR *html, int length);
bool kit_web_page_go(HWND page, const WCHAR *address); /* a file, or about:blank. Another address is only shown, and the answer is false */
/* The text that a reader sees, with \r\n at the end of a line, for free(). */
WCHAR *kit_web_page_text(const WCHAR *html, int length);

#ifdef __cplusplus
}
#endif

#endif
