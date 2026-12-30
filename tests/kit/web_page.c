/* HTML as text, for programs that show pages in a window of their own. */
#include "../../kit/src/window/web_page.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char kit_program_name[] = "kit-web-page-test";
_Alignas(4) const unsigned short kit_program_resources[] = {0};
const size_t kit_program_resources_size = 0;
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static void narrow(const WCHAR *text, char *out, size_t room)
{
    size_t i = 0;
    for (; text && text[i] && i + 1 < room; ++i) out[i] = text[i] < 128 ? (char)text[i] : '?';
    out[i] = 0;
}
static void check(const char *html, const char *wanted, int line)
{
    WCHAR wide[512];
    char got[512];
    int length = 0;
    for (; html[length]; ++length) wide[length] = (WCHAR)html[length];
    WCHAR *text = kit_web_page_text(wide, length);
    narrow(text, got, sizeof got);
    free(text);
    if (strcmp(got, wanted)) fprintf(stderr, "line %d: \"%s\", wanted \"%s\"\n", line, got, wanted), ++failures;
}
#define TEXT_OF(html, wanted) check(html, wanted, __LINE__)

int main(void)
{
    TEXT_OF("", "");
    TEXT_OF("plain  text \n of two lines", "plain text of two lines");
    TEXT_OF("<html><head><title>no</title><style>p { x }</style></head><body><h1>Head</h1><p>One <b>bold</b> word.</p><p>Two</p></body></html>",
            "Head\r\n\r\nOne bold word.\r\n\r\nTwo");
    TEXT_OF("a<br>b<br><br>c", "a\r\nb\r\n\r\nc");
    TEXT_OF("<ul><li>x</li><li>y</li></ul>", "? x\r\n? y");
    TEXT_OF("<table><tr><td>1</td><td>2</td></tr><tr><td>3</td></tr></table>", "1 2\r\n3");
    TEXT_OF("<pre>  two\n    lines</pre>", "  two\r\n    lines");
    TEXT_OF("1 &lt; 2 &amp;&amp; 3 &gt; 2 &#65;&#x42; &nothing; &", "1 < 2 && 3 > 2 AB &nothing; &");
    TEXT_OF("a<!-- <p>no</p> -->b<script>if (a < b) no();</script>c", "abc");
    TEXT_OF("<a href=\"x>y\" title='>'>link</a>", "link");
    TEXT_OF("5 < 6 and <", "5 < 6 and <");
    TEXT_OF("cut <b off", "cut"); /* a mark, a comment and a script that never end */
    TEXT_OF("cut <!-- off", "cut");
    TEXT_OF("cut <script> off", "cut");

    RegisterClassA(&(WNDCLASSA){.lpfnWndProc = DefWindowProcA, .lpszClassName = "page test"});
    HWND window = CreateWindowExA(0, "page test", "", WS_POPUP | WS_VISIBLE, 0, 0, 200, 200, NULL, NULL, NULL, NULL);
    const RECT place = {10, 20, 110, 120};
    CHECK(!kit_web_page_make(NULL, &place));
    HWND page = kit_web_page_make(window, &place);
    char name[64] = "", text[64] = "", file[MAX_PATH], folder[MAX_PATH];
    CHECK(page && GetParent(page) == window && GetClassNameA(page, name, sizeof name) && !strcmp(name, "Internet Explorer_Server"));
    WCHAR address[MAX_PATH + 16] = {'a', 'b', 'o', 'u', 't', ':', 'b', 'l', 'a', 'n', 'k', 0};
    CHECK(kit_web_page_go(page, address));
    CHECK(GetTempPathA(sizeof folder, folder) && GetTempFileNameA(folder, "web", 0, file));
    HANDLE out = CreateFileA(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    DWORD written;
    CHECK(WriteFile(out, "<p>From a <i>file</i></p>", 25, &written, NULL));
    CloseHandle(out);
    MultiByteToWideChar(CP_ACP, 0, file, -1, address, MAX_PATH);
    CHECK(kit_web_page_go(page, address));
    GetWindowTextA(GetWindow(page, GW_CHILD), text, sizeof text);
    CHECK(!strcmp(text, "From a file"));
    DeleteFileA(file);
    CHECK(!kit_web_page_go(page, address));
    DestroyWindow(window);
    if (!failures) puts("ok");
    return failures != 0;
}
