/* The input contexts of windows: each has the same one until the program gives it another or takes it away. */
#include <imm.h>
#include <stdio.h>
#include <string.h>

const char kit_program_name[] = "kit-input-context-test";
static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

int main(void)
{
    HINSTANCE instance = GetModuleHandleA(NULL);
    HWND one = CreateWindowA("STATIC", "one", WS_OVERLAPPED, 0, 0, 50, 50, NULL, NULL, instance, NULL);
    HWND two = CreateWindowA("STATIC", "two", WS_CHILD, 0, 0, 20, 20, one, NULL, instance, NULL);
    HIMC first = ImmGetContext(one);
    CHECK(first && ImmGetContext(two) == first);
    CHECK(ImmReleaseContext(one, first));
    CHECK(!ImmGetContext(NULL) && !ImmReleaseContext(one, NULL));
    CHECK(!ImmGetOpenStatus(first) && ImmSetOpenStatus(first, TRUE) && ImmGetOpenStatus(first) && ImmSetOpenStatus(first, FALSE));
    CHECK(ImmGetCompositionStringW(first, 8, NULL, 0) == 0); /* GCS_COMPSTR */
    CHECK(!ImmDestroyContext(first));

    HIMC own = ImmCreateContext();
    DWORD mode = 9, sentence = 9;
    CHECK(own && own != first && ImmAssociateContext(one, own) == first && ImmGetContext(one) == own && ImmGetContext(two) == first);
    CHECK(ImmSetConversionStatus(own, 1, 2) && ImmGetConversionStatus(own, &mode, &sentence) && mode == 1 && sentence == 2);
    CHECK(ImmGetConversionStatus(first, &mode, NULL) && mode == 0);
    CHECK(ImmDestroyContext(own) && ImmGetContext(one) == first && !ImmGetConversionStatus(own, &mode, &sentence));

    CHECK(ImmAssociateContext(one, NULL) == first && !ImmGetContext(one));
    CHECK(ImmAssociateContextEx(one, first, IACE_IGNORENOCONTEXT) && !ImmGetContext(one));
    CHECK(ImmAssociateContextEx(one, NULL, IACE_CHILDREN) && !ImmGetContext(two));
    CHECK(ImmAssociateContextEx(one, NULL, IACE_DEFAULT) && ImmGetContext(one) == first);
    CHECK(!ImmAssociateContext(one, (HIMC)0x123) && ImmGetContext(one) == first);

    LOGFONTA font = {.lfHeight = -12, .lfFaceName = "Arial"}, back;
    LOGFONTW wide;
    CHECK(!ImmGetCompositionFontA(first, &back) && ImmSetCompositionFontA(first, &font));
    CHECK(ImmGetCompositionFontA(first, &back) && back.lfHeight == -12 && !strcmp(back.lfFaceName, "Arial"));
    CHECK(ImmGetCompositionFontW(first, &wide) && wide.lfFaceName[4] == 'l' && !wide.lfFaceName[5]);

    /* A new window in the place of an old one starts anew. */
    ImmAssociateContext(two, NULL);
    DestroyWindow(two);
    two = CreateWindowA("STATIC", "two", WS_CHILD, 0, 0, 20, 20, one, NULL, instance, NULL);
    CHECK(ImmGetContext(two) == first);
    DestroyWindow(one);
    return failures != 0;
}
