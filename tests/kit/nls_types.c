/* Character types and case mapping, as Microsoft's documentation describes them. */
#include <windows.h>

#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); return 1; } } while (0)

int main(void)
{
    CPINFO info;
    WORD types[8];
    char out[8];
    WCHAR wide[3];
    static const WCHAR source[] = {'a', 0xe9, 0};

    CHECK(GetCPInfo(1252, &info) && info.MaxCharSize == 1 && info.DefaultChar[0] == '?' && !info.LeadByte[0]);
    CHECK(GetStringTypeA(0, CT_CTYPE1, "Az5 \t!", 6, types));
    CHECK(types[0] == (C1_UPPER | C1_ALPHA | C1_XDIGIT) && types[1] == (C1_LOWER | C1_ALPHA) && types[2] == (C1_DIGIT | C1_XDIGIT));
    CHECK(types[3] == (C1_SPACE | C1_BLANK) && types[4] == (C1_SPACE | C1_BLANK | C1_CNTRL) && types[5] == C1_PUNCT);
    static const WCHAR many[] = {'a', '1', '+', '$', ',', '\n', ' ', '!'}, east[] = {0x30a2, 0x3042, 0x4e00, 0xff71, 0x5d0};
    CHECK(GetStringTypeExW(0x409, CT_CTYPE2, many, 8, types) && types[0] == C2_LEFTTORIGHT && types[1] == C2_EUROPENUMBER && types[2] == C2_EUROPESEPARATOR && types[3] == C2_EUROPETERMINATOR);
    CHECK(types[4] == C2_COMMONSEPARATOR && types[5] == C2_BLOCKSEPARATOR && types[6] == C2_WHITESPACE && types[7] == C2_OTHERNEUTRAL);
    CHECK(GetStringTypeW(CT_CTYPE3, many, 8, types) && types[0] == (C3_ALPHA | C3_HALFWIDTH) && types[1] == C3_HALFWIDTH && types[7] == (C3_SYMBOL | C3_HALFWIDTH) && !types[5]);
    CHECK(GetStringTypeW(CT_CTYPE3, east, 4, types) && types[0] & C3_KATAKANA && types[0] & C3_FULLWIDTH && types[1] & C3_HIRAGANA && types[2] & C3_IDEOGRAPH && types[3] & C3_HALFWIDTH);
    CHECK(GetStringTypeW(CT_CTYPE2, east + 4, 1, types) && types[0] == C2_RIGHTTOLEFT && !GetStringTypeW(3, east, 1, types) && GetLastError() == ERROR_INVALID_PARAMETER);
    CHECK(LCMapStringA(0, LCMAP_UPPERCASE, "ab\xe9\xdf", -1, NULL, 0) == 5);
    CHECK(LCMapStringA(0, LCMAP_UPPERCASE, "ab\xe9\xdf", -1, out, 8) == 5 && !strcmp(out, "AB\xc9\xdf"));
    CHECK(!LCMapStringA(0, LCMAP_UPPERCASE, "abcd", 4, out, 2) && GetLastError() == ERROR_INSUFFICIENT_BUFFER);
    CHECK(LCMapStringW(0, LCMAP_UPPERCASE, source, -1, wide, 3) == 3 && wide[0] == 'A' && wide[1] == 0xc9 && !wide[2]);
    return 0;
}
